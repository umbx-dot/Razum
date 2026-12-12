#!/usr/bin/env bash
set -euo pipefail

installer="$(realpath "$1")"
build="$(dirname "$installer")"
scripts="$(dirname "$(realpath "$0")")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export HOME="$work/home"
mkdir "$HOME"
cd "$work"

asset="$(basename "$installer")"
mkdir "$work/assets" "$work/download"
ln -s "$installer" "$work/assets/$asset"
(cd "$work/assets" && sha256sum "$asset" > SHA256SUMS)
cat > "$work/download/curl" <<'SH'
#!/bin/sh
set -eu
while [ "$1" != -o ]; do shift; done
cp "$RAZUM_TEST_RELEASE/${3##*/}" "$2"
SH
chmod +x "$work/download/curl"
PATH="$work/download:$PATH" RAZUM_TEST_RELEASE="$work/assets" \
    sh "$scripts/../installer/linux/install.sh" --prefix "$work/install"
bin="$work/install/bin"
cmp "$build/rzc" "$bin/rzc"
cmp "$build/rz" "$bin/rz"
printf 'import stdio\nlocal main() { print("Hello from Razum") }\n' > hello.rz
cat > razum.toml <<'TOML'
manifest_version = 1
project.name = "smoke"

[[target]]
name = "hello"
kind = "exe"
source = "hello.rz"
TOML
PATH="$bin:$PATH" rz build --offline
test "$(build/linux-x64/dev/hello)" = "Hello from Razum"
if [ "${2:-}" = --https ]; then
    python3 "$scripts/smoke-linux-https.py" "$bin/rzc"
fi
bash "$installer" --quiet --no-vscode --prefix "$work/install"
cmp "$build/rzc" "$bin/rzc"
bash "$installer" --quiet --prefix "$work/install" --uninstall
test ! -e "$bin/rzc"
