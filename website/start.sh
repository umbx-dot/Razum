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
build="${RZ_BUILD:-$root/build}"
if [ -z "$rzc" ]; then
    rzc="$build/rzc"
    if [ ! -x "$rzc" ]; then
        rzc="$(command -v rzc || true)"
    fi
fi
if [ -z "$rzc" ] || [ ! -x "$rzc" ]; then
    echo "rzc was not found: install razum (razum-setup.sh) or build it into build/rzc." >&2
    exit 1
fi

rzc="$(realpath "$rzc")"
server="$here/razum-learn"
if pgrep -x razum-learn > /dev/null 2>&1; then
    echo "This copy of the Razum site is already running. Use its open browser tab, or stop it with Ctrl+C in the terminal that started it and run this script again." >&2
    exit 1
fi

"$rzc" "$here/learn.rz" -o "$server"

url="http://localhost:$port"
if [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; then
    if command -v xdg-open > /dev/null 2>&1; then
        xdg-open "$url" > /dev/null 2>&1 &
    fi
fi
exec "$server" --port "$port" --rzc "$rzc"
