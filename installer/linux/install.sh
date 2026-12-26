#!/bin/sh
set -eu

install_release() {
    version=${RAZUM_INSTALL_VERSION:-latest}
    if [ "$version" = latest ]; then
        release=https://github.com/umbx-dot/Razum/releases/latest/download
    else
        release="https://github.com/umbx-dot/Razum/releases/download/$version"
    fi
    case "$(uname -s):$(uname -m)" in
        Linux:x86_64)
            asset=razum-setup.sh
            musl_asset=razum-setup-musl.sh
            musl_loader=/lib/ld-musl-x86_64.so.1
            ;;
        Linux:aarch64 | Linux:arm64)
            asset=razum-setup-linux-arm64.sh
            musl_asset=razum-setup-musl-arm64.sh
            musl_loader=/lib/ld-musl-aarch64.so.1
            ;;
        Linux:riscv64)
            asset=razum-setup-linux-riscv64.sh
            musl_asset=razum-setup-musl-riscv64.sh
            musl_loader=/lib/ld-musl-riscv64.so.1
            ;;
        *) printf '%s\n' 'This Razum installer requires x86-64, ARM64 or RISC-V64 Linux.' >&2; return 1 ;;
    esac
    if [ -e "$musl_loader" ] && ! getconf GNU_LIBC_VERSION >/dev/null 2>&1; then
        asset=$musl_asset
    fi
    work=$(mktemp -d)
    trap 'rm -rf "$work"' 0
    cd "$work"
    curl -fsSL --retry 3 --proto '=https' --proto-redir '=https' -o SHA256SUMS "$release/SHA256SUMS"
    if ! awk -v asset="$asset" '$2 == asset && $1 ~ /^[a-fA-F0-9]+$/ && length($1) == 64 { print $1 "  " asset; ++matches } END { if (matches != 1) exit 1 }' SHA256SUMS > installer.sha256; then
        printf 'Razum release %s has no valid checksum for %s.\n' "$version" "$asset" >&2
        return 1
    fi
    curl -fsSL --retry 3 --proto '=https' --proto-redir '=https' -o "$asset" "$release/$asset"
    sha256sum -c installer.sha256
    cd "$previous"
    sh "$work/$asset" --quiet --no-vscode "$@"
}

previous=$(pwd -P)
install_release "$@"
