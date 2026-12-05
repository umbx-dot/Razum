#!/usr/bin/env bash
set -eu
source "$(dirname "$0")/environment.sh"
if [ "$host" = windows ]; then
    python "$(cygpath -m "$root/tests/archive/test_archives.py")" "$(cygpath -m "$rzc")"
else
    python3 "$root/tests/archive/test_archives.py" "$rzc"
fi
