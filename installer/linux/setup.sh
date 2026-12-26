#!/bin/sh
set -eu

marker=$(awk '/^__RAZUM_PAYLOAD__$/ { print NR + 1; exit }' "$0")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
tail -n +"$marker" "$0" | tar -xzf - -C "$work"
chmod 755 "$work/razum-setup"
"$work/razum-setup" --work "$work" --script "$0" "$@"
exit 0
__RAZUM_PAYLOAD__
