// The natives the patches call (patches/syms.ld gives each a dummy address that N64Recomp turns into a call by name).
// The process scheduler's are lib/mario-party-engine's src/process_threads.cpp.
// Also provides Parasol Plummet sky alignment natives (mp_parasol_sky_start, mp_parasol_sky_end) using gEXSetRectAlign,
// and, past 4:3 using gEXTextureRectangle, Snowball Summit's sea (mp_snowball_sea_start, mp_snowball_sea_end), Pump
// Pump Away's white flash (mp_pump_flash_sides) and Popgun Pickoff's backdrop (mp_popgun_house_start,
// mp_popgun_house_end), and Fowl Play's sky drawn again through moved copies of its matrix (mp_fowl_sky_start,
// mp_fowl_sky_end) as Bowser Toss's is (mp_bowser_toss_sky_start, mp_bowser_toss_sky_end), and Etch 'n' Catch's Toad
// outlines and Messy Memory's items and their shadows zoomed with their scenes (mp_etch_outline, mp_messy_item), and
// Thwomp Pull's player heads kept in view on its zoomed pole (mp_thwomp_pull_head_climb).

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <unordered_map>
#include <vector>
#define F3DEX_GBI_2
#include "rt64_extended_gbi.h"

#include "recomp.h"
#include "librecomp/overlays.hpp"
#include "librecomp/helpers.hpp"
#include "marioparty3.h"

// recomp_load_overlays(rom, ram, size): the code sections in that stretch of ROM are now at ram (patches/overlays.c).
extern "C" void recomp_load_overlays(uint8_t* rdram, recomp_context* ctx) {
    u32 rom = _arg<0, u32>(rdram, ctx);
    PTR(void) ram = _arg<1, PTR(void)>(rdram, ctx);
    u32 size = _arg<2, u32>(rdram, ctx);

#ifdef MP_PROCESS_STATS
    if (getenv("MP_PROCESS_LOG") != nullptr) {
        fprintf(stderr, "[processes] overlay ROM %08X at %08X\n", rom, ram);
    }
#endif
    load_overlays(rom, ram, size);
}

namespace {
    struct GfxCmd {
        union {
            struct { uint32_t w0, w1; } words;
            struct { uint32_t word0, word1; } values;
        };
    };

    std::unordered_map<uint32_t, float> last_sky_y;
    bool sky_active = false;
    gpr dl_before_open = 0;
    gpr dl_after_open = 0;
    gpr saved_y_addr = 0;
    uint32_t saved_y_word = 0;

    void emit_cmds(uint8_t* rdram, gpr gfx, const GfxCmd* cmds, int count) {
        gpr dl = (gpr)(int32_t)MEM_W(0, gfx);
        for (int i = 0; i < count; i++) {
            MEM_W(i * 8, dl) = (int32_t)cmds[i].words.w0;
            MEM_W(i * 8 + 4, dl) = (int32_t)cmds[i].words.w1;
        }
        MEM_W(0, gfx) = (int32_t)(dl + count * 8);
    }

    // The console's 8 MB and the patches' RAM after it (patches/patches.ld, to PATCH_RAM_END): the frame's display lists
    // are the engine's there since v0.2.99 (lib/mario-party-engine's display_lists_grow, us.toml), and with the console's
    // 8 MB alone every picture drawn on past 4:3 here found its display list out of range and added nothing: Snowball
    // Summit's sea stopped at 4:3's edges, black beside it (#411).
    bool is_valid_rdram_ptr(gpr p) {
        uint32_t u = (uint32_t)p;
        return (u >= 0x80000000u) && (u < 0x81000000u) && ((u & 3u) == 0);
    }
}

