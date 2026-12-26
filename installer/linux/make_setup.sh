#!/usr/bin/env bash
set -euo pipefail

output="${1:?usage: make_setup.sh OUTPUT SETUP_BIN RZC RZ CMAKE_PACKAGE [VSIX EXTENSION_ID]}"
setup_bin="$2"
compiler="$3"
driver="$4"
package="$5"
vsix="${6:-}"
extension_id="${7:-}"
here="$(cd "$(dirname "$0")" && pwd)"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
cp "$setup_bin" "$stage/razum-setup"
chmod 755 "$stage/razum-setup"
cp "$compiler" "$stage/rzc"
cp "$driver" "$stage/rz"
cp "$package" "$stage/RazumConfig.cmake"
cp "$here/../../LICENSE" "$stage/LICENSE.txt"
cp "$here/../../docs/linux-gui-notices.md" "$stage/linux-gui-NOTICES.txt"
if [ -n "$vsix" ]; then
    cp "$vsix" "$stage/razum.vsix"
    printf '%s' "$extension_id" > "$stage/extension-id"
fi
cat "$here/setup.sh" > "$output"
tar -czf - -C "$stage" . >> "$output"
chmod 755 "$output"
echo "$output"
