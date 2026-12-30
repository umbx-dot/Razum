GUI_AND_FFI_RECIPES = [
    (
        "imgui-overlay-hud",
        "ImGui-Grade Overlay UI, Keybinds & Click-Through HUD",
        "Build a sleek native overlay menu with theme presets, sidebar navigation, interactive keybind capture, multi-select combos, live plots, color picker, and OS-level click-through region shaping across Linux, Windows, macOS, iOS, and Android.",
        '''import (
    "gui"
)

func main() {
    if !gui_open("Razum Overlay Studio", 960, 620) {
        return
    }
    gui_apply_theme_preset(GUI_THEME_CARBON)

    var nav i32 = 0
    var kb_key i32 = GUI_KEY_INSERT
    var kb_mode i32 = GUI_BIND_TOGGLE
    var kb_cap bool = false
    var mask u32 = 5
    var blur float = 0.65
    var accent u32 = gui_hsv_to_argb(82.0, 0.82, 0.94, 1.0)
    var tabs [3]string = {"General", "Overlay", "Themes"}
    var layers [3]string = {"Glass Blur", "HUD Grid", "FPS Plot"}
    var frametimes [8]float = {4.1, 4.3, 4.0, 4.2, 3.9, 4.1, 4.0, 3.8}

    for gui_frame() {
        gui_overlay_begin_regions()
        gui_watermark("RAZUM UI", "120 Hz | Dual-Kawase", 16, 12)
        gui_begin_row()
        gui_sidebar_nav(&nav, tabs, 140)
        gui_groupbox_begin("Inspector", 340)
        gui_keybind("Toggle Overlay", &kb_key, &kb_mode, &kb_cap)
        gui_multi_combo("Active Layers", &mask, layers)
        gui_slider_float("Blur Strength", &blur, 0.0, 1.0)
        gui_color_edit("Accent", &accent, true)
        gui_plot_lines("Frame Time (ms)", frametimes, 0.0, 10.0, 84.0)
        gui_groupbox_end()
        gui_end()
        gui_overlay_sync_regions()
    }
    gui_close()
}''',
        "gui overlay hud imgui keybind multi_combo theme carbon glass",
    ),
    (
        "gpu-glass-hw-media",
        "GPU Dual-Kawase Frosted Glass & Hardware Video/Audio",
        "Initialize optional GPU acceleration (Metal, Vulkan/GLES, or D3D11) with automatic software Kawase fallback and decode MP4/H.264/AAC using native OS hardware codecs (AVFoundation, Media Foundation, VA-API, AMediaCodec).",
        '''import (
    "stdio"
    "gui"
)

func main() {
    gpu_ok := gui_gpu_init()
    print("GPU backend:", gui_gpu_backend_name(), "available:", gpu_ok)

    var caps GuiHwCaps
    gui_hw_query_caps(&caps)
    print("HW media backend:", gui_hw_codec_name(), "H.264:", caps.h264, "AAC:", caps.aac)

    var vid GuiVideo
    if gui_video_open_hw(&vid, "clip.mp4") {
        gui_video_play(&vid)
    }
    gui_gpu_close()
}''',
        "gpu metal vulkan d3d11 kawase blur glass hw video mp4 h264 audio aac",
    ),
    (
        "packages-and-bindgen",
        "Packages (rz add / razum.lock) & C FFI Bindgen (rz bindgen)",
        "Add local or git dependencies with SHA-256 lockfile verification and auto-generate idiomatic Razum extern bindings directly from C headers.",
        '''rz init app
cd app
rz add ./shared_math
rz add github.com/umbx-dot/example@v1.0.0
rz deps
rz bindgen /usr/include/sqlite3.h --lib sqlite3 -o src/sqlite3.rz
rz build --release''',
        "rz add remove deps bindgen c ffi extern header lockfile sha256",
    ),
]
