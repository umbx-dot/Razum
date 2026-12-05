# ACK UI preview

This example ports the ACK menu presentation to native Razum widgets and draw calls. The five-button dock opens Home, Theme, Settings, Explorer and Player panels. The dock stays centered at the top of the selected monitor. Drag a panel by its top edge to move it independently. The Home panel has the Combat, Movement, Visuals and FFlags tabs. Settings includes an editable sample profile.

The controls use local UI state and sample text and shapes. The preview needs only the Razum GUI library and the included font.

From the repository root, build and run the preview with these commands.

```sh
rzc -O examples/gui_ack_preview/main.rz -o build/razum-ack-preview
build/razum-ack-preview
```

On Hyprland, add the Page Up binding in [the GUI guide](../../docs/gui.md#windows-and-overlays). Pass an optional font path as the first argument. Run with `--check` to render and verify the opening layout offscreen.

Original base created by Jatos. The resized dock icon masks are derived from the artwork shipped with RobloxExternal-base and ACK under the [JATOS BASE LICENSE](assets/LICENSE). The [Inconsolata font](assets/Inconsolata.ttf) is distributed under the [SIL Open Font License](assets/OFL.txt).
