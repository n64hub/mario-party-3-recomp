// The natives the patches call (patches/syms.ld gives each a dummy address that N64Recomp turns into a call by name).
// The process scheduler's are lib/mario-party-engine's src/process_threads.cpp.
// Also provides Parasol Plummet sky alignment natives (mp_parasol_sky_start, mp_parasol_sky_end) using gEXSetRectAlign,
// and Snowball Summit's sea past 4:3 (mp_snowball_sea_start, mp_snowball_sea_end) using gEXTextureRectangle.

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

    bool is_valid_rdram_ptr(gpr p) {
        uint32_t u = (uint32_t)p;
        return (u >= 0x80000000u) && (u < 0x80800000u) && ((u & 3u) == 0);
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

// Snowball Summit's sea past 4:3 (us.toml's hooks on func_801062E0_snowball_summit, the minigame's 2D sea and ice
// floes behind the mountain): mp_snowball_sea_start where the function starts, with the address of the display list's
// pointer, and mp_snowball_sea_end where it returns.
//
// The function draws two pictures 104 texels wide, one at x 0 to 104 and one at 216 to 320, both from y 66 to 176,
// in strips of 10 rows, each strip a texture rectangle at 1:1 (point sampled) after its rows are loaded; the
// mountain stands between them. Past 4:3 a wide window showed black beside them, over the mountain's skirt. Each
// strip is drawn again outwards from its picture's outer edge, the left picture's to the left and the right's to the
// right, as RT64's extended rectangles (gEXTextureRectangle), as many as reach the window's side, every other one
// mirrored (its s running back from the strip's end) so that each copy meets the one beside it at the same column of
// texels: repeated, the floes cut off at the screen's edge stood against the sea at the picture's other edge. All of
// them under a scissor out to the window's sides, its top and bottom the screen's.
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
    if (gfx == 0) {
        return;
    }
    float mp_picture_widening();
    float widening = mp_picture_widening();
    if (widening <= 1.01f) {
        return;
    }
    gpr end = (gpr)(int32_t)MEM_W(0, gfx);
    if (!is_valid_rdram_ptr(start) || (end <= start) || ((end - start) / 8 > 4096)) {
        return;
    }
    // The copies on each side: as far past 4:3 as the window reaches, 104 pixels each, at most 8.
    constexpr int32_t WIDTH = 104;
    float side = (240.0f * (4.0f / 3.0f) * widening - 320.0f) / 2.0f;
    int32_t copies = std::min((int32_t)std::ceil(side / WIDTH), 8);
    if (copies <= 0) {
        return;
    }
    int count = (int)((end - start) / 8);
    std::vector<GfxCmd> in(count);
    for (int i = 0; i < count; i++) {
        in[i].words.w0 = (uint32_t)MEM_W(i * 8, start);
        in[i].words.w1 = (uint32_t)MEM_W(i * 8 + 4, start);
    }
    std::vector<GfxCmd> out;
    out.reserve(count + 8 + count * copies * 2);
    // A scissor from far left of 4:3 to far right of it, aligned to the screen's centre (as the engine's wipes draw
    // past 4:3: a scissor aligned to the window's left or right edge stops at the HUD's aspect).
    constexpr int32_t HALF = 160;
    constexpr int32_t WIDE = 320 * 4;
    GfxCmd open[3];
    gEXEnable(&open[0]);
    gEXPushScissor(&open[1]);
    gEXSetScissor(&open[2], 0, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, -WIDE - HALF, 0, WIDE + HALF, 240);
    out.insert(out.end(), open, open + 3);
    bool drawn = false;
    int rects = 0;
    int matched = 0;
    for (int i = 0; i < count; i++) {
        out.push_back(in[i]);
        bool rect = ((in[i].words.w0 >> 24) == 0xE4) && (i + 2 < count) &&
                    ((in[i + 1].words.w0 >> 24) == 0xE1) && ((in[i + 2].words.w0 >> 24) == 0xF1);
        if (!rect) {
            continue;
        }
        out.push_back(in[i + 1]);
        out.push_back(in[i + 2]);
        const GfxCmd* r = &in[i];
        i += 2;
        int32_t lrx = (r[0].words.w0 >> 12) & 0xFFF;
        int32_t lry = r[0].words.w0 & 0xFFF;
        int32_t tile = (r[0].words.w1 >> 24) & 0x7;
        int32_t ulx = (r[0].words.w1 >> 12) & 0xFFF;
        int32_t uly = r[0].words.w1 & 0xFFF;
        int32_t s = (int16_t)(r[1].words.w1 >> 16);
        int32_t t = (int16_t)(r[1].words.w1 & 0xFFFF);
        int32_t dsdx = (int16_t)(r[2].words.w1 >> 16);
        int32_t dtdy = (int16_t)(r[2].words.w1 & 0xFFFF);
        // Only the pictures' own strips: 104 pixels at 1:1, at either picture's place.
        int32_t dir = (ulx == 0) ? -1 : ((lrx == 320 * 4) ? 1 : 0);
        rects++;
        if ((dir == 0) || (lrx - ulx != WIDTH * 4) || (dsdx != (1 << 10))) {
            continue;
        }
        matched++;
        // Each copy aligned to the screen's centre, where RT64 keeps the game's own rectangles (inside 4:3, centred)
        // when the frame's 3D reaches past 4:3; x from the centre in quarter pixels.
        for (int32_t k = 1; k <= copies; k++) {
            int32_t along = dir * k * WIDTH * 4 - HALF * 4;
            bool mirrored = (k & 1) != 0;
            GfxCmd copy[3];
            gEXTextureRectangle(copy, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, ulx + along, uly, lrx + along, lry, tile,
                                mirrored ? s + (WIDTH - 1) * 32 : s, t, mirrored ? -dsdx : dsdx, dtdy);
            out.insert(out.end(), copy, copy + 3);
        }
        drawn = true;
    }
    static int calls = 0;
    if ((calls++ % 300) == 0) {
        printf("snowball sea: %d commands, %d rects, %d strips, %d copies each, first %08X %08X\n", count, rects,
               matched, copies, count > 0 ? in[0].words.w0 : 0, count > 0 ? in[0].words.w1 : 0);
        fflush(stdout);
    }
    if (!drawn) {
        return;
    }
    GfxCmd close[1];
    gEXPopScissor(&close[0]);
    out.insert(out.end(), close, close + 1);
    for (size_t i = 0; i < out.size(); i++) {
        MEM_W((int32_t)(i * 8), start) = (int32_t)out[i].words.w0;
        MEM_W((int32_t)(i * 8 + 4), start) = (int32_t)out[i].words.w1;
    }
    MEM_W(0, gfx) = (int32_t)(start + (gpr)(out.size() * 8));
}
