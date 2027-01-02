#include "patches.h"
#include "rt64_extended_gbi.h"

// Tick Tock Hop's (overlay 0x39) clock case past 4:3's sides (n64hub/mario-party-trinity-recomp#1024, #1146).
//
// The clock's face and its wooden case are one 320x240 picture of 16-bit texels behind the 3D, and it ends at 4:3's
// sides with the case's side boards cut off by them. It's held at its 4:3 size (patches/widescreen.c's held_scenes), so
// that the whole face shows, and here the case goes on to the window's sides in the picture's own colours.
//
// Every line of the case (the boards' grain, their edge, the dark wall under it, the edge of the red boards below) runs
// to one point over the picture, (VANISH_X, -VANISH_Y), and keeps its colour all the way down. So a line is named by how
// far from the middle it crosses the screen's top, `out`, and its colour is the average of the picture's along it
// (make_rows), from the red boards' corner at FIRST_OUT to the line through the picture's top corner at LAST_OUT.
//
// The sides are boards laid along those lines (`boards`), each showing its own part of that wood, with a finer grain over
// it made of the same wood drawn closer together. Dark seams with a light edge run between them, and across them where
// one ends and the next begins. The wood is darker beside the wall it stands on and towards the window's sides. All of
// that is nothing at the picture's side and comes in over the first pixels past it (fade_at), so the picture's own wood,
// which has no seams, goes over into it without an edge.
//
// It's drawn before the picture (us.toml's hook at the start of func_800579E4_main), which covers where the two
// overlap. At 4:3 all of it is outside the window.

#define TICK_TOCK_HOP 0x39
#define SCREEN_W 320
#define SCREEN_H 240

#define VANISH_X 160
#define VANISH_Y 410

// The row of colours, two texels for each pixel `out`: FIRST_OUT, just inside where a line leaves the picture's side at
// its bottom row, to LAST_OUT, at its top one. Texture memory holds it twice as it is, then twice with the finer grain,
// so how far down the texture a corner is says how much of that grain it has.
#define FIRST_OUT 100
#define WOOD_OUT 122
#define LAST_OUT 160
#define TEXELS 128
#define ROWS 4
#define WOOD_TEXEL ((WOOD_OUT - FIRST_OUT) * 2)
#define WOOD_TEXELS ((LAST_OUT - WOOD_OUT) * 2)
#define WALL_TEXEL ((112 - FIRST_OUT) * 2)

// How many of the picture's rows a line's colour is the average of: fewer for the red boards' (up to RED_OUT), whose
// dark joints cross them.
#define LINE_ROWS 48
#define RED_OUT 108
#define RED_ROWS 6

// The boards are cut into bands of this height, all at the same rows so that they meet exactly, and PIECES across. A
// band's two triangles' texture is off its place by a quarter of how much wider its bottom is than its top, under a
// tenth of a pixel.
#define BAND 16
#define BANDS (SCREEN_H / BAND)
#define PIECES 4

// The boards past the wall, out to 578 pixels from the middle at the screen's top: a 32:9 window's side is at 427.
#define BOARDS 16
#define JOINTS 2

// The vertices are in 16ths of a pixel.
#define UNIT 16
#define PROJECTION_SCALE 480.0f

// The most vertices and commands a side takes: its boards (the wall is one more), the seams between them (only the
// first two are near the picture, and cut into bands to fade in), and the joints across them.
#define SIDE_VERTICES                                                                                                  \
    ((BOARDS + 1) * (BANDS + 1 + JOINTS) * (PIECES + 1) + 2 * (BANDS + 1) * 7 + BOARDS * 2 * 7 +                       \
     BOARDS * JOINTS * (PIECES + 1) * 7)
#define SIDE_COMMANDS                                                                                                  \
    ((BOARDS + 1) * (BANDS * PIECES + 8) + 2 * (BANDS * 5 + 8) + BOARDS * 7 + BOARDS * JOINTS * (PIECES * 5 + 2))

typedef struct {
    u8 width;
    u8 from;          // the `out` its wood starts at
    s8 way;           // and whether it goes up from there or down
    u8 joint[JOINTS]; // the bands that start a new board, 0 for none
} Board;

