#include "patches.h"
#include "rt64_extended_gbi.h"

// Tick Tock Hop's (overlay 0x39) clock case past 4:3's sides (n64hub/mario-party-trinity-recomp#1024).
//
// The clock's face and its wooden case are one 320x240 picture of 16-bit texels behind the 3D, and it ends at 4:3's
// sides with the case's side boards cut off by them. It's held at its 4:3 size (patches/widescreen.c's held_scenes), so
// that the whole face shows, and here the case goes on to the window's sides in the picture's own colours.
//
// Every line of the case (the boards' grain, their edge, the dark wall under it, the edge of the red boards below) runs
// to one point over the picture, (VANISH_X, -VANISH_Y), and keeps its colour all the way down. So one row of colours a
// side is all there is to it: a line is named by how far from the middle it crosses the screen's top, `out`, and its
// colour is the average of the picture's along it (make_row). That row, from the red boards' corner at FIRST_OUT to the
// line through the picture's top corner at LAST_OUT, is spread over the sides as a fan of bands, and past the top
// corner the boards' part of it, from WOOD_OUT, is drawn again and again, every other time mirrored, so its grain
// joins.
//
// It's drawn before the picture (us.toml's hook at the start of func_800579E4_main), which covers where the two
// overlap. At 4:3 all of it is outside the window.

#define TICK_TOCK_HOP 0x39
#define SCREEN_W 320
#define SCREEN_H 240

#define VANISH_X 160
#define VANISH_Y 410

// The row of colours, two texels for each pixel `out`: FIRST_OUT, just inside where a line leaves the picture's side at
// its bottom row, to LAST_OUT, at its top one. Texture memory holds it as four rows alike, for the filter.
#define FIRST_OUT 100
#define WOOD_OUT 122
#define LAST_OUT 160
#define TEXELS 128
#define ROWS 4

// How many times the boards' part is drawn, each in two pieces: out to 578 pixels from the middle at the screen's top,
// past a 32:9 window's side at 427.
#define REPEATS 12
#define PIECE ((LAST_OUT - WOOD_OUT) / 2)
#define COLUMNS (2 + REPEATS * 2)

// A band's height. Its two triangles' texture is off its place by a quarter of how much wider its bottom is than its
// top, a tenth of a pixel at 8.
#define BAND 8
#define BANDS (SCREEN_H / BAND)

// The vertices are in 16ths of a pixel.
#define UNIT 16
#define PROJECTION_SCALE 480.0f
#define COMMANDS (64 + 2 * (16 + BANDS * (COLUMNS + 4)))

// How many of the picture's rows a line's colour is the average of: fewer for the red boards' (up to RED_OUT), whose
// dark joints cross them.
#define LINE_ROWS 48
#define RED_OUT 108
#define RED_ROWS 6

extern s32 omovl;
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);

static u32 rows[2][ROWS][TEXELS] __attribute__((aligned(64)));
static Vtx vertices[2][BANDS + 1][COLUMNS];
static Gfx sides[COMMANDS] __attribute__((aligned(8)));
static Mtx projection;
static Mtx identity;
static Vp viewport = { { { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 } } };
// The picture the rows were made from: its texels and a sum of its outermost columns.
static u32 made_from[2];

// One side's row of colours from the picture.
static void make_row(s32 side, const u16* texels) {
    s32 i;
    s32 c;

    for (i = 0; i < TEXELS; i++) {
        s32 doubled = FIRST_OUT * 2 + i; // `out`, in half pixels
        s32 count = (doubled < RED_OUT * 2) ? RED_ROWS : LINE_ROWS;
        s32 sum[3] = { 0, 0, 0 };
        s32 taken = 0;
        s32 y;
        u32 colour = 0xFF;

        if (doubled > LAST_OUT * 2) {
            doubled = LAST_OUT * 2;
        }
        // The lowest row the line is inside the picture on, and up from there.
        y = (VANISH_X * 2 * VANISH_Y) / doubled - VANISH_Y;
        if (y > SCREEN_H - 1) {
            y = SCREEN_H - 1;
        }
        for (; (y >= 0) && (taken < count); y--, taken++) {
            s32 x = (doubled * (y + VANISH_Y) + VANISH_Y) / (VANISH_Y * 2);
            u32 texel;

            x = side ? (VANISH_X + x) : (VANISH_X - x);
            x = (x < 0) ? 0 : ((x > SCREEN_W - 1) ? SCREEN_W - 1 : x);
            texel = texels[y * SCREEN_W + x];
            for (c = 0; c < 3; c++) {
                s32 v = (texel >> (11 - 5 * c)) & 0x1F;

                sum[c] += (v << 3) | (v >> 2);
            }
        }
        for (c = 0; c < 3; c++) {
            colour |= (u32)(sum[c] / taken) << (24 - 8 * c);
        }
        for (c = 0; c < ROWS; c++) {
            rows[side][c][i] = colour;
        }
    }
}

static void make_vertices(s32 side) {
    s32 band;
    s32 i;

    for (band = 0; band <= BANDS; band++) {
        for (i = 0; i < COLUMNS; i++) {
            Vtx* p = &vertices[side][band][i];
            s32 y = band * BAND;
            s32 out = (i == 0) ? FIRST_OUT : WOOD_OUT + (i - 1) * PIECE;
            // The row's own pixel there: up the boards' part and down it again.
            s32 turn = ((i - 1) * PIECE) % ((LAST_OUT - WOOD_OUT) * 2);
            s32 from = (i == 0) ? FIRST_OUT
                                : ((turn <= LAST_OUT - WOOD_OUT) ? WOOD_OUT + turn : LAST_OUT * 2 - WOOD_OUT - turn);
            s32 x = (out * UNIT * (y + VANISH_Y)) / VANISH_Y;

            p->v.ob[0] = side ? (VANISH_X * UNIT + x) : (VANISH_X * UNIT - x);
            p->v.ob[1] = y * UNIT;
            p->v.ob[2] = 0;
            p->v.flag = 0;
            p->v.tc[0] = ((from - FIRST_OUT) * 2) << 5;
            p->v.tc[1] = 1 << 5;
            p->v.cn[0] = p->v.cn[1] = p->v.cn[2] = p->v.cn[3] = 0xFF;
        }
    }
}