extern "C" void mp_parasol_sky_start(uint8_t* rdram, gpr gfx, gpr sprite) {
    sky_active = false;
    dl_before_open = 0;
    dl_after_open = 0;
    saved_y_addr = 0;

    if ((int32_t)MEM_W(0, (gpr)(int32_t)0x800CE200) != 0x1C) {
        if (!last_sky_y.empty()) {
            last_sky_y.clear();
        }
        return;
    }

    if (!is_valid_rdram_ptr(sprite)) {
        return;
    }

    if (((uint32_t)MEM_W(0x24, sprite) & 0x40000000u) != 0) {
        return;
    }

    gpr data = (gpr)(int32_t)MEM_W(0x84, sprite);
    if (!is_valid_rdram_ptr(data)) {
        return;
    }

    gpr frame = (gpr)(int32_t)MEM_W(0x0, data) + MEM_H(0x90, sprite) * 12;
    if (!is_valid_rdram_ptr(frame) || MEM_HU(0x4, frame) < 300 || MEM_HU(0x6, frame) < 200) {
        return;
    }

    union { uint32_t u; float f; } y;
    y.u = (uint32_t)MEM_W(0x8, sprite);

    uint32_t key = (uint32_t)sprite & 0x00FFFFFCu;
    auto it = last_sky_y.find(key);
    bool wrapped = (it != last_sky_y.end()) && (std::fabs(y.f - it->second) > 100.0f);
    last_sky_y[key] = y.f;

    if (y.f <= -120.0f || y.f >= 360.0f || wrapped) {
        return;
    }

    int32_t dy_q = (int32_t)std::lround((120.0f - y.f) * 4.0f);
    saved_y_addr = sprite + 8;
    saved_y_word = y.u;

    union { uint32_t u; float f; } shifted;
    shifted.f = 120.0f;
    MEM_W(0, saved_y_addr) = (int32_t)shifted.u;

    dl_before_open = (gpr)(int32_t)MEM_W(0, gfx);
    GfxCmd cmds[3];
    gEXEnable(&cmds[0]);
    gEXSetRectAlign(&cmds[1], G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, -dy_q, 0, -dy_q);
    emit_cmds(rdram, gfx, cmds, 3);
    dl_after_open = (gpr)(int32_t)MEM_W(0, gfx);
    sky_active = true;
}

extern "C" void mp_parasol_sky_end(uint8_t* rdram, gpr gfx) {
    if (!sky_active) {
        return;
    }

    sky_active = false;
    gpr dl_now = (gpr)(int32_t)MEM_W(0, gfx);

    if (saved_y_addr != 0) {
        MEM_W(0, saved_y_addr) = (int32_t)saved_y_word;
        saved_y_addr = 0;
    }
    if (dl_now <= dl_after_open) {
        MEM_W(0, gfx) = (int32_t)dl_before_open;
        return;
    }
    GfxCmd cmds[3];
    gEXEnable(&cmds[0]);
    gEXSetRectAlign(&cmds[1], G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, 0, 0, 0);
    emit_cmds(rdram, gfx, cmds, 3);
}

// The engine's: how many times wider than 4:3 the picture is.
extern "C" float mp_picture_widening();

// A scene's own picture drawn on past 4:3 in a wide window: shared by the three below.
namespace {
    constexpr int32_t HALF = 160;
    constexpr int32_t SCREEN_W = 320;
    constexpr int32_t SCREEN_H = 240;
    // How far past 4:3 the scissor for them reaches on each side, in the screen's pixels.
    constexpr int32_t WIDE = SCREEN_W * 4;
    // A texture rectangle's step of one texel a pixel (s5.10), and a texel (s10.5).
    constexpr int32_t ONE_TO_ONE = 1 << 10;
    constexpr int32_t TEXEL = 32;
    // The most commands add_to_sides looks at.
    constexpr int32_t MOST_COMMANDS = 4096;

    // How far past 4:3 the window reaches on each side, in the screen's pixels: 0 in one no wider.
    float past_4x3() {
        float widening = mp_picture_widening();
        return (widening <= 1.01f) ? 0.0f : (SCREEN_W * widening - SCREEN_W) / 2.0f;
    }

    // A scissor from far left of 4:3 to far right of it, aligned to the screen's centre (as the engine's wipes draw
    // past 4:3: a scissor aligned to the window's left or right edge stops at the HUD's aspect), its top and bottom
    // the screen's, and the game's own given back.
    void open_sides(std::vector<GfxCmd>& out) {
        GfxCmd open[4]; // gEXSetScissor is two commands
        gEXEnable(&open[0]);
        gEXPushScissor(&open[1]);
        gEXSetScissor(&open[2], 0, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, -WIDE - HALF, 0, WIDE + HALF, SCREEN_H);
        out.insert(out.end(), open, open + 4);
    }

    void close_sides(std::vector<GfxCmd>& out) {
        out.emplace_back();
        gEXPopScissor(&out.back());
    }

    // A texture rectangle of the game's: its edges in quarter pixels, its tile, its first texel and its steps.
    struct Rect {
        int32_t ulx, uly, lrx, lry, tile, s, t, dsdx, dtdy;
    };