// The first two go on with the picture's own wood.
static const Board boards[2][BOARDS] = {
    { { 25, 122, 1, { 11, 0 } }, { 28, 147, 1, { 7, 0 } }, { 29, 158, -1, { 2, 9 } }, { 27, 124, 1, { 8, 0 } },
      { 31, 156, -1, { 5, 12 } }, { 28, 130, 1, { 1, 10 } }, { 28, 159, -1, { 7, 0 } }, { 31, 126, 1, { 3, 11 } },
      { 28, 157, -1, { 9, 0 } }, { 30, 123, 1, { 5, 13 } }, { 28, 150, -1, { 2, 10 } }, { 29, 128, 1, { 7, 0 } },
      { 27, 155, -1, { 4, 12 } }, { 30, 125, 1, { 9, 0 } }, { 28, 158, -1, { 6, 13 } }, { 29, 131, 1, { 3, 10 } } },
    { { 29, 122, 1, { 13, 0 } }, { 27, 151, 1, { 7, 0 } }, { 31, 157, -1, { 3, 12 } }, { 29, 125, 1, { 1, 9 } },
      { 28, 150, -1, { 6, 0 } }, { 31, 123, 1, { 4, 11 } }, { 28, 158, -1, { 8, 0 } }, { 31, 129, 1, { 2, 12 } },
      { 28, 155, -1, { 5, 0 } }, { 29, 127, 1, { 10, 0 } }, { 27, 159, -1, { 3, 13 } }, { 30, 124, 1, { 8, 0 } },
      { 28, 156, -1, { 5, 11 } }, { 29, 126, 1, { 2, 9 } }, { 27, 153, -1, { 7, 0 } }, { 30, 130, 1, { 4, 12 } } },
};

// How far the grain wanders to the side on its way down, in 64ths of a pixel: one wave of it.
static const s8 wander[16] = { 0, 29, 54, 71, 77, 71, 54, 29, 0, -29, -54, -71, -77, -71, -54, -29 };

// A line between boards, across it: where its corners are, in 16ths of a pixel, and how solid they are, of 255. The
// dark seam, then the light edge beside it.
static const s8 line_at[7] = { -13, -4, 4, 13, 9, 19, 31 };
static const u8 line_alpha[7] = { 0, 180, 180, 0, 0, 72, 0 };
#define DARK_CORNERS 4

extern s32 omovl;
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);

static u32 rows[2][ROWS][TEXELS] __attribute__((aligned(64)));
static Vtx vertices[2 * SIDE_VERTICES];
static Gfx sides[96 + 2 * SIDE_COMMANDS] __attribute__((aligned(8)));
static Vtx* next_vertex;
static Mtx projection;
static Mtx identity;
static Vp viewport = { { { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 } } };
// The picture the rows were made from: its texels and a sum of its outermost columns.
static u32 made_from[2];

// The wood's texel `i` texels along, up its part of the row and down it again.
static u32 wood_texel(s32 side, s32 i) {
    i %= WOOD_TEXELS * 2;
    return rows[side][0][WOOD_TEXEL + ((i > WOOD_TEXELS) ? WOOD_TEXELS * 2 - i : i)];
}

// The finer grain on the last two rows: the wood, lighter and darker where it is itself 3 and 7 times closer together.
static void add_grain(s32 side) {
    s32 c;
    s32 i;

    for (c = 24; c > 0; c -= 8) {
        s32 mean = 0;

        for (i = 0; i < WOOD_TEXELS; i++) {
            mean += (wood_texel(side, i) >> c) & 0xFF;
        }
        mean = mean / WOOD_TEXELS + 1;
        for (i = 0; i < TEXELS - WOOD_TEXEL; i++) {
            s32 v = (rows[side][0][WOOD_TEXEL + i] >> c) & 0xFF;
            s32 wide = (s32)((wood_texel(side, i * 3) >> c) & 0xFF) - mean;
            s32 fine = (s32)((wood_texel(side, i * 7) >> c) & 0xFF) - mean;
            u32* texel = &rows[side][2][WOOD_TEXEL + i];

            v += (v * (wide * 5 + fine * 3)) / (mean * 9);
            v = (v < 0) ? 0 : ((v > 0xFF) ? 0xFF : v);
            *texel = (*texel & ~(0xFFu << c)) | ((u32)v << c);
            rows[side][3][WOOD_TEXEL + i] = *texel;
        }
    }
}

// One side's rows of colours from the picture.
static void make_rows(s32 side, const u16* texels) {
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
    add_grain(side);
}

// How much of the sides' own look there is this far from the middle, in 16ths of a pixel: none at the picture's side, all
// of it a little past it.
static f32 fade_at(s32 x) {
    f32 fade = (x - (VANISH_X + 2) * UNIT) / (10.0f * UNIT);

    return (fade < 0.0f) ? 0.0f : ((fade > 1.0f) ? 1.0f : fade);
}

