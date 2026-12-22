#ifndef __MARIOPARTY3_H__
#define __MARIOPARTY3_H__

#include <string_view>

namespace recomp::config { class Config; }

// The program's id (the name of its config and saves folder) and its name (window title, launcher). A program built
// from this one under a name of its own defines both in its build; this one does not.
#ifndef MP_PROGRAM_ID
#define MP_PROGRAM_ID "MarioParty3Recompiled"
#endif
#ifndef MP_PROGRAM_NAME
#define MP_PROGRAM_NAME "Mario Party 3: Recompiled"
#endif

namespace marioparty {
    inline constexpr std::u8string_view program_id = u8"" MP_PROGRAM_ID;
    inline constexpr std::string_view program_name = MP_PROGRAM_NAME;

    // The game's code sections (register_overlays.cpp) and the patches over it (register_patches.cpp).
    void register_overlays();
    void register_patches();

    // The settings (config.cpp): RecompFrontend's tabs.
    void init_config();

    // Whether 2D Backgrounds is at Zoom to Fill (config.cpp), the scenes of patches/widescreen.c's zoomed_scenes zoomed
    // with it: at 4:3 they are drawn at 4:3.
    bool bg_zoom_2d();

    // Online play's hooks (netplay.cpp): the noise list, the dynamic noise, the settings that must match. Before the
    // first frame.
    void init_netplay();
}

#endif
