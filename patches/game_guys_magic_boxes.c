// Game Guy's Magic Boxes (ovl_44_game_guys_magic_boxes) draws its spotlights by punching circular holes into a 320x240
// CI4 darkness overlay texture (func_8010BD9C_game_guys_magic_boxes) and erasing the previous frame's holes back to
// zero (func_8010BC00_game_guys_magic_boxes). Because hud.cpp stretches that 320x240 texture across the window in
// widescreen, 1:1 texel circles stretched horizontally into wide ovals, and the 4:3 spotlight X coordinates sat inward
// of Toad's and Baby Bowser's boxes and overlapped in the middle.
//
// Here both functions scale horizontal offsets from the screen's center (160) so each spotlight centers over its box in
// widescreen and adjust horizontal radius by the aspect/overscan ratio so every spotlight renders as a 1:1 circle.

#include "patches.h"

#define SPOTLIGHT_BUF_IDX (*(s16*)0x8010CB0C)
#define SPOTLIGHT_BUF0    ((u8**)0x8010CAFC)
#define SPOTLIGHT_BUF1    ((u8**)0x8010CAE4)

f32 mp_aspect_ratio(void);

static f32 spotlight_widening(void) {
    f32 widening = mp_aspect_ratio() / (4.0f / 3.0f);
    return (widening > 1.0f) ? widening : 1.0f;
}

static s32 spotlight_center_x(s16 cx, f32 widening) {
    if (widening <= 1.0f) {
        return cx;
    }
    f32 scale = 1.0f + 0.45f * (widening - 1.0f);
    f32 mapped = 160.0f + ((f32)cx - 160.0f) * scale;
    return (s32)(mapped + ((mapped >= 0.0f) ? 0.5f : -0.5f));
}

static f32 spotlight_horiz_scale(f32 widening) {
    if (widening <= 1.0f) {
        return 1.0f;
    }
    return widening / 1.16f;
}

static s32 spotlight_radius_x(s16 radius, f32 widening) {
    if (widening <= 1.0f) {
        return radius;
    }
    return (s32)((f32)radius / spotlight_horiz_scale(widening) + 0.999f);
}

RECOMP_PATCH void func_8010BC00_game_guys_magic_boxes(s16 enable, s16 cx, s16 cy, s16 radius) {
    f32 widening;
    s32 mapped_cx;
    s32 rx;
    s32 x_start, x_end, y_start, y_end;
    s32 x, y;
    s32 buf_idx;
    u8* buf0;
    u8* buf1;

    if ((enable == 0) || (radius <= 0)) {
        return;
    }

    widening = spotlight_widening();
    mapped_cx = spotlight_center_x(cx, widening);
    rx = spotlight_radius_x(radius, widening);

    x_start = mapped_cx - rx;
    x_end = mapped_cx + rx;
    y_start = cy - radius;
    y_end = cy + radius;
    if (y_start >= y_end) {
        return;
    }

    buf_idx = SPOTLIGHT_BUF_IDX;
    buf0 = SPOTLIGHT_BUF0[buf_idx];
    buf1 = SPOTLIGHT_BUF1[buf_idx];

    for (y = y_start; y < y_end; y++) {
        if ((y < 0) || (y >= 240)) {
            continue;
        }
        for (x = x_start; x < x_end; x++) {
            if ((x < 0) || (x >= 320)) {
                continue;
            }
            s32 offset = y * 160 + (x >> 1);
            buf0[offset] = 0;
            buf1[offset] = 0;
        }
    }
}

RECOMP_PATCH void func_8010BD9C_game_guys_magic_boxes(s16 enable, s16 cx, s16 cy, s16 radius, u16 bitmask) {
    f32 widening;
    f32 horiz_scale;
    f32 r_sq;
    s32 mapped_cx;
    s32 rx;
    s32 x_start, x_end, y_start, y_end;
    s32 x, y;
    s32 buf_idx;
    u8* buf0;
    u8* buf1;
    u8 hi_mask;

    if ((enable == 0) || (radius <= 0)) {
        return;
    }

    widening = spotlight_widening();
    horiz_scale = spotlight_horiz_scale(widening);
    mapped_cx = spotlight_center_x(cx, widening);
    rx = spotlight_radius_x(radius, widening);
    r_sq = (f32)radius * (f32)radius;

    x_start = mapped_cx - rx;
    x_end = mapped_cx + rx;
    y_start = cy - radius;
    y_end = cy + radius;
    if (y_start >= y_end) {
        return;
    }

    buf_idx = SPOTLIGHT_BUF_IDX;
    buf0 = SPOTLIGHT_BUF0[buf_idx];
    buf1 = SPOTLIGHT_BUF1[buf_idx];
    hi_mask = (u8)(bitmask << 4);

    for (y = y_start; y < y_end; y++) {
        s32 dy;
        f32 dy_sq;

        if ((y < 0) || (y >= 240)) {
            continue;
        }
        dy = y - cy;
        dy_sq = (f32)(dy * dy);

        for (x = x_start; x < x_end; x++) {
            f32 dx;

            if ((x < 0) || (x >= 320)) {
                continue;
            }
            dx = ((f32)x - (f32)mapped_cx) * horiz_scale;
            if ((dx * dx + dy_sq) < r_sq) {
                s32 offset = y * 160 + (x >> 1);
                if (x & 1) {
                    buf0[offset] |= (u8)bitmask;
                    buf1[offset] |= 0x01;
                } else {
                    buf0[offset] |= hi_mask;
                    buf1[offset] |= 0x10;
                }
            }
        }
    }
}
