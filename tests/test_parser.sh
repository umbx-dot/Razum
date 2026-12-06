#!/usr/bin/env bash
set -euo pipefail

source "$(dirname "$0")/environment.sh"
if grep -qx 'RAZUM_ENCODER_BOOTSTRAP:FILEPATH=' "$build/CMakeCache.txt"; then
    echo "skip Razum parser comparison (recovery compiler)"
    exit 0
fi
cmake --build "$build" --target rzc-parser-test > /dev/null
reference="$build/parser-test/rzc-parse-reference$exe"
candidate="$build/parser-test/rzc-parse-razum$exe"
if [ "$host" = windows ]; then
    python "$(cygpath -m "$root/tests/compare_frontend.py")" "$(cygpath -m "$reference")" "$(cygpath -m "$candidate")" --parser
else
    python3 "$root/tests/compare_frontend.py" "$reference" "$candidate" --parser
fi