    // The commands from start to the display list's end (the pointer at gfx) with what copies(out, rect) adds after
    // each texture rectangle, while its texels are still loaded, under a scissor out to the window's sides (the game's
    // own scissors in them set under it, the last given back at the end). Nothing is
    // changed if it added none. own_size: a picture the engine stretches over the window (gEXSetRectAspect
    // G_EX_ASPECT_STRETCH, mp_hud_sprite_start's for one as wide as the screen) is drawn its own size in the 4:3 middle
    // instead (G_EX_ASPECT_ADJUST), its copies beside it.
    template <typename Copies>
    void add_to_sides(uint8_t* rdram, gpr gfx, gpr start, Copies copies, bool own_size = false) {
        gpr end = (gpr)(int32_t)MEM_W(0, gfx);
        if (!is_valid_rdram_ptr(start) || (end <= start) || ((end - start) / 8 > MOST_COMMANDS)) {
            return;
        }
        int count = (int)((end - start) / 8);
        std::vector<GfxCmd> in(count);
        for (int i = 0; i < count; i++) {
            in[i].words.w0 = (uint32_t)MEM_W(i * 8, start);
            in[i].words.w1 = (uint32_t)MEM_W(i * 8 + 4, start);
        }
        GfxCmd stretch, adjust;
        gEXSetRectAspect(&stretch, G_EX_ASPECT_STRETCH);
        gEXSetRectAspect(&adjust, G_EX_ASPECT_ADJUST);
        std::vector<GfxCmd> out;
        open_sides(out);
        size_t added = 0;
        for (int i = 0; i < count; i++) {
            bool stretches = (in[i].words.w0 == stretch.words.w0) && (in[i].words.w1 == stretch.words.w1);
            // A scissor of the game's (a sprite's own, which stops at 4:3's edges) is set under ours, which goes on
            // after it: otherwise it cut the copies off.
            if ((in[i].words.w0 >> 24) == 0xED) {
                close_sides(out);
                out.push_back(in[i]);
                open_sides(out);
                continue;
            }
            out.push_back((own_size && stretches) ? adjust : in[i]);
            bool is_rect = ((in[i].words.w0 >> 24) == 0xE4) && (i + 2 < count) &&
                           ((in[i + 1].words.w0 >> 24) == 0xE1) && ((in[i + 2].words.w0 >> 24) == 0xF1);
            if (!is_rect) {
                continue;
            }
            out.push_back(in[i + 1]);
            out.push_back(in[i + 2]);
            const GfxCmd* r = &in[i];
            i += 2;
            Rect rect;
            rect.lrx = (r[0].words.w0 >> 12) & 0xFFF;
            rect.lry = r[0].words.w0 & 0xFFF;
            rect.tile = (r[0].words.w1 >> 24) & 0x7;
            rect.ulx = (r[0].words.w1 >> 12) & 0xFFF;
            rect.uly = r[0].words.w1 & 0xFFF;
            rect.s = (int16_t)(r[1].words.w1 >> 16);
            rect.t = (int16_t)(r[1].words.w1 & 0xFFFF);
            rect.dsdx = (int16_t)(r[2].words.w1 >> 16);
            rect.dtdy = (int16_t)(r[2].words.w1 & 0xFFFF);
            size_t before = out.size();
            copies(out, rect);
            added += out.size() - before;
        }
        if (added == 0) {
            return;
        }
        close_sides(out);
        for (size_t i = 0; i < out.size(); i++) {
            MEM_W((int32_t)(i * 8), start) = (int32_t)out[i].words.w0;
            MEM_W((int32_t)(i * 8 + 4), start) = (int32_t)out[i].words.w1;
        }
        MEM_W(0, gfx) = (int32_t)(start + (gpr)(out.size() * 8));
    }

    // Columns from to from + width of a picture drawn at 1:1 from x 0 to 320, drawn on from one of its edges to the
    // window's side back and forth: the columns counted from that edge (the left's, or the right's back), each copy
    // the mirror of the one before it, so that every seam has the same column on both sides. rect is the piece of the
    // picture whose copies are added to out. With no origin, as the game's own rectangles are placed, so that the
    // first copy meets the game's on the same pixel.
    void add_back_and_forth(std::vector<GfxCmd>& out, const Rect& rect, bool right, int32_t width) {
        int32_t left_x = rect.ulx / 4, right_x = rect.lrx / 4;
        int32_t from = std::max(right ? SCREEN_W - right_x : left_x, 0);
        int32_t to = std::min(right ? SCREEN_W - left_x : right_x, width);
        if ((from >= to) || (rect.dsdx != ONE_TO_ONE)) {
            return;
        }
        int32_t copies = std::min((int32_t)std::ceil(past_4x3() / width), WIDE / width);
        for (int32_t k = 1; k <= copies; k++) {
            // How far out from the edge the copy's near and far columns are.
            bool mirrored = (k & 1) != 0;
            int32_t near_x = mirrored ? (k - 1) * width + from : k * width - to;
            int32_t far_x = near_x + (to - from);
            int32_t x0 = right ? SCREEN_W + near_x : -far_x;
            int32_t x1 = right ? SCREEN_W + far_x : -near_x;
            // The column of the picture at the copy's left edge: its last one where it is mirrored.
            int32_t first = right ? SCREEN_W - to : from;
            int32_t column = mirrored ? first + (to - from) - 1 : first;
            size_t n = out.size();
            out.resize(n + 3);
            gEXTextureRectangle(&out[n], G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, x0 * 4, rect.uly, x1 * 4, rect.lry,
                                rect.tile, rect.s + (column - left_x) * TEXEL, rect.t,
                                mirrored ? -rect.dsdx : rect.dsdx, rect.dtdy);
        }
    }
}

