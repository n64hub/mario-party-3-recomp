// A board's map view (Z before a roll: the whole board, MBMapFullMain) in a window wider than 4:3. Its picture, the
// spaces drawn on it and the marks (the Star, Boo) are zoomed together to fill the window (patches/widescreen.c's
// widescreen_map_view), the marks by the engine as pieces of the scene's picture (mp_hud_sprite_behind). The four
// players' names are at the window's sides, where the HUD placement has them (mp_hud_side_member), and the line from
// each to its player runs between the two places. The game places them all once, for 4:3, so they are drawn at these
// places and put back after each: what is in the game's memory doesn't depend on the window (an online match compares
// it).
//
// - mp3_map_view(marks, top, bottom, places), a native patches/widescreen.c calls as the view opens, with its marks'
//   sprite group, the lines of the 4:3 screen its spaces and marks reach to, which stay in the window, and the marks'
//   places, s16s: how many, then an x and a y each; marks -1 as it closes.
// - mp3_map_line(), a native too: the line of the 4:3 screen the view is zoomed about in this window.
// - mp3_map_names(rdram, group), from us.toml's hook where the view has placed the names' sprites.
// - mp3_map_sprite_start(rdram, sprite) and mp3_map_sprite_end(rdram), from us.toml's hooks around each sprite drawn
//   (func_800579E4_main).

#include <algorithm>
#include <cmath>
#include <vector>

#include "recomp.h"
#include "librecomp/helpers.hpp"
#include "../../lib/mario-party-engine/src/display_list.h"

extern "C" void mp_hud_side_member(uint8_t* rdram, gpr group, int32_t members, int32_t member, int32_t x);
extern "C" void mp_hud_sprite_behind(uint8_t* rdram, int32_t behind);
extern "C" void mp_hud_sprite_at(uint8_t* rdram, float x, float y);

namespace {
    constexpr int PLAYERS = 4;
    constexpr float MIDDLE_X = 160.0f;
    constexpr float WIDTH = 320.0f;
    constexpr float HEIGHT = 240.0f;

    constexpr gpr GROUPS = (gpr)(int32_t)0x800CDD70;   // the sprite groups, by number
    constexpr gpr NAMES_X = (gpr)(int32_t)0x801007F4;  // the names' places, s16s
    constexpr gpr NAMES_Y = (gpr)(int32_t)0x801007FC;
    constexpr gpr PLAYERS_X = (gpr)(int32_t)0x80102A88; // the players' places on the map, s16s
    constexpr gpr PLAYERS_Y = (gpr)(int32_t)0x80102A90;
    constexpr gpr LINES = (gpr)(int32_t)0x80102A98;    // the lines' objects: member 0 the line, member 1 its end's dot

    // A group's number in such an object, and in a group how many members it has and their addresses.
    constexpr int OBJECT_GROUP = 0xA;
    constexpr int GROUP_COUNT = 0xA;
    constexpr int GROUP_MEMBERS = 0x10;

    // A sprite's fields the line is drawn by, floats. Its rotation is in degrees, 0 straight down the screen and 90 to
    // the right, as MBVecAngleGet's angles are.
    constexpr int SPRITE_X = 0x4;
    constexpr int SPRITE_Y = 0x8;
    constexpr int SPRITE_SCALE_Y = 0x1C;
    constexpr int SPRITE_ROTATION = 0x20;
    constexpr int FIELDS[] = {SPRITE_X, SPRITE_Y, SPRITE_SCALE_Y, SPRITE_ROTATION};
    constexpr float LINE_LENGTH = 32.0f; // the line's picture

    // A name's box, half its size, about its place, and a mark's on the 4:3 screen.
    constexpr float NAME_X = 42.0f;
    constexpr float NAME_Y = 11.0f;
    constexpr float MARK = 12.0f;

    struct Place {
        float x;
        float y;
    };

    int32_t marks_group = -1; // -1 while no map view is open
    float reach_top = 0.0f;
    float reach_bottom = HEIGHT;
    std::vector<Place> marks_at;
    int zoomed_about = (int)HEIGHT / 2; // the line, as mp3_map_line last had it

    gpr drawn = 0; // the line's sprite being drawn, its fields as the game had them
    int32_t kept[4];

    gpr group_at(uint8_t* rdram, int32_t number) {
        return (number >= 0) ? (gpr)(int32_t)MEM_W(number * 4, GROUPS) : 0;
    }

    gpr member_of(uint8_t* rdram, gpr group, int member) {
        return (gpr)(int32_t)MEM_W(GROUP_MEMBERS + member * 4, group);
    }

    bool has_member(uint8_t* rdram, gpr group, gpr sprite) {
        int count = (group != 0) ? MEM_H(GROUP_COUNT, group) : 0;
        for (int i = 0; i < count; i++) {
            if (member_of(rdram, group, i) == sprite) {
                return true;
            }
        }
        return false;
    }

    int32_t word(float value) {
        union { float f; int32_t w; } u;
        u.f = value;
        return u.w;
    }

    // How many times as large as at 4:3 the map is drawn.
    float zoom() {
        return std::max(std::min(mp_display_list::picture_aspect() * HEIGHT / WIDTH, HEIGHT / (reach_bottom - reach_top)), 1.0f);
    }

    // How far out from 4:3's place a name is drawn at its side.
    float names_out() {
        if (mp_display_list::picture_is_4x3()) {
            return 0.0f;
        }
        float out = (HEIGHT * mp_display_list::picture_aspect() - WIDTH) / 2.0f * mp_display_list::hud_share();
        return std::max(out, 0.0f);
    }

