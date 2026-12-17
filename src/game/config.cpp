// The settings: RecompFrontend's General, Controls, Graphics, Sound and Mods tabs, with its default bindings. Its own
// Graphics options carry what a recomp needs: Resolution and MS Anti-Aliasing (high resolution), Framerate
// (interpolation to the display's rate) and Aspect Ratio and HUD Placement (widescreen). The General tab ends with the
// board's options, Board Movement and Map Scrolling, which lib/mario-party-engine's src/board_options.cpp words and
// us.toml hooks, then Character Models (src/character_models.cpp in the engine;
// src/game/character_models.cpp swaps the models) and Message Box Text (patches/window_text.c, which asks for it
// through recomp_window_text_clean). The Graphics tab ends with Input Lag
// (src/input_lag.cpp in the engine).

#include <filesystem>

#include "recomp.h"
#include "recompui/config.h"
#include "util/file.h"
#include "../../lib/mario-party-engine/src/board_options.h"
#include "../../lib/mario-party-engine/src/character_models.h"
#include "../../lib/mario-party-engine/src/input_lag.h"
#include "../../lib/mario-party-engine/src/texture_filter.h"
#include "marioparty3.h"


namespace {
    enum class Bg2DMode {
        ZoomToFill,
        Original4x3,
        OptionCount
    };
    const std::vector<recomp::config::ConfigOptionEnumOption> bg_2d_options = {
        {Bg2DMode::ZoomToFill, "ZoomToFill", "Zoom to Fill"},
        {Bg2DMode::Original4x3, "Original4x3", "4:3"},
    };
    const std::string bg_2d_option = "bg_2d_mode";

    enum class WindowText {
        Original,
        HideDuringAnimation,
        OptionCount
    };
    const std::vector<recomp::config::ConfigOptionEnumOption> window_text_options = {
        {WindowText::Original, "Original", "Original"},
        {WindowText::HideDuringAnimation, "HideDuringAnimation", "Hide During Animation"},
    };
    const std::string window_text_option = "window_text";
}

// patches/window_text.c: 1 when a message box's text waits for the box to be open.
extern "C" void recomp_window_text_clean(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    auto value = recompui::config::get_general_config().get_option_value(window_text_option);
    ctx->r2 = (static_cast<WindowText>(std::get<uint32_t>(value)) == WindowText::HideDuringAnimation) ? 1 : 0;
}

extern "C" void recomp_bg_zoom_2d(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    auto value = recompui::config::get_graphics_config().get_option_value(bg_2d_option);
    ctx->r2 = (static_cast<Bg2DMode>(std::get<uint32_t>(value)) == Bg2DMode::ZoomToFill) ? 1 : 0;
}

void marioparty::init_config() {
    std::filesystem::path app_dir = recompui::file::get_app_folder_path();
    if (!app_dir.empty()) {
        std::filesystem::create_directories(app_dir);
    }

    recompui::config::GeneralTabOptions general_options{};
    general_options.has_rumble_strength = true;
    general_options.has_gyro_sensitivity = true;
    general_options.has_mouse_sensitivity = true;
    recomp::config::Config& general = recompui::config::create_general_tab(general_options);
    mp_board_options::add(general);
    mp_character_models::add(general);
    general.add_enum_option(
        window_text_option,
        "Message Box Text",
        "The text of a message box while the box opens and closes.<br/>"
        "<b>Original:</b> drawn squashed with the box as it grows and shrinks, as on the console. "
        "<b>Hide During Animation:</b> shown once the box is fully open, and hidden as it starts to close.",
        window_text_options,
        WindowText::Original
    );
    recompui::config::create_controls_tab();
    recomp::config::Config& graphics = recompui::config::create_graphics_tab();
    mp_texture_filter::default_nearest(graphics);
    mp_input_lag::add(graphics);
    graphics.add_enum_option(
        bg_2d_option,
        "2D Backgrounds",
        "How 320x240 2D backgrounds (board events and intros) are displayed in widescreen.<br/>"
        "<b>Zoom to Fill:</b> zooms 2D backgrounds to fill the widescreen viewport. "
        "<b>4:3:</b> keeps original 4:3 pillarboxing.",
        bg_2d_options,
        Bg2DMode::ZoomToFill
    );
    recompui::config::create_sound_tab();
    recompui::config::create_mods_tab();
    recompui::config::finalize();
}
