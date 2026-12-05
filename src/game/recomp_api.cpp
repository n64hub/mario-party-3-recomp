// The natives the patches call (patches/syms.ld gives each a dummy address that N64Recomp turns into a call by name).
// The process scheduler's are lib/mario-party-engine's src/process_threads.cpp.
// Also provides Parasol Plummet sky alignment natives (mp_parasol_sky_start, mp_parasol_sky_end) using gEXSetRectAlign.

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <unordered_map>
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