    // How much of the marks is under the names, in pixels, with the 4:3 screen's line top at the window's top.
    float marks_covered(uint8_t* rdram, float top) {
        float z = zoom(), covered = 0.0f;
        for (int p = 0; p < PLAYERS; p++) {
            float x = MEM_H(p * 2, NAMES_X), y = MEM_H(p * 2, NAMES_Y);
            x += (x < MIDDLE_X) ? -names_out() : names_out();
            for (const Place& mark : marks_at) {
                float w = NAME_X + MARK * z - std::fabs(MIDDLE_X + (mark.x - MIDDLE_X) * z - x);
                float h = NAME_Y + MARK * z - std::fabs((mark.y - top) * z - y);
                covered += std::max(w, 0.0f) * std::max(h, 0.0f);
            }
        }
        return covered;
    }

    // The line the map is zoomed about: the one that leaves its spaces and marks as much room above as below, moved
    // where a name would be over a mark, as far as they all stay in the window.
    int line(uint8_t* rdram) {
        float z = zoom(), lines = HEIGHT / z;
        if (z <= 1.001f) {
            return (int)HEIGHT / 2;
        }
        float lowest = std::max(reach_bottom - lines, 0.0f), highest = std::min(reach_top, HEIGHT - lines);
        float even = std::clamp((reach_top + reach_bottom - lines) / 2.0f, 0.0f, HEIGHT - lines);
        float best = even, least = marks_covered(rdram, even);
        for (float step = 1.0f; (least > 0.0f) && (step < HEIGHT); step += 1.0f) {
            for (float top : {even - step, even + step}) {
                float covered = ((top >= lowest) && (top <= highest)) ? marks_covered(rdram, top) : least;
                if (covered < least) {
                    best = top;
                    least = covered;
                }
            }
        }
        return std::clamp((int)std::lround(best / (1.0f - 1.0f / z)), 1, (int)HEIGHT - 1);
    }

    // The line, or the dot at its name, of player p, from where the name is drawn to where the player is.
    void line_start(uint8_t* rdram, gpr sprite, int p, bool dot) {
        float x = MEM_H(p * 2, NAMES_X), y = MEM_H(p * 2, NAMES_Y);
        float to_x = MEM_H(p * 2, PLAYERS_X), to_y = MEM_H(p * 2, PLAYERS_Y);
        x += (x < MIDDLE_X) ? -names_out() : names_out();
        to_x = MIDDLE_X + (to_x - MIDDLE_X) * zoom();
        to_y = zoomed_about + (to_y - zoomed_about) * zoom();

        drawn = sprite;
        for (int i = 0; i < 4; i++) {
            kept[i] = MEM_W(FIELDS[i], sprite);
        }
        MEM_W(SPRITE_X, sprite) = word(x);
        if (!dot) {
            constexpr float DEGREES = 180.0f / 3.14159265f;
            float angle = std::atan2(to_x - x, to_y - y) * DEGREES;
            MEM_W(SPRITE_SCALE_Y, sprite) = word(std::hypot(to_x - x, to_y - y) / LINE_LENGTH);
            MEM_W(SPRITE_ROTATION, sprite) = word((angle < 0.0f) ? angle + 360.0f : angle);
            // The engine lets it past 4:3's sides by where it is: by its end that is further out.
            x = (std::fabs(to_x - MIDDLE_X) > std::fabs(x - MIDDLE_X)) ? to_x : x;
        }
        mp_hud_sprite_at(rdram, x, y);
    }
}

extern "C" void mp3_map_view(uint8_t* rdram, recomp_context* ctx) {
    marks_group = (int32_t)ctx->r4;
    reach_top = (float)(int32_t)ctx->r5;
    reach_bottom = std::max((float)(int32_t)ctx->r6, reach_top + 1.0f);
    marks_at.clear();
    for (int i = 0; i < MEM_H(0, ctx->r7); i++) {
        marks_at.push_back({(float)MEM_H(2 + i * 4, ctx->r7), (float)MEM_H(4 + i * 4, ctx->r7)});
    }
    drawn = 0;
}

extern "C" void mp3_map_line(uint8_t* rdram, recomp_context* ctx) {
    zoomed_about = line(rdram);
    ctx->r2 = zoomed_about;
}

extern "C" void mp3_map_names(uint8_t* rdram, gpr object) {
    gpr group = group_at(rdram, MEM_H(OBJECT_GROUP, object));
    // Two sprites each: the name's box, and the name.
    for (int p = 0; p < PLAYERS; p++) {
        int32_t x = MEM_H(p * 2, NAMES_X);
        mp_hud_side_member(rdram, group, GROUP_MEMBERS, p, x);
        mp_hud_side_member(rdram, group, GROUP_MEMBERS, p + PLAYERS, x);
    }
}

extern "C" void mp3_map_sprite_start(uint8_t* rdram, gpr sprite) {
    drawn = 0;
    if (marks_group < 0) {
        return;
    }
    if (has_member(rdram, group_at(rdram, marks_group), sprite)) {
        mp_hud_sprite_behind(rdram, 1);
        return;
    }
    for (int p = 0; p < PLAYERS; p++) {
        gpr object = (gpr)(int32_t)MEM_W(p * 4, LINES);
        gpr group = (object != 0) ? group_at(rdram, MEM_H(OBJECT_GROUP, object)) : 0;
        if ((group != 0) && ((member_of(rdram, group, 0) == sprite) || (member_of(rdram, group, 1) == sprite))) {
            line_start(rdram, sprite, p, member_of(rdram, group, 1) == sprite);
            return;
        }
    }
}

extern "C" void mp3_map_sprite_end(uint8_t* rdram) {
    if (drawn == 0) {
        return;
    }
    for (int i = 0; i < 4; i++) {
        MEM_W(FIELDS[i], drawn) = kept[i];
    }
    drawn = 0;
}
