// Game Guy's Magic Boxes (ovl_44_game_guys_magic_boxes) punches circular spotlight holes into a 320x240 CI4
// mask buffer (0x8010C9F4[0x8010CA00]) via func_8010A1B0_game_guys_magic_boxes (0x8010A1B0) and clears previous
// holes via func_8010A388_game_guys_magic_boxes (0x8010A388). Because the sprite is 320x240, mp_hud_sprite_start
// stretches it across the full 16:9 screen (extending the surrounding dimming to the 16:9 edges).
// In widescreen (widening = mp_aspect_ratio() / (4.0f / 3.0f)):
// 1. Mapping cx -> 160 + (cx - 160) / widening aligns the stretched 320-wide buffer with the 3D boxes' on-screen
//    positions so Toad and Baby Bowser sit dead-center inside their spotlights.
// 2. Scaling horizontal distance (x - scaled_cx) by widening pre-compensates for the horizontal stretch so each
//    spotlight renders as a true 1:1 circle.

#include "patches.h"

#define SPOTLIGHT_BUFS    ((u8**)0x8010C9F4)
#define SPOTLIGHT_BUF_IDX (*(u8*)0x8010CA00)

f32 mp_aspect_ratio(void);

static s16 widescreen_spotlight_cx(s16 cx, f32 widening) {
    if (widening <= 1.0f) {
        return cx;
    }
    return (s16)(160.0f + ((f32)cx - 160.0f) / widening + 0.5f);
}

RECOMP_PATCH void func_8010A1B0_game_guys_magic_boxes(s16 cx, s16 cy, s16 radius) {
    u8* buf = SPOTLIGHT_BUFS[SPOTLIGHT_BUF_IDX];
    f32 widening = mp_aspect_ratio() / (4.0f / 3.0f);
    s16 scx;
    f32 r2 = (f32)radius * (f32)radius;
    s32 y0 = cy - radius;
    s32 y1 = cy + radius;
    s32 x0, x1;
    s32 y;

    if (widening < 1.0f) {
        widening = 1.0f;
    }

    scx = widescreen_spotlight_cx(cx, widening);
    x0 = scx - radius;
    x1 = scx + radius;

    if (y0 >= y1 || x0 >= x1) {
        return;
    }

    for (y = y0; y < y1; y++) {
        if ((u32)y < 240u) {
            f32 dy = (f32)(y - cy);
            f32 dy2 = dy * dy;
            u8* row = buf + (y * 160);
            s32 x;
            for (x = x0; x < x1; x++) {
                if ((u32)x < 320u) {
                    f32 dx = (f32)(x - scx) * widening;
                    if ((dx * dx + dy2) < r2) {
                        u8* p = row + (x >> 1);
                        if (x & 1) {
                            *p |= 0x07;
                        } else {
                            *p |= 0x70;
                        }
                    }
                }
            }
        }
    }
}

RECOMP_PATCH void func_8010A388_game_guys_magic_boxes(s16 cx, s16 cy, s16 radius) {
    u8* buf = SPOTLIGHT_BUFS[SPOTLIGHT_BUF_IDX];
    f32 widening = mp_aspect_ratio() / (4.0f / 3.0f);
    s16 scx;
    s32 y0 = cy - radius;
    s32 y1 = cy + radius;
    s32 x0, x1;
    s32 y;

    if (widening < 1.0f) {
        widening = 1.0f;
    }

    scx = widescreen_spotlight_cx(cx, widening);
    x0 = scx - radius;
    x1 = scx + radius;

    if (y0 >= y1 || x0 >= x1) {
        return;
    }

    for (y = y0; y < y1; y++) {
        if ((u32)y < 240u) {
            u8* row = buf + (y * 160);
            s32 x;
            for (x = x0; x < x1; x++) {
                if ((u32)x < 320u) {
                    row[x >> 1] = 0;
                }
            }
        }
    }
}
