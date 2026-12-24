#!/usr/bin/env bash
set -euo pipefail

port=8765
rzc=""
while [ $# -gt 0 ]; do
    case "$1" in
        --port)
            shift
            port="${1:?--port needs a number}"
            ;;
        --rzc)
            shift
            rzc="${1:?--rzc needs a compiler path}"
            ;;
        -h | --help)
            echo "start.sh [--port NUMBER] [--rzc PATH]"
            echo "Builds website/learn.rz and opens the Razum site on http://localhost:NUMBER (default 8765)."
            exit 0
            ;;
        *)
            echo "start.sh: unknown option $1" >&2
            exit 2
            ;;
    esac
    shift
done

here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
server="$here/razum-learn"
if pgrep -x razum-learn > /dev/null 2>&1; then
    echo "This copy of the Razum site is already running. Use its open browser tab, or stop it with Ctrl+C in the terminal that started it and run this script again." >&2
    exit 1
fi

if [ -z "$rzc" ]; then
    if [ -f "$root/CMakeLists.txt" ]; then
        if ! command -v cmake > /dev/null 2>&1; then
            echo "start.sh: install the source build tools or pass --rzc PATH to use an installed compiler." >&2
            exit 1
        fi
        build="${RZ_BUILD:-$root/build}"
        configure=()
        if [ ! -f "$build/CMakeCache.txt" ]; then
            configure+=(-DCMAKE_BUILD_TYPE=Release)
            if command -v ninja > /dev/null 2>&1; then
                configure+=(-G Ninja)
            fi
        fi
        cmake -S "$root" -B "$build" "${configure[@]}"
        cmake --build "$build" --target rzc
        rzc="$build/rzc"
    else
        rzc="$(command -v rzc || true)"
    fi
fi
if [ -z "$rzc" ] || [ ! -x "$rzc" ]; then
    echo "start.sh: rzc was not found. Pass --rzc PATH to select an installed compiler." >&2
    exit 1
fi

rzc="$(realpath "$rzc")"
"$rzc" "$here/learn.rz" -o "$server"

url="http://localhost:$port"
if [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; then
    if command -v xdg-open > /dev/null 2>&1; then
        xdg-open "$url" > /dev/null 2>&1 &
    fi
fi
exec "$server" --port "$port" --rzc "$rzc"
