#!/usr/bin/env bash
set -eu
source "$(dirname "$0")/environment.sh"
if ! "$rzc" --help | grep -q 'Built-in encoder enabled'; then
    echo "skip internal: rzc was built without the transitional encoder bootstrap"
elif [ "$host" = windows ]; then
    python "$(cygpath -m "$root/tests/encoder/test_internal.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_adapters.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_binary_inclusion.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_readonly.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_elf_branches.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_elf_sections.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_coff_sections.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_coff_branches.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_virtual_bss.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_stdin.py")" "$(cygpath -m "$rzc")"
    python "$(cygpath -m "$root/tests/encoder/test_parity.py")" "$(cygpath -m "$rzc")" --require
else
    python3 "$root/tests/encoder/test_internal.py" "$rzc"
    python3 "$root/tests/encoder/test_adapters.py" "$rzc"
    python3 "$root/tests/encoder/test_binary_inclusion.py" "$rzc"
    python3 "$root/tests/encoder/test_readonly.py" "$rzc"
    python3 "$root/tests/encoder/test_elf_branches.py" "$rzc"
    python3 "$root/tests/encoder/test_elf_sections.py" "$rzc"
    python3 "$root/tests/encoder/test_coff_sections.py" "$rzc"
    python3 "$root/tests/encoder/test_coff_branches.py" "$rzc"
    python3 "$root/tests/encoder/test_virtual_bss.py" "$rzc"
    python3 "$root/tests/encoder/test_stdin.py" "$rzc"
    python3 "$root/tests/encoder/test_parity.py" "$rzc" --require
fi
