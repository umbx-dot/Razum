#!/usr/bin/env bash
set -eu

source "$(dirname "$0")/environment.sh"

for case in keymap_symbols raster_edges text_editing; do
    "$rzc" "$root/tests/gui/$case.rz" -O -o "$work/gui_$case"
    "$work/gui_$case"
done

"$rzc" "$root/examples/gui_ack_preview/main.rz" -O -o "$work/gui_ack_preview"
"$work/gui_ack_preview" --check "$root/examples/gui_ack_preview/assets/Inconsolata.ttf"

"$rzc" "$root/tests/gui/backend.rz" -O -o "$work/gui_backend"
env -u DISPLAY -u WAYLAND_DISPLAY -u WAYLAND_SOCKET timeout 10 "$work/gui_backend" none

if [ -n "${WAYLAND_DISPLAY:-}" ]; then
    result="$(env -u DISPLAY timeout 10 "$work/gui_backend" wayland)" || {
        status=$?
        echo "FAIL native Wayland GUI: exit $status"
        exit 1
    }
    [ "$result" = wayland ]
    echo "ok   native Wayland GUI"
else
    [ "${RZ_REQUIRE_GUI:-0}" != 1 ] || { echo "FAIL native Wayland GUI: WAYLAND_DISPLAY is unset"; exit 1; }
    echo "skip native Wayland GUI: WAYLAND_DISPLAY is unset"
fi

case "${DISPLAY:-}" in
    :* | unix:*)
        result="$(env -u WAYLAND_DISPLAY -u WAYLAND_SOCKET timeout 10 "$work/gui_backend" x11)" || {
            status=$?
            echo "FAIL X11 GUI: exit $status"
            exit 1
        }
        [ "$result" = x11 ]
        echo "ok   X11 GUI"
        ;;
    *)
        [ "${RZ_REQUIRE_GUI:-0}" != 1 ] || { echo "FAIL X11 GUI: no local DISPLAY"; exit 1; }
        echo "skip X11 GUI: no local DISPLAY"
        ;;
esac