// The light there: less towards the window's sides and its corners.
static f32 light_at(s32 x, s32 y) {
    f32 past = (x - VANISH_X * UNIT) / (53.0f * UNIT);
    f32 high = (y - SCREEN_H / 2 * UNIT) / (SCREEN_H / 2.0f * UNIT);

    return (past <= 0.0f) ? 1.0f : 1.0f - 0.44f * past / (past + 1.0f) * (0.8f + 0.4f * high * high);
}

// And the shadow on the wood beside the wall, and on the wall's own edge.
static f32 crease_at(s32 out) {
    f32 near = (out < WOOD_OUT * UNIT) ? (out - RED_OUT * UNIT) / ((WOOD_OUT - RED_OUT) * (f32)UNIT)
                                       : 1.0f - (out - WOOD_OUT * UNIT) / (10.0f * UNIT);

    return (near < 0.0f) ? 0.0f : 0.45f * near;
}

// The next vertex, on the line `out` at height `y`, both in 16ths of a pixel. Returns how far from the middle it is.
static s32 put_vertex(s32 side, s32 out, s32 y) {
    Vtx* p = next_vertex++;
    s32 x = (out * (y + VANISH_Y * UNIT)) / (VANISH_Y * UNIT);

    p->v.ob[0] = side ? (VANISH_X * UNIT + x) : (VANISH_X * UNIT - x);
    p->v.ob[1] = y;
    p->v.ob[2] = 0;
    p->v.flag = 0;
    p->v.tc[0] = p->v.tc[1] = 0;
    return x;
}

// Draws the grid of vertices at `grid`, `down` rows of `across`, as many rows at a time as the vertex buffer's 32 hold.
static Gfx* draw_grid(Gfx* list, Vtx* grid, s32 down, s32 across) {
    s32 most = 32 / across;
    s32 first;
    s32 i;
    s32 j;

    for (first = 0; first < down - 1; first += most - 1) {
        s32 count = (down - first < most) ? down - first : most;

        gSPVertex(list++, grid + first * across, count * across, 0);
        for (j = 0; j < count - 1; j++) {
            for (i = 0; i < across - 1; i++) {
                s32 v = j * across + i;

                gSP2Triangles(list++, v, v + across, v + across + 1, 0, v, v + across + 1, v + 1, 0);
            }
        }
    }
    return list;
}

// One board of plank `plank` (-1 for the wall), from band `top` to band `bottom`; `part` counts them down the plank.
static Gfx* draw_board(Gfx* list, s32 side, s32 plank, s32 out, s32 part, s32 top, s32 bottom) {
    const Board* board = &boards[side][(plank < 0) ? 0 : plank];
    s32 width = (plank < 0) ? WOOD_OUT - FIRST_OUT : board->width;
    f32 tone = (plank < 0) ? 0.0f : 0.024f * ((plank * 5 + part * 3 + side * 2) % 7);
    Vtx* grid = next_vertex;
    s32 band;
    s32 i;

    for (band = top; band <= bottom; band++) {
        for (i = 0; i <= PIECES; i++) {
            Vtx* p = next_vertex;
            s32 along = (width * UNIT * i) / PIECES;
            s32 line = out * UNIT + along;
            s32 x = put_vertex(side, line, band * BAND * UNIT);
            f32 fade = fade_at(x);
            f32 light = light_at(x, band * BAND * UNIT) * (1.0f - fade * tone) * (1.0f - fade * crease_at(line));
            s32 from;

            // In 64ths of a pixel `out`, which are the texture's 32nds of a texel.
            if (plank < 0) {
                from = line * 4;
            } else {
                from = board->from * 64 + board->way * along * 4;
                if (plank > 1) {
                    from += board->way * part * 9 * 64;
                }
                from += (s32)(wander[(band * 3 + plank * 5 + part * 7) & 15] * fade);
                from = (from > LAST_OUT * 64) ? LAST_OUT * 2 * 64 - from : from;
                from = (from < WOOD_OUT * 64) ? WOOD_OUT * 2 * 64 - from : from;
            }
            p->v.tc[0] = from - FIRST_OUT * 64;
            p->v.tc[1] = 16 + (s32)(64.0f * fade);
            p->v.cn[0] = p->v.cn[1] = p->v.cn[2] = (u8)(255.0f * light);
            p->v.cn[3] = 0xFF;
        }
    }
    return draw_grid(list, grid, bottom - top + 1, PIECES + 1);
}

