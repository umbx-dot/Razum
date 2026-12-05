#!/usr/bin/env bash
set -eu
source "$(dirname "$0")/environment.sh"
if [ "$host" = windows ]; then
    python "$(cygpath -m "$root/tests/bounds/test_array_bounds.py")" "$(cygpath -m "$rzc")"
else
    python3 "$root/tests/bounds/test_array_bounds.py" "$rzc"
fi
