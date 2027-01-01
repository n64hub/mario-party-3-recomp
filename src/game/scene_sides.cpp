// Slot Synch's stage past its picture's sides (patches/slot_synch.c, which makes the textures drawn here and says what
// they are): drawn where the game draws the picture's first sheet, its sky, and so under the whole stage.
//
// - mp3_scene_sides(textures, widest, line), a native patches/widescreen.c calls as a scene starts: the scene's sides'
//   textures (0 for none), how wide its picture is zoomed, in hundredths of its height, and the line of the 4:3 screen it
//   is zoomed about.
// - mp3_scene_sides_start(rdram, gfx, sprite), from us.toml's hook where a sprite's drawing starts (func_800579E4_main),
//   with the address of the display list's pointer.
//
// The picture is drawn by the engine's zoom_to_sides, each place as many times as far from the screen's middle and that
// line as it is zoomed, to a quarter pixel; the sides are placed the same way, so the stage's lines meet at its edges.

#include <algorithm>
#include <cmath>
#include <vector>

#include "recomp.h"
#include "librecomp/helpers.hpp"
#include "../../lib/mario-party-engine/src/display_list.h"

namespace {
    using mp_display_list::SCREEN_H;
    using mp_display_list::SCREEN_W;
    constexpr int32_t HALF = SCREEN_W / 2;

    // patches/slot_synch.h's.
    constexpr int32_t SIDE_COLUMNS = 42;
    constexpr int32_t SIDES_W = 64;
    constexpr int32_t SIDES_CLOUD = 44;
    constexpr int32_t SKY_ROWS = 81;
    constexpr int32_t CLOUD_COLUMNS = 20;

    // The rows of a texture 64 texels wide that the RDP's texture memory holds, and those drawn of them: the last is
    // what the one before it is filtered with.
    constexpr int32_t ROWS_LOADED = 32;
    constexpr int32_t ROWS_DRAWN = 31;

    constexpr gpr OVERLAY = (gpr)(int32_t)0x800CE200;
    constexpr int32_t SLOT_SYNCH = 0x14;
    // The sky's sheet.
    constexpr int32_t SKY_W = 320;
    constexpr int32_t SKY_H = 84;

    uint32_t side_textures = 0;
    float side_widest = 0.0f;
    int32_t side_line = SCREEN_H / 2;

    void command(std::vector<GfxCommand>& out, uint32_t w0, uint32_t w1) {
        out.emplace_back();
        out.back().values.word0 = w0;
        out.back().values.word1 = w1;
    }

    // Where a place of the 4:3 screen's is zoomed to, in quarter pixels.
    int32_t zoomed(int32_t at, int32_t centre, float zoom) {
        return (int32_t)std::lround((centre + (at - centre) * zoom) * 4.0f);
    }

    // Rows top to bottom of a texture's columns from column on, width of them, at x of the 4:3 screen, zoomed.
    void piece(std::vector<GfxCommand>& out, int32_t x, int32_t width, int32_t top, int32_t bottom, int32_t column,
               float zoom) {
        int32_t left = zoomed(x, HALF, zoom), upper = zoomed(top, side_line, zoom);
        // The texel at the rectangle's corner, a quarter pixel's rounding from the piece's own (s10.5).
        float from_x = HALF + (left / 4.0f - HALF) / zoom - x + column;
        float from_y = side_line + (upper / 4.0f - side_line) / zoom;
        int32_t step = (int32_t)std::lround(1024.0f / zoom);
        size_t n = out.size();
        out.resize(n + 3);
        gEXTextureRectangle(&out[n], G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, left, upper, zoomed(x + width, HALF, zoom),
                            zoomed(bottom, side_line, zoom), 0, (int32_t)std::lround(from_x * 32.0f),
                            (int32_t)std::lround(from_y * 32.0f), step, step);
    }

    // The rows from top of a texture of RGBA 5551, ROWS_LOADED of them at most, loaded and made tile 0.
    void load(std::vector<GfxCommand>& out, uint32_t texture, int32_t top) {
        constexpr uint32_t RGBA16 = 2 << 19;
        constexpr uint32_t LINE = (SIDES_W * 2 / 8) << 9;
        constexpr uint32_t CLAMP = (2 << 18) | (2 << 8);
        uint32_t last = std::min(top + ROWS_LOADED, SCREEN_H) - 1;
        uint32_t first_corner = (uint32_t)top * 4, last_corner = ((SIDES_W - 1) * 4) << 12 | (last * 4);
        command(out, 0xFD000000 | RGBA16 | (SIDES_W - 1), texture);              // gDPSetTextureImage
        command(out, 0xF5000000 | RGBA16 | LINE, 7 << 24);                       // gDPSetTile, the one to load by
        command(out, 0xE6000000, 0);                                             // gDPLoadSync
        command(out, 0xF4000000 | first_corner, (7 << 24) | last_corner);        // gDPLoadTile
        command(out, 0xE7000000, 0);                                             // gDPPipeSync
        command(out, 0xF5000000 | RGBA16 | LINE, CLAMP);                         // gDPSetTile
        command(out, 0xF2000000 | first_corner, last_corner);                    // gDPSetTileSize
    }
}

