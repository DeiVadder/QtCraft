# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# Reporting of scripts/release.sh and scripts/release-linux.sh (sourced): abort, problem and ok.
# The caller sets WORK (the folder of the logs) and failures (empty) before using them.

# Stops the pipeline at once (build and packaging steps).
abort() {
    echo "RELEASE FAILED: $* (logs: $WORK)"
    exit 1
}

# Records a failed check; the pipeline goes on so every problem is reported.
problem() {
    echo "FAIL $*"
    failures="$failures
$*"
}

ok() {
    echo "ok   $*"
}
