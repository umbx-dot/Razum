# GUI design

Razum uses an immediate-mode GUI. Call a widget each frame and store the widget’s value in your program. The library stores transient hover, animation, focus and selection state. [GUI API](libraries.md#gui)

## Rendering

Windows draws with GDI+ into a 32-bit DIB. The Linux backend draws into a software buffer and presents it through Wayland shared memory or X11. Rounded fills, strokes and lines blend partial pixel coverage. Transparent surfaces start at zero and use premultiplied alpha. The command list supports images from straight-alpha `0xAARRGGBB` pixels supplied by the program.

`gui_set_font(path, body_size)` loads a local TrueType font. Windows uses a private GDI+ font collection. Linux resolves Unicode code points to TrueType outlines and caches the resulting glyph masks. Linux starts with its bundled bitmap font. Font fallback families, complex text shaping, and input method composition are future work.

## Windows and overlays

| Capability | Wayland | X11 | Windows |
| --- | --- | --- | --- |
| Standard window | XDG toplevel | Managed window | Win32 |
| Library title bar | Minimize, maximize, close, move and resize | Minimize, maximize, close, move and resize | System decorations |
| Topmost overlay | Layer shell | Override-redirect window | Win32 topmost popup |
| Global hotkey | Hyprland compositor binding | X11 passive key grab | Win32 registered hotkey |
| Per-pixel transparency | Shared-memory ARGB | ARGB visual with a compositing manager | Layered window |
| Click-through | Empty or custom input region | X Shape input region | Layered window with click-through flag |

On Wayland, a compositor that exposes `wl_subcompositor` and `wp_viewporter` keeps the overlay’s input coordinate space fixed to an output. A one-pixel transparent buffer supplies the parent surface, and a movable child surface holds the panel. Pointer events use output coordinates throughout the drag. The renderer still updates only the child’s pixels. Dropping the child updates the input region to match its location. Older layer-shell implementations use window margins for placement.

`GUI_WINDOW_SCREEN_CANVAS` gives a transparent overlay the active monitor’s extent. Wayland draws into an available shared-memory buffer and uses frame callbacks to pace canvas presentation. Pointer events arriving between callbacks update the widget state for the next presentation. X11 selects the monitor under the pointer through Xinerama when available. Windows obtains the monitor bounds from User32. Use `gui_content_width()` and `gui_content_height()` for logical client dimensions.

`gui_set_overlay_drag_rect(x, y, width, height)` sets the header that moves the whole overlay. A zero width disables the default header. `gui_set_overlay_input_regions(rects, count)` restricts Wayland and X11 pointer input to the union of up to 16 rectangles in panel coordinates. On Windows, fully transparent pixels in layered windows pass pointer input through. A composited overlay operates within the desktop session.

Hyprland registers the shortcut as `razum.gui:toggle`. To map it to Page Up in the running session, use the following command and keep one binding for that key. The same `hl.bind` belongs in the Lua configuration for persistence. Older Hyprland configurations use `bind = , Page_Up, global, razum.gui:toggle`. [Hyprland binds](https://wiki.hypr.land/configuring/core/binds/)

```sh
hyprctl eval 'hl.bind("Page_Up", hl.dsp.global("razum.gui:toggle"))'
```

### Click-through annotations

Open a screen canvas with `GUI_WINDOW_TRANSPARENT`, `GUI_WINDOW_CLICK_THROUGH` and `GUI_WINDOW_NO_ACTIVATE`. Use `gui_stroke` for boxes, `gui_line` for guides and the normal text and image commands for labels or symbols. The underlying application receives the pointer and keyboard events. [Annotation example](../examples/gui_annotations.rz)

A Wayland or X11 canvas can combine annotations with interactive controls by adding only the control rectangles to `gui_set_overlay_input_regions`. Windows supports a completely click-through layered canvas and normal input on the visible pixels of an interactive layered canvas.


## Editing text

Use `gui_input` for a field in a layout, or `gui_input_at` to position it directly. Both edit a UTF-8 character array in place and use its capacity as the limit. Click to position the caret, drag or Shift-click to select a range, double-click to select a word, or triple-click to select the field. Arrow keys move the caret. Shift extends the selection. Ctrl+A selects all, Ctrl+C copies the selection, and Ctrl+V replaces the selection or inserts at the caret. A pasted line break is skipped in a single-line field. Wayland uses the compositor’s key repetition rate and initial delay.

On Wayland and X11 clipboard transfers are bounded at 4 KiB. A clipboard request on Wayland uses a nonblocking pipe. The backend continues handling pointer and keyboard events while the data arrives.

## Examples and roadmap

[Practice overlay](../examples/gui_overlay_cs2.rz) has a movable header, switches, sliders, a tracking preview and a profile text field. [ACK preview](../examples/gui_ack_preview/README.md) exercises the compact widgets, icon drawing and floating input regions with local sample UI.

[Media preview](../examples/gui_media_preview/README.md) shows video rendering and audio playback in a Razum app using optional FFmpeg tools. The app streams into two reusable video buffers. The GUI toolkit supplies pixel drawing and timed wakeups.

Future work includes richer widget navigation, input method composition, and renderer integration for Direct2D, Direct3D and Vulkan. The existing overlay backends present software-rendered buffers.
