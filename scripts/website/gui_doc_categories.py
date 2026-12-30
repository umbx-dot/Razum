GUI_DOC_CATEGORIES = [
    ("windowing", "Windowing, Display & Lifecycle", "Open native or offscreen windows, drive the frame loop, and query viewport size."),
    ("layout", "Layout, Splitters & Docking", "Structured rows, columns, panels, resizable split panes, dock headers, and scroll areas."),
    ("controls", "ImGui-Grade Controls", "Immediate-mode buttons, sliders, editors, pickers, tables, plots, menus, modals, and drag-reorder lists."),
    ("overlay", "Overlay HUD, Keybinds & Click-Through", "Transparent always-on-top overlays, hit-tested input regions, keybind capture, watermarks, and HUD lists."),
    ("glass", "Floating Frosted Glass & GPU Kawase Blur", "Translucent vibrancy windows, frosted surfaces, glass docks, and optional GPU Dual-Kawase blur."),
    ("media", "Images, Audio, Video & Hardware Codecs", "Decode and draw images, mix WAV/tone audio, play video, and probe native hardware codecs."),
    ("dialogs", "Native Dialogs & Notifications", "OS file open/save dialogs, folder pickers, message boxes, and desktop notifications."),
    ("input", "Input, Keyboard, Touch, Clipboard & IME", "Keyboard shortcuts, mouse/scroll state, multi-touch, clipboard access, IME, and drag-dropped files."),
    ("canvas", "Canvas Drawing & Themes", "Vector primitives, Bezier curves, radial progress rings, gradients, clipping, and theme presets."),
]

INTERNAL_EXACT = {
    "CoTaskMemFree", "GetOpenFileNameA", "GetSaveFileNameA",
    "SHBrowseForFolderA", "SHGetPathFromIDListA",
    "waveOutClose", "waveOutOpen", "waveOutPrepareHeader", "waveOutUnprepareHeader", "waveOutWrite",
    "gui_allocate", "gui_animate", "gui_begin_box", "gui_caret_at", "gui_clear_keys",
    "gui_clicked", "gui_connect", "gui_copy_event", "gui_corner", "gui_create_font",
    "gui_create_fonts", "gui_cut_event", "gui_disconnect", "gui_draw_font_glyph",
    "gui_draw_glass_surface", "gui_draw_grip_dots", "gui_draw_image", "gui_draw_segment",
    "gui_edit", "gui_edit_command", "gui_fill_pixels", "gui_glyph", "gui_hovered",
    "gui_input_ext_end_frame", "gui_input_shift", "gui_input_symbol", "gui_insert_paste",
    "gui_next_id", "gui_paste_event", "gui_paste_ready", "gui_plot_bounds", "gui_poll_event",
    "gui_prefix_width", "gui_present", "gui_push", "gui_push_event", "gui_receive",
    "gui_release_font", "gui_remove", "gui_render", "gui_resize_buffer", "gui_rounded_path",
    "gui_send", "gui_shape", "gui_shape_edge", "gui_span", "gui_start", "gui_step",
    "gui_symbol_edit", "gui_text_click", "gui_text_drag", "gui_text_layout", "gui_type",
    "gui_wait", "gui_wide", "gui_window_options_valid", "gui_window_procedure",
    "gui_monitor_rectangle", "gui_rgba_to_argb_premul", "gui_audio_clamp_sample",
    "gui_audio_sin", "gui_video_clamp_u8", "gui_overlay_drag_hit", "gui_overlay_point_in_region",
    "gui_gpu_ensure_pyramid", "gui_glass_box_blur_h", "gui_glass_box_blur_v",
    "gui_glass_blur_extract", "gui_glass_ensure_scratch", "gui_glass_clamp_byte",
    "gui_glass_blend_over", "gui_glass_mix_color", "gui_glass_sdf",
    "gui_hw_ascii_lower", "gui_hw_escape_quoted", "gui_hw_file_probe", "gui_hw_has_ext_ci",
    "gui_hw_has_ffmpeg", "gui_hw_is_android", "gui_hw_sleep_ms",
}

INTERNAL_PREFIXES = (
    "Gdip", "android_hw_codec_", "darwin_", "gui_audio_device_", "gui_avf_", "gui_canvas_",
    "gui_darwin_", "gui_dialog_platform_", "gui_dlg_", "gui_font_", "gui_gpu_platform_",
    "gui_hw_platform_", "gui_ios_", "gui_metal_", "gui_mf_", "gui_note_", "gui_te_",
    "gui_titlebar_", "gui_wav_", "gui_win_", "gui_wl_", "gui_word_", "gui_x11_", "gui_xkb_",
    "gui_y4m_",
)

INTERNAL_SUFFIXES = ("_source",)