extern "C" void mp3_scene_sides(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    side_textures = (uint32_t)ctx->r4;
    side_widest = (int32_t)ctx->r5 / 100.0f;
    side_line = (int32_t)ctx->r6;
}

extern "C" void mp3_scene_sides_start(uint8_t* rdram, gpr gfx, gpr sprite) {
    if ((side_textures == 0) || ((int32_t)MEM_W(0, OVERLAY) != SLOT_SYNCH)) {
        return;
    }
    float aspect = mp_display_list::picture_aspect();
    if (aspect <= side_widest + 0.001f) {
        return;
    }
    gpr data = (gpr)(int32_t)MEM_W(0x84, sprite);
    if (data == 0) {
        return;
    }
    gpr frame = (gpr)(int32_t)MEM_W(0x0, data) + MEM_H(0x90, sprite) * 12;
    if ((MEM_HU(0x4, frame) != SKY_W) || (MEM_HU(0x6, frame) != SKY_H)) {
        return;
    }
    float zoom = side_widest / (4.0f / 3.0f);
    // How far past the picture's edge the window reaches, in the picture's pixels, and the repeats that cover it.
    float past = SCREEN_H / 2.0f * aspect / zoom - HALF;
    int32_t repeats = std::min((int32_t)std::ceil(past / SIDE_COLUMNS), 16);

    std::vector<GfxCommand> out(5);
    gEXEnable(&out[0]);
    gEXPushScissor(&out[1]);
    mp_display_list::scissor_whole_window(&out[2]);
    gEXSetRectAspect(&out[4], G_EX_ASPECT_ADJUST);
    // What the game's sprites set for themselves, each of them: the texture as it is, filtered as the sky is.
    uint32_t filter = ((uint32_t)MEM_W(0x24, sprite) >> 2) & 3;
    command(out, 0xE7000000, 0);                   // gDPPipeSync
    command(out, 0xE3000A01, 0);                   // gDPSetCycleType(G_CYC_1CYCLE)
    command(out, 0xE3001001, 0);                   // gDPSetTextureLUT(G_TT_NONE)
    command(out, 0xE3001201, filter << 12);        // gDPSetTextureFilter
    command(out, 0xE2001E01, 0);                   // gDPSetAlphaCompare(G_AC_NONE)
    command(out, 0xE200001C, 0x0F0A4000);          // gDPSetRenderMode(G_RM_OPA_SURF, G_RM_OPA_SURF2)
    command(out, 0xFCFFFFFF, 0xFFFCF279);          // gDPSetCombineMode(G_CC_DECALRGBA, G_CC_DECALRGBA)
    for (int32_t side = 0; side < 2; side++) {
        uint32_t texture = side_textures + side * SIDES_W * SCREEN_H * 2;
        for (int32_t top = 0; top < SCREEN_H; top += ROWS_DRAWN) {
            int32_t bottom = std::min(top + ROWS_DRAWN, SCREEN_H);
            load(out, texture, top);
            for (int32_t k = 0; k < repeats; k++) {
                int32_t x = (side == 0) ? -(k + 1) * SIDE_COLUMNS : SCREEN_W + k * SIDE_COLUMNS;
                piece(out, x, SIDE_COLUMNS, top, bottom, 1, zoom);
            }
            // One column more under the picture, whose edge column may cover its outermost pixel in part.
            int32_t under = (side == 0) ? 0 : SCREEN_W - 1;
            piece(out, under, 1, top, bottom, (side == 0) ? 1 : SIDE_COLUMNS, zoom);
            if (top < SKY_ROWS) {
                int32_t sky = std::min(bottom, SKY_ROWS);
                piece(out, (side == 0) ? -CLOUD_COLUMNS : SCREEN_W, CLOUD_COLUMNS, top, sky, SIDES_CLOUD, zoom);
                piece(out, under, 1, top, sky, (side == 0) ? SIDES_CLOUD + CLOUD_COLUMNS - 1 : SIDES_CLOUD, zoom);
            }
            command(out, 0xE7000000, 0);
        }
    }
    size_t n = out.size();
    out.resize(n + 2);
    gEXPopScissor(&out[n]);
    gEXSetRectAspect(&out[n + 1], G_EX_ASPECT_AUTO);
    mp_display_list::emit(rdram, gfx, out.data(), (int)out.size());
}