static void make_sides(void) {
    Gfx* list = sides;
    s32 side;
    s32 band;
    s32 i;

    guOrtho(&projection, 0, SCREEN_W * UNIT, SCREEN_H * UNIT, 0, -1, 1, PROJECTION_SCALE);
    // The clip space's own box, so no change.
    guOrtho(&identity, -1, 1, -1, 1, 1, -1, 1.0f);

    gEXEnable(list++);
    gEXPushScissor(list++);
    gEXSetScissor(list++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT, 0, 0, 0, SCREEN_H);
    gEXPushViewport(list++);
    gSPViewport(list++, &viewport);
    gEXPushProjectionMatrix(list++);
    gEXMatrixGroup(list++, G_EX_ID_IGNORE, G_EX_INTERPOLATE_SIMPLE, G_EX_PUSH, G_MTX_PROJECTION, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_ADJUST,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP);
    gSPMatrix(list++, &projection, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gEXMatrixGroupNoInterpolate(list++, G_EX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE);
    gSPMatrix(list++, &identity, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH);
    gEXPushGeometryMode(list++);
    gSPClearGeometryMode(list++, G_ZBUFFER | G_CULL_BOTH | G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode(list++, G_SHADE | G_SHADING_SMOOTH);
    gSPTexture(list++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPPipeSync(list++);
    gEXPushOtherMode(list++);
    gEXPushCombineMode(list++);
    gDPSetCycleType(list++, G_CYC_1CYCLE);
    gDPSetTexturePersp(list++, G_TP_PERSP);
    gDPSetTextureLUT(list++, G_TT_NONE);
    gDPSetTextureFilter(list++, G_TF_BILERP);
    gDPSetAlphaCompare(list++, G_AC_NONE);
    gDPSetRenderMode(list++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPSetCombineMode(list++, G_CC_MODULATERGB, G_CC_MODULATERGB);

    for (side = 0; side < 2; side++) {
        make_vertices(side);
        gDPPipeSync(list++);
        gDPLoadTextureBlock(list++, rows[side], G_IM_FMT_RGBA, G_IM_SIZ_32b, TEXELS, ROWS, 0,
                            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK,
                            G_TX_NOLOD, G_TX_NOLOD);
        for (band = 0; band < BANDS; band++) {
            // Two rows of a band's corners are more than the vertex buffer's 32: its first half, then its second.
            for (i = 0; i < COLUMNS - 1; i++) {
                s32 half = i % (COLUMNS / 2);

                if (half == 0) {
                    s32 count = (i == 0) ? COLUMNS / 2 + 1 : COLUMNS - COLUMNS / 2;

                    gSPVertex(list++, &vertices[side][band][i], count, 0);
                    gSPVertex(list++, &vertices[side][band + 1][i], count, 16);
                }
                gSP2Triangles(list++, half, half + 16, half + 17, 0, half, half + 17, half + 1, 0);
            }
        }
    }

    gDPPipeSync(list++);
    gEXPopCombineMode(list++);
    gEXPopOtherMode(list++);
    gEXPopGeometryMode(list++);
    gSPPopMatrix(list++, G_MTX_MODELVIEW);
    gEXPopMatrixGroup(list++, G_MTX_MODELVIEW);
    gEXPopMatrixGroup(list++, G_MTX_PROJECTION);
    gEXPopProjectionMatrix(list++);
    gEXPopViewport(list++);
    gEXPopScissor(list++);
    gSPEndDisplayList(list++);
}

// func_800579E4_main(gfx, sprite)'s start: a sprite's data at 0x84 (its frames, 12 bytes each, at +0, its bits a texel
// at +0x18), the frame shown an s16 at 0x90: its texels, then its width and height, u16s.
void tick_tock_hop_sprite(Gfx** gfx, u8* sprite) {
    u8* data;
    u8* frame;
    const u16* texels;
    u32 sum = 0x811C9DC5;
    s32 y;

    if (omovl != TICK_TOCK_HOP) {
        return;
    }
    data = *(u8**)(sprite + 0x84);
    if ((data == NULL) || (*(u8**)data == NULL)) {
        return;
    }
    frame = *(u8**)data + *(s16*)(sprite + 0x90) * 12;
    texels = *(const u16**)frame;
    if ((*(u16*)(frame + 4) != SCREEN_W) || (*(u16*)(frame + 6) != SCREEN_H) || (*(u16*)(data + 0x18) != 16) ||
        (texels == NULL)) {
        return;
    }

    for (y = 0; y < SCREEN_H; y++) {
        sum = (sum ^ texels[y * SCREEN_W]) * 0x01000193;
        sum = (sum ^ texels[y * SCREEN_W + SCREEN_W - 1]) * 0x01000193;
    }
    if ((made_from[0] != (u32)texels) || (made_from[1] != sum)) {
        make_row(0, texels);
        make_row(1, texels);
        make_sides();
        made_from[0] = (u32)texels;
        made_from[1] = sum;
    }
    gSPDisplayList((*gfx)++, sides);
}
