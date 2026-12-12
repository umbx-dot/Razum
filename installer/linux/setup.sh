#!/bin/sh
set -eu

prefix="$HOME/.local"
quiet=0
vscode=1
action=install
while [ $# -gt 0 ]; do
    case "$1" in
        --quiet) quiet=1 ;;
        --no-vscode) vscode=0 ;;
        --uninstall) action=uninstall ;;
        --prefix) shift; prefix="${1:?--prefix needs a folder}" ;;
        -h | --help)
            echo "razum-setup.sh [--quiet] [--prefix FOLDER] [--no-vscode] [--uninstall]"
            echo "Installs razum for this user into FOLDER (default ~/.local): rzc, rz,"
            echo "the CMake package and, with a native VS Code, the editor extension. No root needed."
            exit 0
            ;;
        *) echo "razum-setup.sh: unknown option $1" >&2; exit 2 ;;
    esac
    shift
done

case "$prefix" in
    /*) ;;
    *) prefix="$(pwd -P)/$prefix" ;;
esac

data="$prefix/share/razum"
bin="$prefix/bin"
profile="$HOME/.profile"
quoted_bin=$(printf '%s' "$bin" | sed "s/'/'\\\\''/g")
path_line="export PATH='$quoted_bin':\"\$PATH\""

ask() {
    [ "$quiet" = 1 ] && return 0
    printf '%s [Y/n] ' "$1"
    read -r answer || answer=y
    case "$answer" in
        n* | N*) return 1 ;;
        *) return 0 ;;
    esac
}

native_code() {
    command -v code > /dev/null 2>&1 || return 1
    case "$(command -v code)" in
        /mnt/*) return 1 ;;
    esac
    return 0
}

link_tool() {
    target="$data/bin/$1"
    link="$bin/$1"
    if [ "$(readlink "$link" 2>/dev/null || true)" != "$target" ]; then
        ln -sfnT "$target" "$link"
    fi
    printf 'link:%s\n' "$link" >> "$work/installed"
}

if [ "$action" = uninstall ]; then
    if [ ! -f "$data/installed" ]; then
        echo "razum is not installed in $prefix"
        exit 1
    fi
    while IFS= read -r line; do
        case "$line" in
            link:*) rm -f "${line#link:}" ;;
            path:*)
                if [ -f "$profile" ]; then
                    grep -vxF "${line#path:}" "$profile" > "$profile.razum" || true
                    mv "$profile.razum" "$profile"
                fi
                ;;
            vscode:*) native_code && code --uninstall-extension "${line#vscode:}" > /dev/null 2>&1 || true ;;
        esac
    done < "$data/installed"
    rm -rf "$data"
    echo "razum removed from $prefix"
    exit 0
fi

ask "Install razum into $prefix?" || exit 1
marker=$(awk '/^__RAZUM_PAYLOAD__$/ { print NR + 1; exit }' "$0")
mkdir -p "$data"
work=$(mktemp -d "$data/.setup.XXXXXX")
trap 'rm -rf "$work"' EXIT
tail -n +"$marker" "$0" | tar -xzf - -C "$work"

for file in rzc rz RazumConfig.cmake LICENSE.txt linux-gui-NOTICES.txt; do
    if [ ! -f "$work/$file" ]; then
        echo "razum-setup.sh: missing $file in the installer payload" >&2
        exit 1
    fi
done
chmod 755 "$work/rzc" "$work/rz"
for tool in rzc rz; do
    if ! "$work/$tool" --version >/dev/null; then
        echo "razum-setup.sh: cannot run $tool on this system. Use the installer that matches your system's C library." >&2
        exit 1
    fi
done
mkdir -p "$data/bin" "$data/cmake" "$bin"
: > "$work/installed"
mv -fT "$work/rzc" "$data/bin/rzc"
mv -fT "$work/rz" "$data/bin/rz"
mv -fT "$work/RazumConfig.cmake" "$data/cmake/RazumConfig.cmake"
for file in LICENSE.txt linux-gui-NOTICES.txt; do
    mv -fT "$work/$file" "$data/$file"
done
rm -f "$data/tomlc17-LICENSE.txt"
link_tool rzc
link_tool rz
if [ -f "$data/installed" ]; then
    grep '^vscode:' "$data/installed" >> "$work/installed" || true
    if grep -qxF "path:$path_line" "$data/installed" && grep -qxF "$path_line" "$profile" 2>/dev/null; then
        printf 'path:%s\n' "$path_line" >> "$work/installed"
    fi
fi
case ":$PATH:" in
    *":$bin:"*) ;;
    *)
        if ! grep -qxF "$path_line" "$profile" 2>/dev/null; then
            printf '%s\n' "$path_line" >> "$profile"
            printf 'path:%s\n' "$path_line" >> "$work/installed"
        fi
        ;;
esac
if [ "$vscode" = 1 ] && [ -f "$work/razum.vsix" ] && native_code && ask "Install the razum extension for VS Code?"; then
    if code --install-extension "$work/razum.vsix" --force > /dev/null 2>&1; then
        extension="vscode:$(cat "$work/extension-id")"
        if ! grep -qxF "$extension" "$work/installed"; then
            printf '%s\n' "$extension" >> "$work/installed"
        fi
        echo "VS Code extension installed"
    fi
fi
mv -fT "$work/installed" "$data/installed"
echo "razum installed: $bin/rzc"
case ":$PATH:" in
    *":$bin:"*) echo "try: rzc hello.rz --run" ;;
    *) echo "open a new terminal (or run: . $profile), then try: rzc hello.rz --run" ;;
esac
echo "uninstall: $0 --uninstall"
exit 0
__RAZUM_PAYLOAD__