// A line's corner: dark as the wall, or a light edge in the wood's own colour.
static void colour_line(s32 side, Vtx* p, s32 corner, s32 x, s32 y) {
    u32 colour = rows[side][0][(corner < DARK_CORNERS) ? WALL_TEXEL : WOOD_TEXEL];
    f32 alpha = line_alpha[corner] * fade_at(x);
    s32 c;

    for (c = 0; c < 3; c++) {
        s32 v = (colour >> (24 - 8 * c)) & 0xFF;

        p->v.cn[c] = (corner < DARK_CORNERS) ? v : v + (0xFF - v) / 3;
    }
    p->v.cn[3] = (u8)((corner < DARK_CORNERS) ? alpha : alpha * light_at(x, y));
}

// The seam along the line `out`.
static Gfx* draw_seam(Gfx* list, s32 side, s32 out) {
    s32 bands = (fade_at(out * UNIT) < 1.0f) ? BANDS : 1;
    s32 edge;

    for (edge = 0; edge < 2; edge++) {
        s32 first = edge ? DARK_CORNERS : 0;
        s32 across = edge ? 7 - DARK_CORNERS : DARK_CORNERS;
        Vtx* grid = next_vertex;
        s32 band;
        s32 i;

        for (band = 0; band <= bands; band++) {
            s32 y = (band * SCREEN_H * UNIT) / bands;

            for (i = first; i < first + across; i++) {
                Vtx* p = next_vertex;

                colour_line(side, p, i, put_vertex(side, out * UNIT + line_at[i], y), y);
            }
        }
        list = draw_grid(list, grid, bands + 1, across);
    }
    return list;
}

// The joint across a plank where band `band` starts.
static Gfx* draw_joint(Gfx* list, s32 side, s32 out, s32 width, s32 band) {
    s32 edge;

    for (edge = 0; edge < 2; edge++) {
        s32 first = edge ? DARK_CORNERS : 0;
        s32 down = edge ? 7 - DARK_CORNERS : DARK_CORNERS;
        Vtx* grid = next_vertex;
        s32 i;
        s32 j;

        for (j = first; j < first + down; j++) {
            s32 y = band * BAND * UNIT + line_at[j];

            for (i = 0; i <= PIECES; i++) {
                Vtx* p = next_vertex;

                colour_line(side, p, j, put_vertex(side, out * UNIT + (width * UNIT * i) / PIECES, y), y);
            }
        }
        list = draw_grid(list, grid, down, PIECES + 1);
    }
    return list;
}

static void make_sides(void) {
    Gfx* list = sides;
    s32 side;
    s32 plank;
    s32 i;

    next_vertex = vertices;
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
        s32 out = WOOD_OUT;

        gDPPipeSync(list++);
        gDPLoadTextureBlock(list++, rows[side], G_IM_FMT_RGBA, G_IM_SIZ_32b, TEXELS, ROWS, 0,
                            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK,
                            G_TX_NOLOD, G_TX_NOLOD);
        list = draw_board(list, side, -1, FIRST_OUT, 0, 0, BANDS);
        for (plank = 0; plank < BOARDS; plank++) {
            const Board* board = &boards[side][plank];
            s32 top = 0;
            s32 part = 0;

            for (i = 0; (i < JOINTS) && (board->joint[i] != 0); i++) {
                list = draw_board(list, side, plank, out, part++, top, board->joint[i]);
                top = board->joint[i];
            }
            list = draw_board(list, side, plank, out, part, top, BANDS);
            out += board->width;
        }
    }

    gDPPipeSync(list++);
    gSPTexture(list++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetRenderMode(list++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(list++, G_CC_SHADE, G_CC_SHADE);
    for (side = 0; side < 2; side++) {
        s32 out = WOOD_OUT;

        for (plank = 0; plank < BOARDS; plank++) {
            const Board* board = &boards[side][plank];

            for (i = 0; (i < JOINTS) && (board->joint[i] != 0); i++) {
                list = draw_joint(list, side, out, board->width, board->joint[i]);
            }
            out += board->width;
            list = draw_seam(list, side, out);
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
        make_rows(0, texels);
        make_rows(1, texels);
        make_sides();
        made_from[0] = (u32)texels;
        made_from[1] = sum;
    }
    gSPDisplayList((*gfx)++, sides);
}
