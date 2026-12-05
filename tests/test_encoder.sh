#!/usr/bin/env bash
set -eu
source "$(dirname "$0")/environment.sh"
if [ "$host" = windows ]; then
    python "$(cygpath -m "$root/tests/encoder/test_encoder.py")" "$(cygpath -m "$rzc")"
else
    python3 "$root/tests/encoder/test_encoder.py" "$rzc"
fi