// Snowball Summit's sea past 4:3 (us.toml's hooks on func_801062E0_snowball_summit, the minigame's 2D sea and ice
// floes behind the mountain): mp_snowball_sea_start where the function starts, with the address of the display list's
// pointer, and mp_snowball_sea_end where it returns.
//
// The function draws two pictures 104 texels wide, one at x 0 to 104 and one at 216 to 320, both from y 66 to 176,
// in strips of 10 rows, each strip a texture rectangle at 1:1 (point sampled) after its rows are loaded; the
// mountain stands between them. Past 4:3 a wide window showed black beside them, over the mountain's skirt. Each
// strip is drawn on outwards from its picture's outer edge back and forth (add_back_and_forth): repeated as it is, the
// floes cut off at the screen's edge stood against the sea at the picture's other edge. Under the pictures the mountain
// covers 4:3 to its edges but not past them, so there the ice's lowest rows, with no floe in them, are drawn on down to
// the screen's bottom, back and forth as well.
namespace {
    gpr sea_gfx = 0;
    gpr sea_start = 0;
}

extern "C" void mp_snowball_sea_start(uint8_t* rdram, gpr gfx) {
    sea_gfx = gfx;
    sea_start = (gpr)(int32_t)MEM_W(0, gfx);
}

extern "C" void mp_snowball_sea_end(uint8_t* rdram) {
    gpr gfx = sea_gfx;
    gpr start = sea_start;
    sea_gfx = 0;
    sea_start = 0;
    if ((gfx == 0) || (past_4x3() <= 0.0f)) {
        return;
    }
    constexpr int32_t WIDTH = 104;
    // The picture's last row, and the first of its rows of ice with no floe in them.
    constexpr int32_t BOTTOM = 176;
    constexpr int32_t ICE_TOP = 136;
    add_to_sides(rdram, gfx, start, [](std::vector<GfxCmd>& out, const Rect& rect) {
        // Only the pictures' own strips, at either picture's place.
        if (rect.lrx - rect.ulx != WIDTH * 4) {
            return;
        }
        bool right = rect.lrx == SCREEN_W * 4;
        if ((rect.ulx != 0) && !right) {
            return;
        }
        add_back_and_forth(out, rect, right, WIDTH);
        if (rect.uly < ICE_TOP * 4) {
            return;
        }
        // The ice under the picture: its rows upside down, then as they are.
        Rect under = rect;
        under.uly = 2 * BOTTOM * 4 - rect.lry;
        under.lry = 2 * BOTTOM * 4 - rect.uly;
        under.t = rect.t + ((rect.lry - rect.uly) / 4 - 1) * TEXEL;
        under.dtdy = -rect.dtdy;
        add_back_and_forth(out, under, right, WIDTH);
        under = rect;
        under.uly += 2 * (BOTTOM - ICE_TOP) * 4;
        under.lry += 2 * (BOTTOM - ICE_TOP) * 4;
        add_back_and_forth(out, under, right, WIDTH);
    });
}

// Pump Pump Away's white flash past 4:3 (us.toml's hook on func_8010749C_pump_pump_away, which fades a white picture
// in over the screen and out again): the display list after its last rectangle, dl, the new end of it returned.
//
// The function draws one tile of 64 by 48 texels, plain white, 5 across and 5 down, under the fade's colour. Its tile
// and colour are still set where it ends, so the same rectangle is drawn on past each side in each row, as many as
// reach the window's side, under a scissor out that far. With no origin, as the game's own are placed, so that the
// first copy meets the game's on the same pixel.
extern "C" gpr mp_pump_flash_sides(uint8_t* rdram, gpr dl) {
    float side = past_4x3();
    if ((side <= 0.0f) || !is_valid_rdram_ptr(dl)) {
        return dl;
    }
    constexpr int32_t TILE_W = 64;
    constexpr int32_t TILE_H = 48;
    constexpr int32_t TILES = 5;
    int32_t copies = std::min((int32_t)std::ceil(side / TILE_W), 12);
    std::vector<GfxCmd> out;
    open_sides(out);
    for (int32_t column = -copies; column < TILES + copies; column++) {
        if ((column >= 0) && (column < TILES)) {
            continue;
        }
        int32_t ulx = column * TILE_W * 4;
        for (int32_t row = 0; row < TILES; row++) {
            int32_t uly = row * TILE_H * 4;
            size_t n = out.size();
            out.resize(n + 3);
            gEXTextureRectangle(&out[n], G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, ulx, uly, ulx + TILE_W * 4,
                                uly + TILE_H * 4, 0, 0, 0, ONE_TO_ONE, ONE_TO_ONE);
        }
    }
    close_sides(out);
    for (size_t i = 0; i < out.size(); i++) {
        MEM_W((int32_t)(i * 8), dl) = (int32_t)out[i].words.w0;
        MEM_W((int32_t)(i * 8 + 4), dl) = (int32_t)out[i].words.w1;
    }
    return dl + (gpr)(out.size() * 8);
}

