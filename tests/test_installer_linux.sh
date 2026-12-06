#!/usr/bin/env bash
set -eu

installer="$(realpath "$1")"
root="$(cd "$(dirname "$0")/.." && pwd)"
folder="$(mktemp -d)"
trap 'rm -rf "$folder"' EXIT
export HOME="$folder/home"
mkdir "$HOME"
cd "$folder"

payload=$(awk '/^__RAZUM_PAYLOAD__$/ { print NR + 1; exit }' "$installer")
tail -n +"$payload" "$installer" | tar -tzf - > "$folder/payload"
if grep -Eq '(^|/)nasm([.-]|$)' "$folder/payload"; then
    echo "FAIL installer contains NASM"
    exit 1
fi

prefix='relative $prefix'
bash "$installer" --quiet --no-vscode --prefix "$prefix"
cmp "$root/LICENSE" "$folder/$prefix/share/razum/LICENSE.txt"
cmp "$root/docs/linux-gui-notices.md" "$folder/$prefix/share/razum/linux-gui-NOTICES.txt"
"$folder/$prefix/bin/rzc" --help > /dev/null
"$folder/$prefix/bin/rz" --help > /dev/null
"$folder/$prefix/bin/rz" compiler-args --offline --manifest "$root/examples/project_build/razum.toml" \
    --target report --profile release | grep -qx -- '-O'
env -i HOME="$HOME" PATH="$folder/$prefix/bin" RZ_NASM=/missing \
    "$folder/$prefix/bin/rzc" "$root/examples/hello.rz" -o "$folder/hello"
[ "$("$folder/hello")" = "Hello from razum!" ]
[ ! -e "$folder/$prefix/share/razum/tomlc17-LICENSE.txt" ]
source "$HOME/.profile"
[ "$(command -v rzc)" = "$folder/$prefix/bin/rzc" ]
[ "$(command -v rz)" = "$folder/$prefix/bin/rz" ]
cp "$HOME/.profile" saved-profile
printf 'vscode:idom.razum\n' >> "$folder/$prefix/share/razum/installed"
printf 'old compiler\n' > "$folder/$prefix/share/razum/bin/rzc"
printf 'old driver\n' > "$folder/$prefix/share/razum/bin/rz"
printf 'old parser license\n' > "$folder/$prefix/share/razum/tomlc17-LICENSE.txt"
cp "$installer" upgrade.sh
chmod 644 upgrade.sh
sh upgrade.sh --quiet --no-vscode --prefix "$prefix"
[ ! -e "$folder/$prefix/share/razum/tomlc17-LICENSE.txt" ]
cmp "$HOME/.profile" saved-profile
grep -qxF 'vscode:idom.razum' "$folder/$prefix/share/razum/installed"
for tool in rzc rz; do
    tail -n +"$payload" "$installer" | tar -xzOf - "./$tool" > "packaged-$tool"
    cmp "packaged-$tool" "$folder/$prefix/bin/$tool"
    "$folder/$prefix/bin/$tool" --version | grep -Eq "^$tool [0-9]+\.[0-9]+\.[0-9]+$"
done
echo "ok   reinstall replaces both tools and preserves PATH and extension registration"
bash "$installer" --quiet --prefix "$prefix" --uninstall
[ ! -L "$folder/$prefix/bin/rzc" ]
[ ! -L "$folder/$prefix/bin/rz" ]
[ ! -s "$HOME/.profile" ]
echo "ok   relative installer prefix installs both tools and uninstalls cleanly"

mkdir -p download tools
cp "$installer" download/razum-setup.sh
(cd download && sha256sum razum-setup.sh > SHA256SUMS)
export RZ_TEST_DOWNLOAD="$folder/download"
cat > tools/curl <<'SH'
#!/bin/sh
set -eu
while [ "$#" -gt 2 ]; do shift; done
cp "$RZ_TEST_DOWNLOAD/${2##*/}" "$1"
SH
chmod +x tools/curl
PATH="$folder/tools:$PATH" sh "$root/installer/linux/install.sh" --prefix bootstrap
"$folder/bootstrap/bin/rzc" --help > /dev/null
"$folder/bootstrap/bin/rz" --help > /dev/null
cmp "$folder/bootstrap/bin/rzc" "$folder/bootstrap/share/razum/bin/rzc"
printf 'old compiler\n' > "$folder/bootstrap/share/razum/bin/rzc"
PATH="$folder/tools:$PATH" sh "$root/installer/linux/install.sh" --prefix bootstrap
cmp packaged-rzc "$folder/bootstrap/bin/rzc"
printf 'corrupt\n' >> download/razum-setup.sh
if PATH="$folder/tools:$PATH" sh "$root/installer/linux/install.sh" --prefix bootstrap > check.log 2>&1; then
    echo "FAIL bootstrap accepted a corrupted download"
    exit 1
fi
cmp packaged-rzc "$folder/bootstrap/bin/rzc"
bash "$installer" --quiet --prefix bootstrap --uninstall
echo "ok   release bootstrap verifies the archive before installation"
