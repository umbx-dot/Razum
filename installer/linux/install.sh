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
        Linux:x86_64) ;;
        *) printf '%s\n' 'This Razum installer requires x86-64 Linux.' >&2; return 1 ;;
    esac
    work=$(mktemp -d)
    trap 'rm -rf "$work"' 0
    cd "$work"
    curl -fsSL --retry 3 --proto '=https' --proto-redir '=https' -o SHA256SUMS "$release/SHA256SUMS"
    curl -fsSL --retry 3 --proto '=https' --proto-redir '=https' -o razum-setup.sh "$release/razum-setup.sh"
    awk '$2 == "razum-setup.sh" && $1 ~ /^[a-fA-F0-9]+$/ && length($1) == 64 { print $1 "  razum-setup.sh"; ++matches } END { if (matches != 1) exit 1 }' SHA256SUMS > installer.sha256
    sha256sum --check installer.sha256
    cd "$previous"
    sh "$work/razum-setup.sh" --quiet --no-vscode "$@"
}

previous=$(pwd -P)
install_release "$@"
