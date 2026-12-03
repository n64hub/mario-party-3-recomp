// Character Models, an option on the General tab: Original, the default, draws each character with the model a scene
// picks, as on the console, and High Detail with the high one everywhere.
//
// Each of the eight characters has three models, high, medium and low detail, files of their own in the character's
// directory of the game's file system. The game keeps them in a table in main at 0x800A178C, 0x18 bytes a character
// (by GwPlayer's chr): the directory's file id (dir << 16) at 0x0, then the three models' file numbers, low at 0x4,
// high at 0x8 and medium at 0xC (0xA2, 0xA0 and 0xA1 for seven of them, 3, 0 and 1 for Daisy, whose directory is laid
// out apart; the high file is the biggest in each). A minigame or screen takes the one it wants from the table and
// loads it with DataRead (func_8000B108_main, which makes a model from a file, reads it so), so us.toml's hooks at the
// start of DataRead, DataReadTemp and DataReadNum ask mp3_character_model_file for the file to read in its place: a
// character's low or medium model is its high one. The models share the character's skeleton and motions, which the
// game loads by character alone (func_80017BB8_main(chr, motion)), so any of the three plays them.
//
// All but the face. A scene animates a character's face (the eyes) with HmfAnimCreate(model, data, 0, texture name),
// the texture's name and the animation's file by the model's detail: main's func_80017790_main takes the name from a
// table of 16 a detail at 0x800A063C (low, the characters' `c000n_0_DEF` to `c301n_0_DEF`), 0x800A067C (medium) and
// 0x800A06BC (high, `c000l_0_DEF` to `c301l_0_DEF`, the medium's names too), and the low model's animation is the
// character's motion 0xA3, the other two's 0xA4 (0x800A06FC's rows, by detail). The high model has no texture of the
// low one's name, so HmfAnimCreate fails, -1, and the scene writes the animation's flags at entry -1 of its table,
// D_800D1714_main, in the heap block before it (the party setup did, then crashed in the next HuMemMemoryAlloc). The
// scene then sets the animation playing on the model with func_80032694_main(model, anim, 0, texture name), which looks
// the name up among the textures loaded, and with no texture of the low name it fails too: the face never moves, and
// shows the texture as stored, half shut for Luigi, Peach, Yoshi and Daisy in the party setup. So where the model is
// swapped, mp3_character_model_file reads motion 0xA4 for 0xA3, and us.toml's hooks at the start of HmfAnimCreate and
// func_80032694_main ask mp3_character_face_name for the high table's name in place of a low one's.
//
// A scene's models are swapped or not as a whole, from when the scene sets its 3D up (func_800222B0_main, whose start
// mp3_character_models_setup is hooked to), since its models and their faces must agree. The game does that when a
// scene asks for 3D buffers of other sizes than the last (omOvlGotoEx compares D_800CD2F4_main, the display list's,
// with the overlay's row of D_800A1920_main), so when the option is changed, a model read in the scene makes the
// display list's size odd, a size no overlay asks for, and the next scene sets its 3D up again with the option's
// value.

#include <cstring>
#include <string>
#include <vector>

#include "recomp.h"
#include "librecomp/config.hpp"
#include "recompui/config.h"
#include "marioparty3.h"

namespace {
    enum class Detail {
        Original,
        High,
        OptionCount
    };
    const std::vector<recomp::config::ConfigOptionEnumOption> detail_options = {
        {Detail::Original, "Original", "Original"},
        {Detail::High, "High", "High Detail"},
    };
    const std::string option = "character_models";

    constexpr gpr MODEL_TABLE = (gpr)(int32_t)0x800A178C;
    constexpr int CHARACTERS = 8;
    constexpr int ROW = 0x18;
    constexpr int DIR = 0x0;
    constexpr int LOW = 0x4;
    constexpr int HIGH = 0x8;
    constexpr int MEDIUM = 0xC;

