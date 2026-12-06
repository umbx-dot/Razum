#!/usr/bin/env bash
set -euo pipefail

source "$(dirname "$0")/environment.sh"
cmake --build "$build" --target rzc-lexer-test > /dev/null
reference="$build/lexer-test/rzc-lex-reference$exe"
candidate="$build/lexer-test/rzc-lex-razum$exe"
if [ "$host" = windows ]; then
    python "$(cygpath -m "$root/tests/compare_frontend.py")" "$(cygpath -m "$reference")" "$(cygpath -m "$candidate")" "$@"
else
    python3 "$root/tests/compare_frontend.py" "$reference" "$candidate" "$@"
fi
