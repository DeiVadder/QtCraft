# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

"""Platform layer of the slot broker scripts/qc-slot.py (decisions E-781, E-1206).

Everything the broker does differently on POSIX (macOS, Linux) and on Windows lives here: the lock
of the pid file, the endpoint clients connect to, whether a process lives, the load average, how the
daemon and the command of `run` start, how signals reach that command, the encoding of the output.
On POSIX the functions use flock, a Unix socket with mode 0600, os.kill(pid, 0), os.getloadavg,
start_new_session and send_signal of the same signal.

Windows:
  lock      msvcrt.locking of one byte far behind the end of qc-slot.pid (readers stay free)
  endpoint  TCP on 127.0.0.1 with an ephemeral port; qc-slot.port, where the Unix socket would be,
            holds "<port> <token> <broker pid>". The token stands for the 0600 of the socket (the
            file is as private as the ACL of its folder, by default the user's profile): a client
            sends {"hello": token} first, the broker drops any other connection. A client whose
            broker pid no longer runs does not connect at all (Windows answers a connect to a
            closed loopback port only after about 2 s).
  pid       OpenProcess + WaitForSingleObject (os.kill(pid, 0) would terminate the process there)
  load      WindowsLoadAverage below: the 1-min load average of macOS/Linux, emulated
  command   started with CREATE_NEW_PROCESS_GROUP; Ctrl+C or Ctrl+Break of the client sends
            Ctrl+Break to that group (the command and its children); a second one, or one that
            cannot be sent (no console), ends the tree with taskkill /T /F (descendants whose
            parent already ended are no longer in the tree)
  daemon    DETACHED_PROCESS and a new process group, out of the caller's job object where allowed
"""

import hmac
import math
import os
import signal
import socket
import subprocess
import sys
import threading
import time

WINDOWS = os.name == "nt"

if WINDOWS:
    import ctypes
    import msvcrt
    import secrets
    from ctypes import wintypes
else:
    import fcntl

# Longest path of a Unix socket (sun_path of macOS minus the terminating zero).
SOCKET_PATH_MAX = 103
# Name of the endpoint file in the slot directory: the Unix socket, or on Windows the port file.
ENDPOINT_NAME = "qc-slot.port" if WINDOWS else "qc-slot.sock"
# Seconds between two kernel updates of the load average (macOS, Linux; emulated on Windows).
LOADAVG_PERIOD = 5.0
# Periods of the three load averages in seconds, as os.getloadavg returns them.
LOADAVG_SPANS = (60.0, 300.0, 900.0)
# Byte offset of the lock of the pid file on Windows: far behind its content.
WINDOWS_LOCK_OFFSET = 1 << 30
# Seconds the first reading of the Windows load measures the CPUs (no earlier reading to compare).
LOAD_PROBE_SECONDS = 1.0
# Seconds a client waits for the TCP connect on Windows.
CONNECT_TIMEOUT = 2.0


# ---- console output ----

def utf8_output():
    """On Windows the output goes out as UTF-8 (status and reasons contain "≥"; a pipe would use the
    ANSI code page, which cannot encode it). POSIX keeps its locale."""
    if not WINDOWS:
        return
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass


# ---- paths ----

def home():
    """The home folder of ~/.cache/qtcraft. On Windows HOME wins when set (Git Bash sets it, and the
    shell scripts use $HOME/.cache/qtcraft), else the profile folder."""
    if WINDOWS and os.environ.get("HOME"):
        return os.environ["HOME"]
    return os.path.expanduser("~")


def temp_root():
    """The folder of temporary files when TMPDIR is unset: /tmp, on Windows the user's temp folder."""
    if WINDOWS:
        import tempfile
        return tempfile.gettempdir()
    return "/tmp"


# ---- lock of the pid file ----

