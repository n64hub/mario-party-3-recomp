#ifndef gEXMatrixGroupDecomposedNormal
#define gEXMatrixGroupDecomposedNormal(pkt, id, push, type, edit) ((void)0)
#endif

#ifndef G_MTX_MODELVIEW
#define G_MTX_MODELVIEW 0x00
#endif

// The natives the patches call (patches/syms.ld gives each a dummy address that N64Recomp turns into a call by name).
// The process scheduler's are lib/mario-party-engine's src/process_threads.cpp.

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <unordered_map>
#define F3DEX_GBI_2
#include "rt64_extended_gbi.h"

#include "recomp.h"
#include "librecomp/overlays.hpp"
#include "librecomp/helpers.hpp"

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

    struct SpriteTrackState {
        float last_x = 0.0f;
        float last_y = 0.0f;
        uint32_t gen = 1;
        bool has_prev = false;
    };

    struct CloudSlotState {
        uint32_t x_bits = 0;
        uint32_t y_bits = 0;
        float last_draw_y = 0.0f;
        uint32_t gen = 1;
        bool has_pos = false;
        bool has_draw = false;
    };

    std::unordered_map<uint32_t, float> last_sky_y;
    std::unordered_map<uint32_t, SpriteTrackState> entity_spr_state;
    CloudSlotState cloud_slots[5];

    enum class ActiveKind {
        None,
        Sky,
        Group3D
    };

    ActiveKind active_kind = ActiveKind::None;
    gpr dl_before_open = 0;
    gpr dl_after_open = 0;
    gpr saved_y_addr = 0;
    uint32_t saved_y_word = 0;
    gpr saved_scale_addr = 0;
    uint32_t saved_scale_x = 0;
    uint32_t saved_scale_y = 0;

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

    int lookup_parasol_cloud_slot(uint8_t* rdram, gpr sprite) {
        gpr esprite_base = (gpr)(int32_t)MEM_W(0, (gpr)(int32_t)0x800CD1DC);
        if (!is_valid_rdram_ptr(esprite_base)) {
            return -1;
        }
        gpr slot_table = (gpr)(int32_t)0x8010ACF0;
        gpr group_table = (gpr)(int32_t)0x800CDD70;

        for (int i = 0; i < 5; i++) {
            uint16_t eslot = MEM_HU(i * 2, slot_table);
            if (eslot >= 512) {
                continue;
            }
            gpr entry = esprite_base + (int32_t)(eslot * 36);
            if (!is_valid_rdram_ptr(entry)) {
                continue;
            }
            int16_t group_id = (int16_t)MEM_H(4, entry);
            if (group_id < 0 || group_id >= 512) {
                continue;
            }
            gpr group_ptr = (gpr)(int32_t)MEM_W(group_id * 4, group_table);
            if (!is_valid_rdram_ptr(group_ptr)) {
                continue;
            }
            gpr member0 = (gpr)(int32_t)MEM_W(0x10, group_ptr);
            if (member0 == sprite) {
                return i;
            }
        }
        return -1;
    }

    uint32_t next_entity_mtx_id(gpr sprite, float x, float y) {
        uint32_t key = (uint32_t)sprite & 0x00FFFFFCu;
        auto& st = entity_spr_state[key];
        if (!st.has_prev) {
            st.last_x = x;
            st.last_y = y;
            st.has_prev = true;
        } else {
            // Bump generation when entity wraps or teleports across screen bounds
            if (std::fabs(x - st.last_x) > 48.0f || std::fabs(y - st.last_y) > 48.0f) {
                st.gen = (st.gen + 1u) & 0xFFFFu;
                if (st.gen == 0) {
                    st.gen = 1u;
                }
            }
            st.last_x = x;
            st.last_y = y;
        }
        return 0x50450000u | ((key >> 2) & 0x0000FF00u) | (st.gen & 0x00FFu);
    }
}

