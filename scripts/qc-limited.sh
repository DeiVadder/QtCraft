# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# limited <seconds> <command> [<arguments>...] (sourced by scripts/verify.sh, scripts/bench-common.sh
# and scripts/release.sh; scripts/release-linux.sh uses GNU timeout instead).
#
# Runs the command for at most <seconds> seconds (a positive whole number). The command runs in a
# process group of its own with stdin from /dev/null, so a timeout ends everything it started (cmake
# and ninja, ctest and its tests, the app and its helpers), not only the first process: a build that
# ran out of time must not keep building while the tests of the same tree start. On timeout the group
# gets TERM (and CONT, so a stopped process sees it), then KILL after 5 s; the status is 142, as the
# old SIGALRM death. INT, TERM and HUP to the caller end the group the same way, and the status is
# 128 + the signal number. Otherwise the status is the command's: its exit code, 128 + n when a
# signal ended it, 127 when it could not be started.
#
# Not covered: a SIGKILL to the perl process itself leaves the group running.
limited() {
    perl -e '
        use POSIX qw(:sys_wait_h);
        my $seconds = shift;
        if (!defined $seconds || $seconds !~ /^[1-9][0-9]*$/) {
            print STDERR "limited: the limit must be a positive whole number of seconds, not \"",
                $seconds // "", "\"\n";
            exit 2;
        }
        my $pid = 0;

        # Ends the group: TERM and CONT, up to 5 s for it to go, then KILL.
        my $stop = sub {
            return unless $pid;
            kill "TERM", -$pid;
            kill "CONT", -$pid;
            for (1 .. 50) {
                return if waitpid($pid, WNOHANG) == $pid;
                select(undef, undef, undef, 0.1);
            }
            kill "KILL", -$pid;
            waitpid($pid, 0);
        };
        my %number = (HUP => 1, INT => 2, TERM => 15);
        for my $name (keys %number) {
            $SIG{$name} = sub { $stop->(); exit 128 + $number{$name}; };
        }
        $SIG{ALRM} = sub {
            print STDERR "limited: $ARGV[0] ran out of $seconds s, ending its process group\n";
            $stop->();
            exit 142;
        };

        $pid = fork() // die "limited: fork: $!\n";
        if ($pid == 0) {
            $SIG{$_} = "DEFAULT" for (keys %number, "ALRM");
            setpgrp(0, 0);
            open(STDIN, "<", "/dev/null");
            exec { $ARGV[0] } @ARGV;
            print STDERR "limited: cannot start $ARGV[0]: $!\n";
            exit 127;
        }
        alarm $seconds;
        waitpid($pid, 0);
        exit($? & 127 ? 128 + ($? & 127) : $? >> 8);
    ' "$@"
}