// Popgun Pickoff's backdrop past 4:3 (us.toml's hooks on func_800579E4_main, around the engine's mp_hud_sprite_start
// and mp_hud_sprite_end): a sprite 320 by 270, hills, a fence and a garden, with the house's dark inside painted in its
// middle, where the 3D house stands over it. Stretched over a wide window, as a picture that wide is, the dark box
// came out wider than the house and showed on both sides of it. The picture is drawn its own size in the 4:3 middle
// (add_to_sides' own_size, in place of the engine's stretch: a sprite short of the screen's width is no picture to the
// engine, but RT64 stretches each of its rows all the same, as each covers the scissor's whole width), and the columns
// outside the box are drawn on from each edge to the window's side back and forth (add_back_and_forth): a whole
// mirrored picture would have the box in it again.
namespace {
    gpr house_start = 0;
}

extern "C" void mp_popgun_house_start(uint8_t* rdram, gpr gfx, gpr sprite) {
    house_start = 0;
    if (((int32_t)MEM_W(0, (gpr)(int32_t)0x800CE200) != 0x32) || (past_4x3() <= 0.0f)) {
        return;
    }
    gpr data = (gpr)(int32_t)MEM_W(0x84, sprite);
    if (!is_valid_rdram_ptr(data)) {
        return;
    }
    gpr frame = (gpr)(int32_t)MEM_W(0x0, data) + MEM_H(0x90, sprite) * 12;
    if (!is_valid_rdram_ptr(frame) || (MEM_HU(0x4, frame) != SCREEN_W) || (MEM_HU(0x6, frame) != 270)) {
        return;
    }
    house_start = (gpr)(int32_t)MEM_W(0, gfx);
}

extern "C" void mp_popgun_house_end(uint8_t* rdram, gpr gfx) {
    gpr start = house_start;
    house_start = 0;
    if (start == 0) {
        return;
    }
    // The columns left of the box (0 to 86) and right of it (232 to 319).
    constexpr int32_t LEFT = 87;
    constexpr int32_t RIGHT = 88;
    add_to_sides(rdram, gfx, start, [](std::vector<GfxCmd>& out, const Rect& rect) {
        // A strip of the picture's, as wide as the screen.
        if ((rect.ulx != 0) || (rect.lrx != SCREEN_W * 4)) {
            return;
        }
        add_back_and_forth(out, rect, false, LEFT);
        add_back_and_forth(out, rect, true, RIGHT);
    }, true);
}

// Fowl Play's sky past 4:3 (us.toml's hooks on func_800579E4_main, around the engine's mp_hud_sprite_start and
// mp_hud_sprite_end): each half's sky is a sprite of a picture 256 by 120 drawn twice as wide (512) through a matrix
// of its place (bit 30 of its word at 0x24 set), in strips of triangles, its left edge at x = yaw * 256 / 360 - 256
// (and 160 further right in the right half), so the sky turns with the camera, and comes round to where it started
// once a turn: the picture repeats itself every 128 texels. us.toml's hook at 0x80058714 keeps each half's strip
// reaching the window's side up to an aspect ratio of 2.13; wider than that the window showed black past it, in the
// sky's corners over the hills. The strips are drawn again beside themselves, 512 further out (and on as many times as
// reach the window's side), under the half's own scissor: each copy in a matrix group of its own (the sprite's id,
// told apart) with the sprite's matrix moved by 512 (a copy of it kept in the display list, branched over).
namespace {
    gpr fowl_sky_start = 0;
}

extern "C" void mp_fowl_sky_start(uint8_t* rdram, gpr gfx, gpr sprite) {
    fowl_sky_start = 0;
    if (((int32_t)MEM_W(0, (gpr)(int32_t)0x800CE200) != 0x3A) || (past_4x3() <= 0.0f)) {
        return;
    }
    if (!is_valid_rdram_ptr(sprite) || (((uint32_t)MEM_W(0x24, sprite) & 0x40000000u) == 0)) {
        return;
    }
    gpr data = (gpr)(int32_t)MEM_W(0x84, sprite);
    if (!is_valid_rdram_ptr(data)) {
        return;
    }
    gpr frame = (gpr)(int32_t)MEM_W(0x0, data) + MEM_H(0x90, sprite) * 12;
    if (!is_valid_rdram_ptr(frame) || (MEM_HU(0x4, frame) != 256) || (MEM_HU(0x6, frame) != 120)) {
        return;
    }
    fowl_sky_start = (gpr)(int32_t)MEM_W(0, gfx);
}