extern "C" void mp_parasol_cloud_spawn(uint8_t* rdram, gpr cloud_struct) {
    if (!is_valid_rdram_ptr(cloud_struct)) {
        return;
    }
    int32_t slot = (int32_t)MEM_W(0x18, cloud_struct);
    if (slot < 0 || slot >= 5) {
        return;
    }
    CloudSlotState& cs = cloud_slots[slot];
    cs.x_bits = (uint32_t)MEM_W(0x0, cloud_struct);
    cs.y_bits = (uint32_t)MEM_W(0x4, cloud_struct);
    cs.gen = (cs.gen + 1u) & 0xFFFFu;
    if (cs.gen == 0) {
        cs.gen = 1u;
    }
    cs.has_pos = true;
    cs.has_draw = false;
}

extern "C" void mp_parasol_cloud_pos(uint8_t* rdram, gpr cloud_struct) {
    if (!is_valid_rdram_ptr(cloud_struct)) {
        return;
    }
    int32_t slot = (int32_t)MEM_W(0x18, cloud_struct);
    if (slot < 0 || slot >= 5) {
        return;
    }
    CloudSlotState& cs = cloud_slots[slot];
    cs.x_bits = (uint32_t)MEM_W(0x0, cloud_struct);
    cs.y_bits = (uint32_t)MEM_W(0x4, cloud_struct);
    cs.has_pos = true;
}

extern "C" void mp_parasol_cloud_apply_pos(uint8_t* rdram, int32_t eslot, int32_t group_id) {
    if ((int32_t)MEM_W(0, (gpr)(int32_t)0x800CE200) != 0x1C) {
        return;
    }
    if (eslot < 0 || eslot >= 512 || group_id < 0 || group_id >= 512) {
        return;
    }
    gpr slot_table = (gpr)(int32_t)0x8010ACF0;
    int matched = -1;
    for (int i = 0; i < 5; i++) {
        if ((int32_t)MEM_HU(i * 2, slot_table) == eslot) {
            matched = i;
            break;
        }
    }
    if (matched < 0 || !cloud_slots[matched].has_pos) {
        return;
    }
    gpr group_ptr = (gpr)(int32_t)MEM_W(group_id * 4, (gpr)(int32_t)0x800CDD70);
    if (!is_valid_rdram_ptr(group_ptr)) {
        return;
    }
    gpr sprite = (gpr)(int32_t)MEM_W(0x10, group_ptr);
    if (!is_valid_rdram_ptr(sprite)) {
        return;
    }
    MEM_W(0x48, sprite) = (int32_t)cloud_slots[matched].x_bits;
    MEM_W(0x4C, sprite) = (int32_t)cloud_slots[matched].y_bits;
    MEM_W(0xC, group_ptr) = 1;
}

