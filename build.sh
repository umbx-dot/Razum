#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")" && pwd)"
build="${RZ_BUILD:-$root/build}"
run_tests=0
prefix=""
installer=0

usage() {
    cat <<'TEXT'
Usage: ./build.sh [--test] [--installer] [--install [PREFIX]]

Builds rzc into ./build (or $RZ_BUILD) with CMake.

  --test               run the test suite from the adjacent Razum-dev checkout
  --installer          also build build/razum-setup.sh, the self-extracting Linux installer
  --install [PREFIX]   install rzc and rz in PREFIX/bin; PREFIX defaults to ~/.local
  -h, --help           show this text

Needs a C17 compiler (gcc or clang), CMake 3.20+, and Ninja or make.
Set RZ_SEED to an existing rzc that can emit encoder objects itself.
Set RZ_SEED_SHA256 to verify a pinned seed. A fresh Linux build uses
the checked-in encoder snapshot for its CPU. Tests comparing with the legacy path use NASM.
  Debian, Ubuntu, Raspberry Pi OS:  sudo apt install build-essential cmake ninja-build
  Fedora:                           sudo dnf install gcc cmake ninja-build
TEXT
}

while [ $# -gt 0 ]; do
    case "$1" in
        --test) run_tests=1 ;;
        --installer) installer=1 ;;
        --install)
            prefix="$HOME/.local"
            if [ $# -gt 1 ] && [ "${2#-}" == "$2" ]; then
                prefix="$2"
                shift
            fi
            ;;
        -h | --help) usage; exit 0 ;;
        *) echo "build.sh: unknown option '$1'" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

missing=""
command -v cmake > /dev/null || missing="$missing cmake"
command -v cc > /dev/null || command -v gcc > /dev/null || command -v clang > /dev/null || missing="$missing cc"
if [ -n "$missing" ]; then
    echo "build.sh: missing:$missing" >&2
    usage >&2
    exit 1
fi
mkdir -p "$build"
build="$(cd "$build" && pwd)"
generator=()
if [ ! -f "$build/CMakeCache.txt" ] && command -v ninja > /dev/null; then
    generator=(-G Ninja)
fi

encoder=()
case "$(uname -m)" in
    x86_64 | amd64 | aarch64 | arm64 | riscv64)
        seed="${RZ_SEED:-}"
        if [ -n "${RZ_SEED_SHA256:-}" ] && [ -z "$seed" ]; then
            echo "build.sh: RZ_SEED_SHA256 requires RZ_SEED" >&2
            exit 1
        fi
        if [ -z "$seed" ] && [ -f "$build/CMakeCache.txt" ]; then
            while IFS= read -r entry; do
                case "$entry" in
                    RAZUM_ENCODER_BOOTSTRAP:*=*) seed="${entry#*=}"; break ;;
                esac
            done < "$build/CMakeCache.txt"
        fi
        if [ -n "${RZ_SEED:-}" ] && [ ! -x "$seed" ]; then
            echo "build.sh: RZ_SEED is not executable: $seed" >&2
            exit 1
        fi
        recovery="$build/.bootstrap"
        if [ ! -x "$seed" ] || [ "$seed" = "$recovery/rzc" ]; then
            recovery_generator=()
            if [ ! -f "$recovery/CMakeCache.txt" ] && command -v ninja > /dev/null; then
                recovery_generator=(-G Ninja)
            fi
            cmake -S "$root" -B "$recovery" "${recovery_generator[@]}" -DCMAKE_BUILD_TYPE=Release \
                -DRAZUM_ENCODER_BOOTSTRAP= -DRAZUM_ENCODER_BOOTSTRAP_SHA256=
            cmake --build "$recovery" --target rzc
            seed="$recovery/rzc"
        else
            seed="$(cd "$(dirname "$seed")" && pwd)/${seed##*/}"
        fi
        if [ "$seed" -ef "$build/rzc" ]; then
            mkdir -p "$build/.bootstrap"
            cp "$seed" "$build/.bootstrap/seed-rzc"
            seed="$build/.bootstrap/seed-rzc"
        fi
        encoder=(-DRAZUM_ENCODER_BOOTSTRAP="$seed")
        if [ -n "${RZ_SEED_SHA256:-}" ]; then
            encoder+=(-DRAZUM_ENCODER_BOOTSTRAP_SHA256="$RZ_SEED_SHA256")
        fi
        ;;
    *) echo "build.sh: Razum supports x86-64, ARM64 and RISC-V64 on Linux" >&2; exit 1 ;;
esac
cmake -S "$root" -B "$build" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release "${encoder[@]}"
cmake --build "$build"
echo "built $build/rzc"

if [ "$installer" == 1 ]; then
    cmake --build "$build" --target razum-setup
fi
if [ "$run_tests" == 1 ]; then
    if [ -f "$root/tests/run_all.sh" ]; then
        RZ_BUILD="$build" bash "$root/tests/run_all.sh"
    else
        bash "${RZ_DEV:-$root/../razum-dev}/check.sh" "$root"
    fi
fi
if [ -n "$prefix" ]; then
    cmake --install "$build" --prefix "$prefix"
    case ":$PATH:" in
        *":$prefix/bin:"*) ;;
        *) echo "add $prefix/bin to PATH to run rzc from anywhere" ;;
    esac
fi
