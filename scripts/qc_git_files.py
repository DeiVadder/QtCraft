# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later
"""The files of the working tree as git sees them, shared by the check scripts (E-1637).

tree_files() lists the tracked and the new (not ignored) files below some folders, as the full runs
scan them; changed_files() lists the files changed against the base branch (QC_BASE_BRANCH, default
dev): committed on the branch, staged, unstaged and new, as the --changed runs select them. Paths are
relative to the project folder with forward slashes.
"""

import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE_BRANCH = os.environ.get("QC_BASE_BRANCH", "dev")


def git_lines(*arguments):
    """The non-empty lines git prints for `arguments`, run in the project folder."""
    output = subprocess.run(["git", *arguments], cwd=ROOT, capture_output=True, text=True, check=False).stdout
    return [line for line in output.split("\n") if line]


def tree_files(*folders):
    """Tracked and new files below `folders` (e.g. "src/"), sorted and without repeats."""
    return sorted(set(git_lines("ls-files", "--cached", "--others", "--exclude-standard", *folders)))


def changed_files(prefixes):
    """Files whose path starts with one of `prefixes` (a string or a tuple) changed against the base
    branch: committed on the branch, staged, unstaged and new."""
    files = set(git_lines("diff", "--name-only", f"{BASE_BRANCH}...HEAD"))
    files |= set(git_lines("diff", "--name-only", "HEAD"))
    files |= set(git_lines("ls-files", "--others", "--exclude-standard"))
    return {path for path in files if path.startswith(prefixes)}