def try_lock(handle):
    """Takes the exclusive lock of the open pid file without waiting; True when taken. The lock ends
    with the process."""
    try:
        if WINDOWS:
            os.lseek(handle.fileno(), WINDOWS_LOCK_OFFSET, os.SEEK_SET)
            msvcrt.locking(handle.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
        return True
    except OSError:
        return False


# ---- processes ----

if WINDOWS:
    _kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    _kernel32.OpenProcess.restype = wintypes.HANDLE
    _kernel32.OpenProcess.argtypes = (wintypes.DWORD, wintypes.BOOL, wintypes.DWORD)
    _kernel32.WaitForSingleObject.restype = wintypes.DWORD
    _kernel32.WaitForSingleObject.argtypes = (wintypes.HANDLE, wintypes.DWORD)
    _kernel32.CloseHandle.argtypes = (wintypes.HANDLE,)
    _kernel32.GetSystemTimes.argtypes = (ctypes.POINTER(ctypes.c_ulonglong),) * 3
    _SYNCHRONIZE = 0x00100000
    _PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
    _ERROR_ACCESS_DENIED = 5
    _WAIT_TIMEOUT = 0x102


def pid_alive(pid):
    """Whether a process with this pid runs (one of another user counts as running)."""
    if WINDOWS:
        return _windows_pid_alive(pid)
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def _windows_pid_alive(pid):
    if pid <= 0:
        return False
    handle = _kernel32.OpenProcess(_SYNCHRONIZE | _PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
    if not handle:
        return ctypes.get_last_error() == _ERROR_ACCESS_DENIED
    try:
        return _kernel32.WaitForSingleObject(handle, 0) == _WAIT_TIMEOUT
    finally:
        _kernel32.CloseHandle(handle)


def kill_tree(pid):
    """Ends a process and all its descendants at once (Windows only: taskkill /T /F)."""
    taskkill = os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "taskkill.exe")
    subprocess.run([taskkill, "/T", "/F", "/PID", str(pid)], stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, check=False)


# Environment variable through which the starting client tells the Windows daemon its start flags.
BREAKAWAY_ENV = "QC_SLOT_BREAKAWAY"


def daemon_options():
    """Popen options to try in order for the daemon: out of the caller's session (POSIX) or console,
    process group and, where the job allows it, job object (Windows; the daemon learns which one
    through BREAKAWAY_ENV)."""
    if not WINDOWS:
        return [{"start_new_session": True}]
    base = subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP
    return [{"creationflags": base | subprocess.CREATE_BREAKAWAY_FROM_JOB,
             "env": {**os.environ, BREAKAWAY_ENV: "yes"}},
            {"creationflags": base, "env": {**os.environ, BREAKAWAY_ENV: "no"}}]


def start_note():
    """Platform part of the broker's start line: empty on POSIX (the log stays as it was); on Windows
    whether the daemon left the caller's job and what the load counts."""
    if not WINDOWS:
        return ""
    with_queue = _windows_load is not None and _windows_load.queue.query is not None
    queue = "cpu+queue" if with_queue else "cpu only (PDH unavailable)"
    return f" breakaway={os.environ.get(BREAKAWAY_ENV, 'n/a')} load={queue}"


def load_problem():
    """A message once when the Windows load lost its queue term since the last call, else None."""
    if not WINDOWS or _windows_load is None:
        return None
    return _windows_load.queue.take_problem()


def child_options():
    """Popen options of the command of `run`: on Windows its own process group, so a Ctrl+Break
    reaches it and its children but not the client."""
    return {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP} if WINDOWS else {}


def forwarded_signals():
    """Signals the client of `run` passes on to its command."""
    if WINDOWS:
        return (signal.SIGINT, signal.SIGBREAK)
    return (signal.SIGINT, signal.SIGTERM, signal.SIGHUP)


class Forwarder:
    """Passes a signal of the client on to the command: POSIX sends the same signal; Windows sends
    Ctrl+Break to the command's process group the first time and ends the tree the second time (or
    when no console carries the Ctrl+Break)."""

    def __init__(self):
        self.count = 0

    def forward(self, child, signum):
        self.count += 1
        if not WINDOWS:
            child.send_signal(signum)
            return
        if child.poll() is not None:
            return
        if self.count == 1:
            try:
                os.kill(child.pid, signal.CTRL_BREAK_EVENT)
                return
            except OSError:
                pass
        kill_tree(child.pid)


def wait(child):
    """Waits for the command. On Windows in short steps: a wait without timeout cannot be
    interrupted there, and the signal handlers of the client run only between them."""
    if not WINDOWS:
        return child.wait()
    while True:
        try:
            return child.wait(timeout=0.2)
        except subprocess.TimeoutExpired:
            continue


def replace_log(path, target):
    """Moves the log to target. On Windows a file that other processes hold open (the daemon's own
    output) cannot be renamed: then it is copied and emptied."""
    try:
        os.replace(path, target)
    except PermissionError:
        if not WINDOWS:
            raise
        import shutil
        shutil.copyfile(path, target)
        with open(path, "r+b") as handle:
            handle.truncate(0)


# ---- endpoint ----

def path_too_long(path):
    """Whether the endpoint path exceeds what a Unix socket takes (never on Windows)."""
    return not WINDOWS and len(path.encode()) > SOCKET_PATH_MAX


def listen(path):
    """(listening socket, token) for the endpoint path; the token is None on POSIX."""
    if not WINDOWS:
        if os.path.exists(path):
            os.unlink(path)
        listener = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        listener.bind(path)
        os.chmod(path, 0o600)
        listener.listen(64)
        return listener, None
    listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    listener.bind(("127.0.0.1", 0))
    listener.listen(64)
    token = secrets.token_hex(16)
    write_endpoint(path, f"{listener.getsockname()[1]} {token} {os.getpid()}\n")
    return listener, token


def _retry(action, attempts=50):
    """Runs a file operation, retrying while another process holds the file open (Windows)."""
    for attempt in range(attempts):
        try:
            return action()
        except PermissionError:
            if attempt == attempts - 1:
                raise
            time.sleep(0.02)
    return None


def write_endpoint(path, text):
    temporary = f"{path}.{os.getpid()}.tmp"
    with open(temporary, "w", encoding="utf-8") as handle:
        handle.write(text)
    try:
        _retry(lambda: os.replace(temporary, path))
    except OSError:
        os.remove(temporary)
        raise


def read_endpoint(path):
    """(port, token, broker pid) of the Windows port file, or None."""
    try:
        with open(path, encoding="utf-8") as handle:
            port, token, pid = handle.read().split()
        return int(port), token, int(pid)
    except (OSError, ValueError):
        return None


def remove_endpoint(path):
    """Removes the endpoint at the broker's end (on Windows only a port file of this broker)."""
    try:
        if WINDOWS:
            endpoint = read_endpoint(path)
            if endpoint is None or endpoint[2] != os.getpid():
                return
            _retry(lambda: os.remove(path))
        else:
            os.unlink(path)
    except OSError:
        pass


def local_peer(address):
    """Whether an accepted connection comes from this machine (always for a Unix socket)."""
    return not WINDOWS or (isinstance(address, tuple) and address[0] == "127.0.0.1")


def connect(path):
    """A connection to the broker of this endpoint (on Windows already introduced with its token), or
    None when none listens."""
    if not WINDOWS:
        sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            sock.connect(path)
            return sock
        except OSError:
            sock.close()
            return None
    endpoint = read_endpoint(path)
    if endpoint is None or not pid_alive(endpoint[2]):
        return None
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        sock.settimeout(CONNECT_TIMEOUT)
        sock.connect(("127.0.0.1", endpoint[0]))
        sock.settimeout(None)
        sock.sendall(('{"hello": "%s"}\n' % endpoint[1]).encode())
        return sock
    except OSError:
        sock.close()
        return None


def introduced(hello, token):
    """Whether the first message of a connection carries the broker's token (always without one)."""
    if token is None:
        return True
    given = hello.get("hello") if isinstance(hello, dict) else None
    return isinstance(given, str) and given.isascii() and hmac.compare_digest(given, token)


# ---- load ----

def decay(seconds, span):
    """Weight the old value keeps in an exponential average of period span after `seconds`."""
    return math.exp(-seconds / span)


class WindowsLoadAverage:
    """The 1-, 5- and 15-min load averages of macOS/Linux, emulated on Windows (E-1206).

    Windows has no load average. Like the kernel of macOS/Linux this one updates every
    LOADAVG_PERIOD (5 s) seconds:  L <- L * e + n * (1 - e),  e = exp(-5 / 60) (300, 900 s for the
    5- and 15-min values), with the runnable work since the last update

        n = (1 - dIdle / (dKernel + dUser)) * logical CPUs + mean Processor Queue Length

    dIdle, dKernel, dUser: growth of the system times of GetSystemTimes (kernel time includes idle);
    the first term counts the busy logical CPUs, the second the threads ready to run that found no
    CPU (PDH counter \\System\\Processor Queue Length, read at every call and averaged over the
    period; 0 where PDH is not available). The update happens inside a call, not on a timer: a call
    after k periods applies k steps with the n of the whole time, on the fixed 5-s grid of the first
    call. The first call measures LOAD_PROBE_SECONDS (1 s) and starts L = n: in the first minute after
    that the value is a younger average than the kernel's (no history before the probe). Because
    the steps are the kernel's, LoadMonitor of qc-slot.py inverts them the same way everywhere.

    cpu_times() -> (idle, kernel, user), queue() -> float, clock() and sleep() are injectable.
    """

    def __init__(self, cpus, cpu_times, queue, clock=time.monotonic, sleep=time.sleep):
        self.cpus = cpus
        self.cpu_times = cpu_times
        self.queue = queue
        self.clock = clock
        self.sleep = sleep
        self.lock = threading.Lock()
        self.values = None
        self.times = None
        self.updated = None
        self.queue_sum = 0.0
        self.queue_count = 0

    def runnable(self, times):
        """n of the formula above for the CPU times since the last update and the queue readings."""
        idle, kernel, user = (now - before for now, before in zip(times, self.times))
        total = kernel + user
        busy = 0.0 if total <= 0 else min(1.0, max(0.0, 1.0 - idle / total))
        queue = self.queue_sum / self.queue_count if self.queue_count else 0.0
        return busy * self.cpus + queue

    def __call__(self):
        with self.lock:
            self.queue_sum += self.queue()
            self.queue_count += 1
            if self.values is None:
                self.start()
            else:
                self.update()
            return self.values

    def start(self):
        self.times = self.cpu_times()
        self.sleep(LOAD_PROBE_SECONDS)
        times = self.cpu_times()
        n = self.runnable(times)
        self.values = (n, n, n)
        self.restart(times)

    def update(self):
        now = self.clock()
        steps = int((now - self.updated) // LOADAVG_PERIOD)
        if steps < 1:
            return
        times = self.cpu_times()
        n = self.runnable(times)
        elapsed = steps * LOADAVG_PERIOD
        self.values = tuple(value * decay(elapsed, span) + n * (1 - decay(elapsed, span))
                            for value, span in zip(self.values, LOADAVG_SPANS))
        # The kernel's fixed grid: the next update is due one period after this step, not after now.
        self.restart(times, self.updated + elapsed)

    def restart(self, times, updated=None):
        self.times = times
        self.updated = self.clock() if updated is None else updated
        self.queue_sum = 0.0
        self.queue_count = 0


def _system_times():
    """(idle, kernel, user) of all CPUs in 100 ns since boot (GetSystemTimes)."""
    idle, kernel, user = ctypes.c_ulonglong(), ctypes.c_ulonglong(), ctypes.c_ulonglong()
    if not _kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel), ctypes.byref(user)):
        raise OSError(ctypes.get_last_error(), "GetSystemTimes failed")
    return idle.value, kernel.value, user.value