// A sprite drawn in strips of triangles through a matrix of its place, from start to the display list's end (at gfx),
// drawn again beside itself, width further out (and on as many times as reach the window's side): to the left for a
// way of -1, to the right for 1, both ways for 0, or, for WAY_FROM_SCISSOR, the way its scissor's half is.
namespace {
    constexpr int32_t WAY_FROM_SCISSOR = 2;
}

static void add_moved_copies(uint8_t* rdram, gpr gfx, gpr start, int32_t width, int32_t way) {
    gpr end = (gpr)(int32_t)MEM_W(0, gfx);
    if (!is_valid_rdram_ptr(start) || (end <= start) || ((end - start) / 8 > MOST_COMMANDS)) {
        return;
    }
    int count = (int)((end - start) / 8);
    std::vector<GfxCmd> in(count);
    for (int i = 0; i < count; i++) {
        in[i].words.w0 = (uint32_t)MEM_W(i * 8, start);
        in[i].words.w1 = (uint32_t)MEM_W(i * 8 + 4, start);
    }
    // The sprite's matrix group (two commands), its scissor, the matrix it loads (G_MTX, a modelview loaded) and the
    // group's pop: the strips are everything between.
    constexpr uint32_t GROUP = ((uint32_t)RT64_EXTENDED_OPCODE << 24) | G_EX_MATRIXGROUP_V1;
    constexpr uint32_t POP = ((uint32_t)RT64_EXTENDED_OPCODE << 24) | G_EX_POPMATRIXGROUP_V1;
    int group = -1, scissor = -1, matrix = -1, pop = -1;
    for (int i = 0; i < count; i++) {
        uint32_t w0 = in[i].words.w0;
        if ((group < 0) && (w0 == GROUP) && (i + 1 < count)) {
            group = i;
            i += 1;
        } else if ((group >= 0) && (scissor < 0) && ((w0 >> 24) == 0xEDu)) {
            scissor = i;
        } else if ((group >= 0) && (matrix < 0) && (w0 == 0xDA380003u)) {
            matrix = i;
        } else if ((matrix >= 0) && (w0 == POP)) {
            pop = i;
            break;
        }
    }
    // The matrix's address is a physical one (segment 0) in the game's display list.
    gpr mtx = (matrix >= 0) ? (gpr)(int32_t)(0x80000000u | (in[matrix].words.w1 & 0x00FFFFFFu)) : 0;
    if ((pop < 0) || (scissor < 0) || !is_valid_rdram_ptr(mtx)) {
        return;
    }
    // Which way the half is: its scissor ends at the middle (the left half) or starts at it (the right).
    if (way == WAY_FROM_SCISSOR) {
        int32_t ulx = (int32_t)((in[scissor].words.w0 >> 12) & 0xFFF);
        int32_t lrx = (int32_t)((in[scissor].words.w1 >> 12) & 0xFFF);
        way = (lrx <= HALF * 4) ? -1 : ((ulx >= HALF * 4) ? 1 : 0);
    }
    // The picture's width as drawn, and how many copies reach the window's side.
    const int32_t WIDTH = width;
    constexpr int32_t COPIES_MOST = 3;
    int32_t copies = std::min((int32_t)std::ceil(past_4x3() / WIDTH), COPIES_MOST);
    std::vector<int32_t> along;
    for (int32_t k = 1; k <= copies; k++) {
        if (way <= 0) {
            along.push_back(-k * WIDTH);
        }
        if (way >= 0) {
            along.push_back(k * WIDTH);
        }
    }
    if (along.empty()) {
        return;
    }

    std::vector<GfxCmd> out(in.begin(), in.begin() + pop + 1);
    // The moved matrices, 64 bytes (8 commands) each, branched over.
    constexpr int MTX_CMDS = 8;
    size_t branch = out.size();
    out.resize(branch + 1 + along.size() * MTX_CMDS);
    gpr matrices = start + (gpr)((branch + 1) * 8);
    out[branch].words.w0 = 0xDE010000u; // gSPBranchList
    out[branch].words.w1 = (uint32_t)(matrices + (gpr)(along.size() * MTX_CMDS * 8));
    for (size_t c = 0; c < along.size(); c++) {
        for (int w = 0; w < MTX_CMDS; w++) {
            out[branch + 1 + c * MTX_CMDS + w].words.w0 = (uint32_t)MEM_W(w * 8, mtx);
            out[branch + 1 + c * MTX_CMDS + w].words.w1 = (uint32_t)MEM_W(w * 8 + 4, mtx);
        }
    }
    uint32_t id = in[group].words.w1;
    for (size_t c = 0; c < along.size(); c++) {
        GfxCmd copy_group[2] = { in[group], in[group + 1] };
        if ((id != G_EX_ID_IGNORE) && (id != G_EX_ID_AUTO)) {
            copy_group[0].words.w1 = id ^ (0x5A000000u + (uint32_t)(along[c] / WIDTH + 8) * 0x10000u);
        }
        out.push_back(copy_group[0]);
        out.push_back(copy_group[1]);
        for (int i = group + 2; i < pop; i++) {
            GfxCmd cmd = in[i];
            if (i == matrix) {
                cmd.words.w1 = (uint32_t)(matrices + (gpr)(c * MTX_CMDS * 8));
            }
            out.push_back(cmd);
        }
        out.push_back(in[pop]);
    }
    out.insert(out.end(), in.begin() + pop + 1, in.end());

    // Wrote the moved matrices: x's translation (m[3][0], its whole part a s16 at byte 24) by the copy's offset.
    for (size_t i = 0; i < out.size(); i++) {
        MEM_W((int32_t)(i * 8), start) = (int32_t)out[i].words.w0;
        MEM_W((int32_t)(i * 8 + 4), start) = (int32_t)out[i].words.w1;
    }
    for (size_t c = 0; c < along.size(); c++) {
        gpr m = matrices + (gpr)(c * MTX_CMDS * 8);
        MEM_H(24, m) = (int16_t)(MEM_H(24, m) + along[c]);
    }
    MEM_W(0, gfx) = (int32_t)(start + (gpr)(out.size() * 8));
}