EXACT_MAP = {
    "gui_open": "windowing", "gui_open_ex": "windowing", "gui_open_offscreen": "windowing",
    "gui_open_overlay": "windowing", "gui_open_overlay_ex": "windowing", "gui_frame": "windowing",
    "gui_begin_frame": "windowing", "gui_finish_frame": "windowing", "gui_close": "windowing",
    "gui_content_width": "windowing", "gui_content_height": "windowing", "gui_pixel": "windowing",
    "gui_wake_after": "windowing", "gui_set_dark": "windowing", "gui_system_dark": "windowing",
    "gui_set_font": "windowing", "gui_set_window_opacity": "glass", "gui_set_window_vibrancy": "glass",
    "gui_open_floating_glass": "glass", "gui_begin_row": "layout", "gui_begin_column": "layout",
    "gui_begin_panel": "layout", "gui_end": "layout", "gui_available_width": "layout",
    "gui_column_width": "layout", "gui_space": "layout", "gui_separator": "layout",
    "gui_split_h": "layout", "gui_split_v": "layout", "gui_dock_bar": "layout",
    "gui_scroll_area_begin": "layout", "gui_scroll_area_end": "layout",
    "gui_open_file_dialog": "dialogs", "gui_save_file_dialog": "dialogs",
    "gui_select_folder_dialog": "dialogs", "gui_notify": "dialogs", "gui_message_box": "dialogs",
    "gui_reorder_list": "controls", "gui_watermark": "overlay", "gui_keybind": "overlay",
    "gui_multi_combo": "overlay", "gui_sidebar_nav": "overlay", "gui_key_name": "overlay",
    "gui_draw_outlined_text": "overlay", "gui_draw_corner_box": "overlay",
    "gui_draw_pixel_box": "overlay", "gui_set_overlay_input_regions": "overlay",
    "gui_set_overlay_drag_rect": "overlay", "gui_clipboard_copy": "input",
    "gui_clipboard_paste": "input", "gui_clipboard_get": "input", "gui_clipboard_set": "input",
    "gui_modifiers": "input", "gui_set_modifiers": "input", "gui_primary_mod": "input",
    "gui_primary_shortcut": "input", "gui_shortcut": "input", "gui_hid_to_key": "input",
    "gui_dropped_file": "input", "gui_dropped_file_count": "input",
    "gui_fill": "canvas", "gui_stroke": "canvas", "gui_circle": "canvas", "gui_line": "canvas",
    "gui_shadow": "canvas", "gui_push_clip": "canvas", "gui_pop_clip": "canvas",
    "gui_measure_text": "canvas", "gui_apply_theme_preset": "canvas", "gui_set_accent": "canvas",
    "gui_set_palette": "canvas", "gui_step_theme": "canvas", "gui_mix": "canvas",
    "gui_fade": "canvas", "gui_hsv_to_argb": "canvas", "gui_argb_to_hsv": "canvas",
    "gui_format_i32": "canvas", "gui_format_f2": "canvas",
}

PREFIX_MAP = (
    ("gui_overlay_", "overlay"), ("gui_groupbox_", "overlay"), ("gui_hud_list_", "overlay"),
    ("gui_glass_", "glass"), ("gui_begin_glass_", "glass"), ("gui_begin_floating_glass", "glass"),
    ("gui_gpu_", "glass"), ("gui_kawase_", "glass"),
    ("gui_image", "media"), ("gui_sound_", "media"), ("gui_audio_", "media"),
    ("gui_video_", "media"), ("gui_hw_", "media"),
    ("gui_key_", "input"), ("gui_mouse_", "input"), ("gui_scroll_", "input"),
    ("gui_touch_", "input"), ("gui_pinch_", "input"), ("gui_ime_", "input"),
    ("gui_draw_", "canvas"),
    ("gui_button", "controls"), ("gui_checkbox", "controls"), ("gui_switch", "controls"),
    ("gui_pill_toggle", "controls"), ("gui_slider", "controls"), ("gui_drag_", "controls"),
    ("gui_combo", "controls"), ("gui_radio_button", "controls"), ("gui_listbox", "controls"),
    ("gui_tabs", "controls"), ("gui_segmented_control", "controls"), ("gui_selectable", "controls"),
    ("gui_collapsing_header", "controls"), ("gui_tree_node", "controls"), ("gui_color_", "controls"),
    ("gui_plot_", "controls"), ("gui_table_", "controls"), ("gui_text_editor", "controls"),
    ("gui_menu_", "controls"), ("gui_modal_", "controls"), ("gui_tooltip", "controls"),
    ("gui_toast", "controls"), ("gui_floating_window_", "controls"), ("gui_spinner", "controls"),
    ("gui_progress", "controls"), ("gui_input", "controls"), ("gui_badge", "controls"),
    ("gui_label", "controls"), ("gui_heading", "controls"), ("gui_strong", "controls"),
    ("gui_muted", "controls"), ("gui_text", "controls"),
)


def classify_gui_symbol(name: str, subpkg: str = "") -> str:
    if name in INTERNAL_EXACT:
        return "internal"
    if any(name.startswith(p) for p in INTERNAL_PREFIXES):
        return "internal"
    if any(name.endswith(s) for s in INTERNAL_SUFFIXES):
        return "internal"
    if name in EXACT_MAP:
        return EXACT_MAP[name]
    for prefix, cat in PREFIX_MAP:
        if name.startswith(prefix):
            return cat
    return "internal"


PACKAGE_DOC_CATEGORIES = {
    "gui": (GUI_DOC_CATEGORIES, classify_gui_symbol),
}