    // func_80017BB8_main's tables: a character's directory (dir << 16), Daisy's (chr 7) motions one by one, each
    // dir << 8 | file.
    constexpr gpr MOTION_DIRS = (gpr)(int32_t)0x800A0728;
    constexpr gpr DAISY_MOTIONS = (gpr)(int32_t)0x800A0748;
    constexpr int DAISY = 7;
    // The face's animation: the low model's motion, the medium and high models'.
    constexpr uint32_t LOW_FACE = 0xA3;
    constexpr uint32_t FACE = 0xA4;
    // The face textures' names, a pointer a character.
    constexpr gpr LOW_FACE_NAMES = (gpr)(int32_t)0x800A063C;
    constexpr gpr HIGH_FACE_NAMES = (gpr)(int32_t)0x800A06BC;

    // The display list's size in commands the next scene asks for.
    constexpr gpr LIST_SIZE_WANTED = (gpr)(int32_t)0x800CD2F4;

    // Whether the scene's models are swapped, from when it set its 3D up.
    bool swapping = false;

    bool high_detail() {
        auto value = recompui::config::get_general_config().get_option_value(option);
        return static_cast<Detail>(std::get<uint32_t>(value)) == Detail::High;
    }

    // func_80017BB8_main(chr, motion): the file id of a character's motion.
    uint32_t motion_file(uint8_t* rdram, int chr, uint32_t motion) {
        if (chr == DAISY) {
            uint32_t entry = MEM_HU(motion * 2, DAISY_MOTIONS);
            return (entry & 0xFF00) << 8 | (entry & 0xFF);
        }
        return (uint32_t)MEM_W(chr * 4, MOTION_DIRS) | motion;
    }

    bool same_name(uint8_t* rdram, gpr a, gpr b) {
        for (int i = 0; i < 32; i++) {
            char ca = (char)MEM_B(i, a);
            if (ca != (char)MEM_B(i, b)) {
                return false;
            }
            if (ca == 0) {
                return true;
            }
        }
        return false;
    }
}

void marioparty::add_character_models_option(recomp::config::Config& general) {
    general.add_enum_option(
        option,
        "Character Models",
        "Which of a character's models the game draws. Each character has a high, a medium and a low detail one, and "
        "many minigames and screens use the medium or low one."
        "<br/>"
        "<b>High Detail:</b> the high detail one everywhere. Takes effect from the next minigame or screen. "
        "<b>Original:</b> the one each scene picks, as on the console.",
        detail_options,
        Detail::Original
    );
}

// A scene sets its 3D up: its models are swapped or not by the option now.
extern "C" void mp3_character_models_setup() {
    swapping = high_detail();
}

// The file id (dir << 16 | file) DataRead, DataReadTemp or DataReadNum reads in place of the one asked for.
extern "C" uint32_t mp3_character_model_file(uint8_t* rdram, uint32_t file) {
    if (high_detail() != swapping) {
        MEM_H(0, LIST_SIZE_WANTED) = MEM_HU(0, LIST_SIZE_WANTED) | 1;
    }
    if (!swapping) {
        return file;
    }
    uint32_t dir = file & 0xFFFF0000;
    for (int c = 0; c < CHARACTERS; c++) {
        gpr row = MODEL_TABLE + c * ROW;
        if ((uint32_t)MEM_W(DIR, row) != dir) {
            continue;
        }
        uint32_t number = file & 0xFFFF;
        if (number == (uint32_t)MEM_W(LOW, row) || number == (uint32_t)MEM_W(MEDIUM, row)) {
            return dir | (uint32_t)MEM_W(HIGH, row);
        }
        if (file == motion_file(rdram, c, LOW_FACE)) {
            return motion_file(rdram, c, FACE);
        }
        return file;
    }
    return file;
}

// The texture name HmfAnimCreate and func_80032694_main look for in place of the one asked for: a character's low model's face is the high
// one's.
extern "C" gpr mp3_character_face_name(uint8_t* rdram, gpr name) {
    if (!swapping || name == 0) {
        return name;
    }
    for (int c = 0; c < CHARACTERS; c++) {
        if (same_name(rdram, name, (gpr)MEM_W(c * 4, LOW_FACE_NAMES))) {
            return (gpr)MEM_W(c * 4, HIGH_FACE_NAMES);
        }
    }
    return name;
}