extern "C" void mp_fowl_sky_end(uint8_t* rdram, gpr gfx) {
    gpr start = fowl_sky_start;
    fowl_sky_start = 0;
    if (start == 0) {
        return;
    }
    add_moved_copies(rdram, gfx, start, 512, WAY_FROM_SCISSOR);
}

// Bowser Toss's sky past 4:3 (us.toml's hooks on func_800579E4_main, around the engine's mp_hud_sprite_start and
// mp_hud_sprite_end): each half's sky and clouds are layers of two sprites side by side, each the screen's width
// (320) drawn in strips of triangles through a matrix of its place (bit 30 of its word at 0x24 set), that the game
// moves together as the camera flies and puts back one width over as they pass the screen's edge: the two always
// cover 4:3, and a wide window showed black past them on one side or the other, up to a whole side at 16:9 (#474).
// Each is drawn again beside itself on its own side, 320 further out (add_moved_copies): the one whose middle is left
// of the screen's (its corners, which func_80057400 puts at 0x800BD810 for the game's own drop of a sprite off the
// screen, us.toml's hook at 0x80057AA8) to the left, the other to the right, so a layer's copies never draw over
// each other where their clouds would show twice as thick. One whose middle is the screen's is drawn on both ways:
// before the throw the castle's sky is one sprite at 0 to 320 exactly, and only a sliver of it showed left of the
// gate's tower, with black past it, and black right of the tower at the far end.
namespace {
    gpr bowser_sky_start = 0;
}

extern "C" void mp_bowser_toss_sky_start(uint8_t* rdram, gpr gfx, gpr sprite) {
    bowser_sky_start = 0;
    if (((int32_t)MEM_W(0, (gpr)(int32_t)0x800CE200) != 0x34) || (past_4x3() <= 0.0f)) {
        return;
    }
    if (!is_valid_rdram_ptr(sprite) || (((uint32_t)MEM_W(0x24, sprite) & 0x40000000u) == 0)) {
        return;
    }
    gpr data = (gpr)(int32_t)MEM_W(0x84, sprite);
    if (!is_valid_rdram_ptr(data)) {
        return;
    }
    gpr frame = (gpr)(int32_t)MEM_W(0x0, data) + MEM_H(0x90, sprite) * 12;
    if (!is_valid_rdram_ptr(frame)) {
        return;
    }
    union { uint32_t u; float f; } scale;
    scale.u = (uint32_t)MEM_W(0x18, sprite);
    if (std::fabs(MEM_HU(0x4, frame) * scale.f - (float)SCREEN_W) > 1.0f) {
        return;
    }
    bowser_sky_start = (gpr)(int32_t)MEM_W(0, gfx);
}

extern "C" void mp_bowser_toss_sky_end(uint8_t* rdram, gpr gfx) {
    gpr start = bowser_sky_start;
    bowser_sky_start = 0;
    if (start == 0) {
        return;
    }
    float lo_x = 1e9f, hi_x = -1e9f;
    for (int i = 0; i < 4; i++) {
        union { uint32_t u; float f; } x;
        x.u = (uint32_t)MEM_W(i * 8, (gpr)(int32_t)0x800BD810);
        lo_x = std::min(lo_x, x.f);
        hi_x = std::max(hi_x, x.f);
    }
    float middle = (lo_x + hi_x) / 2.0f;
    int32_t way = (std::fabs(middle - (float)HALF) < 0.01f) ? 0 : ((middle < (float)HALF) ? -1 : 1);
    add_moved_copies(rdram, gfx, start, SCREEN_W, way);
}