if WINDOWS:
    class ProcessorQueue:
        """Reads the PDH counter \\System\\Processor Queue Length in this process (no typeperf); 0
        once PDH failed (take_problem() says so once)."""

        PDH_FMT_DOUBLE = 0x00000200

        class Value(ctypes.Structure):
            _fields_ = [("status", wintypes.DWORD), ("value", ctypes.c_double)]

        def __init__(self):
            self.query = None
            self.counter = None
            self.problem = None
            self.told = False
            try:
                self.pdh = ctypes.WinDLL("pdh")
                query, counter = ctypes.c_void_p(), ctypes.c_void_p()
                if self.pdh.PdhOpenQueryW(None, None, ctypes.byref(query)) != 0:
                    self.fail("PdhOpenQueryW failed")
                    return
                if self.pdh.PdhAddEnglishCounterW(query, "\\System\\Processor Queue Length", None,
                                                  ctypes.byref(counter)) != 0:
                    self.fail("PdhAddEnglishCounterW failed")
                    return
                self.query, self.counter = query, counter
            except (OSError, AttributeError) as error:
                self.fail(f"pdh.dll not usable: {error}")

        def fail(self, why):
            self.query = None
            if self.problem is None:
                self.problem = f"load without the processor queue (CPU busy share only): {why}"

        def take_problem(self):
            """The failure message the first time it is asked for, else None."""
            if self.problem is None or self.told:
                return None
            self.told = True
            return self.problem

        def __call__(self):
            if self.query is None:
                return 0.0
            value = self.Value()
            if self.pdh.PdhCollectQueryData(self.query) != 0:
                return 0.0
            status = self.pdh.PdhGetFormattedCounterValue(self.counter, self.PDH_FMT_DOUBLE, None,
                                                          ctypes.byref(value))
            return max(0.0, value.value) if status == 0 else 0.0


_windows_load = None
_windows_load_lock = threading.Lock()


def getloadavg():
    """The 1-, 5- and 15-min load averages: os.getloadavg, on Windows WindowsLoadAverage."""
    if not WINDOWS:
        return os.getloadavg()
    global _windows_load
    with _windows_load_lock:
        if _windows_load is None:
            _windows_load = WindowsLoadAverage(os.cpu_count() or 1, _system_times, ProcessorQueue())
    return _windows_load()
