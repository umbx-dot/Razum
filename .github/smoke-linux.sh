#!/usr/bin/env bash
set -euo pipefail

installer="$(realpath "$1")"
build="$(dirname "$installer")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export HOME="$work/home"
mkdir "$HOME"
cd "$work"

bash "$installer" --quiet --no-vscode --prefix "$work/install"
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
bash "$installer" --quiet --no-vscode --prefix "$work/install"
cmp "$build/rzc" "$bin/rzc"
bash "$installer" --quiet --prefix "$work/install" --uninstall
test ! -e "$bin/rzc"