// Thwomp Pull (omovl 0x08), a scene zoomed whole in a wide window about the screen's middle, up to 1.78
// (patches/widescreen.c's zoomed_scenes): func_801089B4_thwomp_pull draws the pole between the halves and each
// player's head on it, zoomed with the scene (us.toml's hooks on it), the head's top at line 35 plus 165 times how
// far its team still has to pull, 1 at the start and 0 at the finish flag, two of the heads 6 lines lower and one 3
// higher, each 18 lines tall. At the start the lowest reach line 224, and at 16:9 the window shows lines 30 to 210:
// the heads stood half under its bottom until the teams pulled them up (#476). us.toml's hook at 0x801093B8 takes the
// 165 from here: as much as keeps the lowest head a line inside the lines the window shows, so the heads start in view
// and still meet the flag at the finish. At 4:3, or with 2D Backgrounds at 4:3, it stays 165.
extern "C" float mp_thwomp_pull_head_climb(float climb) {
    constexpr float WIDEST = 1.78f;         // zoomed_scenes' for 0x08
    constexpr float FINISH = 35.0f;         // the heads' top at the flag
    constexpr float BELOW = 6.0f + 18.0f;   // the lowest head's bottom under its top line
    if (!marioparty::bg_zoom_2d()) {
        return climb;
    }
    float zoom = std::min(mp_picture_widening(), WIDEST / (4.0f / 3.0f));
    if (zoom <= 1.0f) {
        return climb;
    }
    float shown = SCREEN_H / 2.0f + (SCREEN_H / 2.0f) / zoom;
    return std::min(climb, shown - 1.0f - BELOW - FINISH);
}

// Etch 'n' Catch (omovl 0x12), a scene zoomed whole in a wide window (patches/widescreen.c's zoomed_scenes): each page's
// Toad outline, the only picture 64 by 64 the scene draws (at half its size), marks where the stamp falls and where a
// loop drawn round it catches Toad, both of them the zoomed 3D's. As a sprite drawn over the 3D it stood at 4:3's place,
// smaller and nearer the screen's middle than the stamp (at 16:9, 58 of the screen's 320 pixels from it, not 77), so
// a loop drawn round it caught nothing and one beside it caught Toad (#461). It goes to mp_hud_sprite_behind, a piece
// of the scene's picture the engine zooms with the scene (at 4:3 it stays where it was); the HUD's sprites (the Toads
// caught, the timer) stay at 4:3's places.
extern "C" void mp_hud_sprite_behind(uint8_t* rdram, int32_t behind);
extern "C" void mp_etch_outline(uint8_t* rdram, gpr sprite) {
    gpr data = (gpr)(int32_t)MEM_W(0x84, sprite);
    if (!is_valid_rdram_ptr(data)) {
        return;
    }
    gpr frame = (gpr)(int32_t)MEM_W(0x0, data) + MEM_H(0x90, sprite) * 12;
    if (is_valid_rdram_ptr(frame) && (MEM_HU(0x4, frame) == 64) && (MEM_HU(0x6, frame) == 64)) {
        mp_hud_sprite_behind(rdram, 1);
    }
}

// Messy Memory (omovl 0x1D), a scene zoomed whole in a wide window (patches/widescreen.c's zoomed_scenes): its items
// (pictures 24 by 20) stand on the 3D room's shelves and floor, each over its shadow (40 by 40, drawn at half its size;
// the intro draws its items in that size too, at their whole size). As sprites drawn over the 3D they stood at 4:3's
// places while the room was zoomed, nearer each quarter's middle and lower than the shelves they stand on, as did the
// gloves that grab them (func_80106800_messy_memory's, zoomed with the scene in us.toml): hand and items floated off
// the room, and a grab felt off (#479). They go to mp_hud_sprite_behind, pieces of the scene's picture the engine
// zooms with it (at 4:3 they stay where they were); the HUD's sprites (the timer's digits, 16 by 16, and START's
// letters, 24 by 24) stay at 4:3's places.
extern "C" void mp_messy_item(uint8_t* rdram, gpr sprite) {
    gpr data = (gpr)(int32_t)MEM_W(0x84, sprite);
    if (!is_valid_rdram_ptr(data)) {
        return;
    }
    gpr frame = (gpr)(int32_t)MEM_W(0x0, data) + MEM_H(0x90, sprite) * 12;
    if (!is_valid_rdram_ptr(frame)) {
        return;
    }
    uint32_t w = MEM_HU(0x4, frame), h = MEM_HU(0x6, frame);
    if (((w == 24) && (h == 20)) || ((w == 40) && (h == 40))) {
        mp_hud_sprite_behind(rdram, 1);
    }
}