extern "C" void mp_parasol_sky_start(uint8_t* rdram, gpr gfx, gpr sprite) {
    active_kind = ActiveKind::None;
    dl_before_open = 0;
    dl_after_open = 0;
    saved_y_addr = 0;
    saved_scale_addr = 0;

    if ((int32_t)MEM_W(0, (gpr)(int32_t)0x800CE200) != 0x1C) {
        if (!last_sky_y.empty() || !entity_spr_state.empty()) {
            last_sky_y.clear();
            entity_spr_state.clear();
            for (auto& cs : cloud_slots) {
                cs = {};
            }
        }
        return;
    }

    if (!is_valid_rdram_ptr(sprite)) {
        return;
    }

    gpr data = (gpr)(int32_t)MEM_W(0x84, sprite);
    if (!is_valid_rdram_ptr(data)) {
        return;
    }

    union { uint32_t u; float f; } x, y;
    x.u = (uint32_t)MEM_W(0x4, sprite);
    y.u = (uint32_t)MEM_W(0x8, sprite);

    if (((uint32_t)MEM_W(0x24, sprite) & 0x40000000u) != 0) {
        int cslot = lookup_parasol_cloud_slot(rdram, sprite);
        uint32_t mtx_id = 0;

        if (cslot >= 0) {
            CloudSlotState& cs = cloud_slots[cslot];
            if (!cs.has_draw || std::fabs(y.f - cs.last_draw_y) > 60.0f) {
                cs.gen = (cs.gen + 1u) & 0xFFFFu;
                if (cs.gen == 0) {
                    cs.gen = 1u;
                }
            }
            cs.last_draw_y = y.f;
            cs.has_draw = true;
            mtx_id = 0x50430000u | ((uint32_t)cslot << 16) | (cs.gen & 0xFFFFu);
            saved_scale_addr = sprite + 0x10;
            saved_scale_x = (uint32_t)MEM_W(0, saved_scale_addr);
            saved_scale_y = (uint32_t)MEM_W(4, saved_scale_addr);
            MEM_W(0, saved_scale_addr) = 0x3F800000;
            MEM_W(4, saved_scale_addr) = 0x3F800000;
        } else {
            // Characters, parasols, and Koopas hit this branch instead of cloud_slots[0..4]
            mtx_id = next_entity_mtx_id(sprite, x.f, y.f);
        }

        dl_before_open = (gpr)(int32_t)MEM_W(0, gfx);
        GfxCmd cmds[2];
        gEXEnable(&cmds[0]);
        gEXMatrixGroupDecomposedNormal(&cmds[1], mtx_id, G_EX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE);
        emit_cmds(rdram, gfx, cmds, 2);
        dl_after_open = (gpr)(int32_t)MEM_W(0, gfx);
        active_kind = ActiveKind::Group3D;
        return;
    }

    gpr frame = (gpr)(int32_t)MEM_W(0x0, data) + MEM_H(0x90, sprite) * 12;
    if (!is_valid_rdram_ptr(frame) || MEM_HU(0x4, frame) < 300 || MEM_HU(0x6, frame) < 200) {
        return;
    }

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
    GfxCmd cmds[2];
    gEXEnable(&cmds[0]);
    gEXSetRectAlign(&cmds[1], G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, -dy_q, 0, -dy_q);
    emit_cmds(rdram, gfx, cmds, 2);
    dl_after_open = (gpr)(int32_t)MEM_W(0, gfx);
    active_kind = ActiveKind::Sky;
}

extern "C" void mp_parasol_sky_end(uint8_t* rdram, gpr gfx) {
    if (active_kind == ActiveKind::None) {
        return;
    }

    ActiveKind kind = active_kind;
    active_kind = ActiveKind::None;
    gpr dl_now = (gpr)(int32_t)MEM_W(0, gfx);

    if (kind == ActiveKind::Group3D) {
        if (saved_scale_addr != 0) {
            MEM_W(0, saved_scale_addr) = (int32_t)saved_scale_x;
            MEM_W(4, saved_scale_addr) = (int32_t)saved_scale_y;
            saved_scale_addr = 0;
        }
        if (dl_now <= dl_after_open) {
            MEM_W(0, gfx) = (int32_t)dl_before_open;
            return;
        }
        GfxCmd cmds[1];
        gEXPopMatrixGroup(&cmds[0], G_MTX_MODELVIEW);
        emit_cmds(rdram, gfx, cmds, 1);
        return;
    }

    if (kind == ActiveKind::Sky) {
        if (saved_y_addr != 0) {
            MEM_W(0, saved_y_addr) = (int32_t)saved_y_word;
            saved_y_addr = 0;
        }
        if (dl_now <= dl_after_open) {
            MEM_W(0, gfx) = (int32_t)dl_before_open;
            return;
        }
        GfxCmd cmds[2];
        gEXEnable(&cmds[0]);
        gEXSetRectAlign(&cmds[1], G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, 0, 0, 0);
        emit_cmds(rdram, gfx, cmds, 2);
    }
}