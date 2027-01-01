#include "patches.h"
#include "rt64_extended_gbi.h"

// Storm Chasers' (overlay 0x2F) desert past 4:3's sides (n64hub/mario-party-trinity-recomp#1106).
//
// The canyon's wall, the sand and the fenced arena are one 320x240 picture behind the 3D, held at its 4:3 size
// (patches/widescreen.c's held_scenes). Here the wall and the sand go on to the window's sides, painted once from the
// picture's own pixels (paint_side): each side is covered with overlapping pieces of the parts of the picture that have
// only sand, or only wall, in them (sand_areas, wall_areas). A piece is the one of CANDIDATES random ones that differs
// least from what it overlaps, brought to the light of its place, and laid along the line on which the two differ
// least (least_line), softly. So nothing ends in a straight line, and no piece comes again at a regular distance. The
// first pieces overlap the picture's own edge, carried on for a few pixels, so the sides begin with exactly its colours.
//
// The wall's foot, which the arena's round shape takes lower toward the picture's sides, goes on down a little and then
// level, uneven as the picture's is (lay_wall).
//
// The sides are drawn before the picture (us.toml's hook at the start of func_800579E4_main). At 4:3 all of them is
// outside the window. The fence's front, which the game draws again over the players, has nothing at its sides.

#define STORM_CHASERS 0x2F
#define SCREEN_W 320
#define SCREEN_H 240

// A side is painted SIDE_W pixels out, past a 32:9 window's side at 267, in columns of TILE; from there it goes back
// over the same columns, turned over, to REACH of them.
#define TILE 62
#define TILES 5
#define SIDE_W (TILE * TILES)
#define REACH 10

// The sides are RGBA32, 1024 texels of which fill the texture memory: 64 by 16 a load, a texel all round for the filter.
#define LOAD_ROWS 16
#define STRIP_ROWS 14
#define STRIPS ((SCREEN_H + STRIP_ROWS - 1) / STRIP_ROWS)
#define COMMANDS (64 + 2 * STRIPS * REACH * 10)
#define PROJECTION_SCALE 480.0f

extern s32 omovl;
// The memory of the engine's lists for the scenes with a table (scene_patches.c), which this one has none of.
void* scene_patches_memory(u32 size);
extern s32 scene_patches_memory_lent;
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);

// Part of the picture, in its own pixels.
typedef struct {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
} Area;

static const Area sand_areas[] = {
    { 0, 106, 33, 28 },   { 290, 116, 30, 56 }, { 290, 62, 30, 16 },  { 0, 213, 54, 23 },
    { 85, 220, 165, 17 }, { 288, 190, 32, 46 },
};
static const Area wall_areas[] = {
    { 8, 0, 24, 56 },  { 8, 0, 52, 26 },   { 96, 0, 104, 32 }, { 138, 0, 60, 40 },
    { 238, 0, 20, 45 }, { 222, 0, 98, 26 }, { 290, 0, 30, 53 },
};

// How one of the two is laid: the screen's rows it covers, its pieces' size and how much more of each lies over the
// piece toward the picture and the one above, and how far from its own row in the picture a piece may be laid.
typedef struct {
    const Area* areas;
    s32 count;
    s16 top;
    s16 bottom;
    s16 piece_w;
    s16 piece_h;
    s16 lap_h;
    s16 move;
    // The rows of the picture that have it at the picture's sides, for its light.
    s16 light_top;
    s16 light_bottom;
    // Whether the picture's edge is carried on as it is seen in a mirror, or its last column alone: the wall's cracks
    // and streaks run down, and a crack beside its mirror image shows.
    s32 mirrored;
} Cover;

#define LAP_W 8
#define MAX_LAP_H 8
#define MAX_PIECE 36
#define MAX_PIECES 256
#define WALL_BOTTOM 72
// The pixels over which the wall goes over from the picture's last column.
#define WALL_EDGE 4

static const Cover sand = { sand_areas, sizeof(sand_areas) / sizeof(sand_areas[0]), 54, SCREEN_H, 20, 14, 6, 60, 62,
                            SCREEN_H, TRUE };
static const Cover wall = { wall_areas, sizeof(wall_areas) / sizeof(wall_areas[0]), 0, WALL_BOTTOM, 16, 26, 8, 40, 0,
                            54, FALSE };

#define CANDIDATES 32
// Where each side's random numbers start, picked as the ones whose sides show the fewest repeats.
#define SEED_LEFT 1
#define SEED_RIGHT 2
// A piece of the picture within SAME_X and SAME_Y pixels of one already laid less than SAME_REACH away counts as this
// much more different.
#define SAME_X 20
#define SAME_Y 10
#define SAME_REACH 160
#define SAME_WORSE 1.35f
// How far out the light goes over from the picture's at its edge to the same all along the side.
#define LIGHT_REACH 70

typedef struct {
    f32 c[3];
} Colour;

// The picture: its texels (CI8) and palette.
typedef struct {
    const u8* texels;
    const u16* palette;
} Picture;

typedef struct {
    s16 x;
    s16 y;
    s16 to_x;
    s16 flipped;
} Piece;

// What is painted, each side from the picture outward, a column of the picture's own first and one more at its end for
// the filter; and the wall by itself before it is laid on the sand.
typedef u32 Row[SIDE_W + 2];
typedef struct {
    Row sides[2][SCREEN_H];
    Row wall[WALL_BOTTOM];
} Painted;

static Vtx vertices[2][STRIPS][REACH][4];
static Gfx commands[COMMANDS] __attribute__((aligned(8)));
static Mtx projection;
static Mtx identity;
static Vp viewport = { { { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 } } };
// The picture the sides were painted from: its texels, palette and a sum of its outermost columns.
static u32 made_from[3];
static u32 chance;

static s32 random_below(s32 count) {
    chance = chance * 1103515245 + 12345;
    return ((chance >> 16) & 0x7FFF) % count;
}

// A pixel of the picture, its column counted outward: from its right side for the left one, from its left for the right.
static u16 texel(const Picture* p, s32 side, s32 column, s32 y) {
    return p->palette[p->texels[y * SCREEN_W + (side ? column : (SCREEN_W - 1 - column))]];
}

static s32 channel(u16 texel, s32 i) {
    s32 v = (texel >> (11 - 5 * i)) & 0x1F;

    return (v << 3) | (v >> 2);
}

static u32 rgba(f32 r, f32 g, f32 b) {
    s32 c[3];
    s32 i;

    c[0] = (s32)(r + 0.5f);
    c[1] = (s32)(g + 0.5f);
    c[2] = (s32)(b + 0.5f);
    for (i = 0; i < 3; i++) {
        c[i] = (c[i] < 0) ? 0 : ((c[i] > 255) ? 255 : c[i]);
    }
    return ((u32)c[0] << 24) | ((u32)c[1] << 16) | ((u32)c[2] << 8) | 0xFF;
}

static u32 blend(u32 under, u32 over, f32 at) {
    f32 c[3];
    s32 i;

    for (i = 0; i < 3; i++) {
        f32 a = (under >> (24 - 8 * i)) & 0xFF;
        f32 b = (over >> (24 - 8 * i)) & 0xFF;

        c[i] = a + (b - a) * at;
    }
    return rgba(c[0], c[1], c[2]);
}

static f32 clamped(f32 v, f32 low, f32 high) {
    return (v < low) ? low : ((v > high) ? high : v);
}

// The average of a box of the picture, its columns counted outward as texel's, every step-th pixel of it each way.
static Colour average(const Picture* p, s32 side, s32 column, s32 y, s32 width, s32 height, s32 step) {
    Colour mean;
    s32 sum[3] = { 0, 0, 0 };
    s32 count = 0;
    s32 i;
    s32 j;
    s32 k;

    for (j = y; j < y + height; j += step) {
        for (i = column; i < column + width; i += step) {
            u16 one = texel(p, side, i, j);

            for (k = 0; k < 3; k++) {
                sum[k] += channel(one, k);
            }
            count++;
        }
    }
    for (k = 0; k < 3; k++) {
        mean.c[k] = (f32)sum[k] / count;
    }
    return mean;
}

// The colour that is to be the average round a place on a side: the picture's at its edge, and further out the average
// of both its edges there.
static Colour light_at(const Picture* p, s32 side, const Cover* cover, s32 out, s32 y) {
    s32 top = (y - 8 < cover->light_top) ? cover->light_top : (y - 8);
    s32 bottom = (y + 9 > cover->light_bottom) ? cover->light_bottom : (y + 9);
    f32 at = clamped((f32)out / LIGHT_REACH, 0.0f, 1.0f);
    Colour near;
    Colour far;
    s32 i;

    if (top > cover->light_bottom - 9) {
        top = cover->light_bottom - 9;
    }
    if (bottom < cover->light_top + 9) {
        bottom = cover->light_top + 9;
    }
    near = average(p, side, SCREEN_W - 14, top, 14, bottom - top, 1);
    far = average(p, !side, SCREEN_W - 14, top, 14, bottom - top, 1);
    for (i = 0; i < 3; i++) {
        near.c[i] += ((near.c[i] + far.c[i]) / 2 - near.c[i]) * at;
    }
    return near;
}

// A pixel of a piece, x to the right of its side toward the picture, in the light it is laid in.
static u32 piece_pixel(const Picture* p, s32 side, const Piece* piece, s32 width, const Colour* gain, s32 x, s32 y) {
    u16 one = texel(p, side, piece->x + (piece->flipped ? (width - 1 - x) : x), piece->y + y);

    return rgba(channel(one, 0) * gain->c[0], channel(one, 1) * gain->c[1], channel(one, 2) * gain->c[2]);
}

static s32 difference(u32 a, u32 b) {
    s32 sum = 0;
    s32 i;

    for (i = 8; i <= 24; i += 8) {
        s32 d = (s32)((a >> i) & 0xFF) - (s32)((b >> i) & 0xFF);

        sum += d * d;
    }
    return sum;
}

// The line down `length` rows of `width` differences whose sum is the least, at most a column aside from row to row.
static void least_line(s32 cost[][MAX_LAP_H], s32 length, s32 width, s8* line) {
    s32 i;
    s32 j;
    s32 k;

    for (i = 1; i < length; i++) {
        for (j = 0; j < width; j++) {
            s32 least = cost[i - 1][j];

            for (k = j - 1; k <= j + 1; k += 2) {
                if ((k >= 0) && (k < width) && (cost[i - 1][k] < least)) {
                    least = cost[i - 1][k];
                }
            }
            cost[i][j] += least;
        }
    }
    k = 0;
    for (j = 1; j < width; j++) {
        if (cost[length - 1][j] < cost[length - 1][k]) {
            k = j;
        }
    }
    line[length - 1] = k;
    for (i = length - 2; i >= 0; i--) {
        s32 from = k;

        for (j = from - 1; j <= from + 1; j++) {
            if ((j >= 0) && (j < width) && (cost[i][j] < cost[i][k])) {
                k = j;
            }
        }
        line[i] = k;
    }
}

// How much of a piece there is beside the line it is laid along: none of it to all of it over three pixels.
static f32 beside(s32 at, s32 line) {
    return clamped((at - line + 1.5f) / 3.0f, 0.0f, 1.0f);
}

// Covers one side's rows with sand or wall. `rows` is the first of them, each with the picture's column before it.
static void lay(const Picture* p, s32 side, const Cover* cover, Row* rows) {
    static Piece laid[MAX_PIECES];
    static s32 cost[MAX_PIECE][MAX_LAP_H];
    s8 left[MAX_PIECE];
    s8 above[MAX_PIECE];
    s32 height = cover->bottom - cover->top;
    s32 width = cover->piece_w + LAP_W;
    s32 pieces = 0;
    s32 to_x;
    s32 to_y;
    s32 x;
    s32 y;
    s32 i;

    for (y = 0; y < height; y++) {
        for (x = 0; x < LAP_W; x++) {
            u16 one = texel(p, side, SCREEN_W - 1 - (cover->mirrored ? x : 0), cover->top + y);

            rows[y][x + 1] = rgba(channel(one, 0), channel(one, 1), channel(one, 2));
        }
    }

    for (to_x = 0; to_x < SIDE_W; to_x += cover->piece_w) {
        for (to_y = 0; to_y < height; to_y += cover->piece_h) {
            s32 lap = (to_y == 0) ? 0 : cover->lap_h;
            s32 start = to_y - lap;
            s32 tall = cover->piece_h + lap;
            s32 middle = cover->top + start + tall / 2;
            Colour light = light_at(p, side, cover, to_x + width / 2, (middle < SCREEN_H) ? middle : (SCREEN_H - 1));
            Colour best_gain = { { 1.0f, 1.0f, 1.0f } };
            Piece best = { 0, 0, 0, 0 };
            f32 least = -1.0f;
            s32 tries;
            s32 found = 0;

            for (tries = 0; (found < CANDIDATES) && (tries < CANDIDATES * 40); tries++) {
                const Area* area = &cover->areas[random_below(cover->count)];
                Colour gain;
                Piece piece;
                f32 sum = 0.0f;
                s32 count = 0;

                if ((area->w < width) || (area->h < tall)) {
                    continue;
                }
                piece.x = (side ? area->x : (SCREEN_W - area->x - area->w)) + random_below(area->w - width + 1);
                piece.y = area->y + random_below(area->h - tall + 1);
                piece.to_x = to_x;
                piece.flipped = random_below(2);
                i = piece.y - (cover->top + start);
                if ((i > cover->move) || (i < -cover->move)) {
                    continue;
                }
                found++;

                gain = average(p, side, piece.x, piece.y, width, tall, 2);
                for (i = 0; i < 3; i++) {
                    gain.c[i] = clamped(light.c[i] / ((gain.c[i] < 1.0f) ? 1.0f : gain.c[i]), 0.75f, 1.33f);
                }
                for (y = 0; (y < tall) && (start + y < height); y += 2) {
                    for (x = 0; x < LAP_W; x++) {
                        sum += difference(rows[start + y][to_x + x + 1], piece_pixel(p, side, &piece, width, &gain, x, y));
                        count++;
                    }
                }
                sum /= count;
                if (lap != 0) {
                    f32 over = 0.0f;

                    count = 0;
                    for (x = 0; (x < width) && (to_x + x < SIDE_W); x += 2) {
                        for (y = 0; y < lap; y++) {
                            over += difference(rows[start + y][to_x + x + 1], piece_pixel(p, side, &piece, width, &gain, x, y));
                            count++;
                        }
                    }
                    sum += over / count;
                }
                for (i = 0; i < pieces; i++) {
                    s32 dx = laid[i].x - piece.x;
                    s32 dy = laid[i].y - piece.y;

                    if ((dx < SAME_X) && (dx > -SAME_X) && (dy < SAME_Y) && (dy > -SAME_Y) &&
                        (to_x - laid[i].to_x < SAME_REACH)) {
                        sum *= SAME_WORSE;
                    }
                }
                if ((least < 0.0f) || (sum < least)) {
                    least = sum;
                    best = piece;
                    best_gain = gain;
                }
            }
            if (pieces < MAX_PIECES) {
                laid[pieces++] = best;
            }

            for (y = 0; y < tall; y++) {
                for (x = 0; x < LAP_W; x++) {
                    cost[y][x] = (start + y < height) ? difference(rows[start + y][to_x + x + 1],
                                                                  piece_pixel(p, side, &best, width, &best_gain, x, y))
                                                      : 0;
                }
            }
            least_line(cost, tall, LAP_W, left);
            if (lap != 0) {
                for (x = 0; x < width; x++) {
                    for (y = 0; y < lap; y++) {
                        cost[x][y] = (to_x + x < SIDE_W) ? difference(rows[start + y][to_x + x + 1],
                                                                     piece_pixel(p, side, &best, width, &best_gain, x, y))
                                                         : 0;
                    }
                }
                least_line(cost, width, lap, above);
            }
            for (y = 0; (y < tall) && (start + y < height); y++) {
                for (x = 0; (x < width) && (to_x + x < SIDE_W); x++) {
                    f32 at = (x < LAP_W) ? beside(x, left[y]) : 1.0f;
                    u32* to = &rows[start + y][to_x + x + 1];

                    // Nothing of a first piece at the picture's edge; of the wall, whose edge is one column carried on,
                    // all of it soon after.
                    if (to_x == 0) {
                        f32 begun = clamped((f32)x / (cover->mirrored ? LAP_W : WALL_EDGE), 0.0f, 1.0f);

                        at = (!cover->mirrored || (at > begun)) ? begun : at;
                    }
                    if (y < lap) {
                        at *= beside(y, above[x]);
                    }
                    if (at > 0.0f) {
                        *to = blend(*to, piece_pixel(p, side, &best, width, &best_gain, x, y), at);
                    }
                }
            }
        }
    }
}

// The wall's foot at the picture's side and how much lower it gets further out, halfway there in FOOT_REACH pixels.
#define FOOT 60.0f
#define FOOT_LOWER 7.0f
#define FOOT_REACH 48.0f

// The wall over the sand, down to its foot, a shadow along it.
static void lay_wall(Row* rows, Row* wall_rows) {
    f32 uneven = 0.0f;
    f32 toward = 0.0f;
    s32 x;
    s32 y;

    for (x = 0; x < SIDE_W; x++) {
        f32 begun = clamped(x / 8.0f, 0.0f, 1.0f);
        f32 foot;

        if ((x % 3) == 0) {
            toward = (random_below(7) - 3) * 0.5f;
        }
        uneven += (toward - uneven) * 0.5f;
        foot = FOOT + FOOT_LOWER * x / (x + FOOT_REACH) + uneven * begun;
        for (y = 0; y < WALL_BOTTOM; y++) {
            f32 at = clamped(foot - y + 0.5f, 0.0f, 1.0f);
            f32 near = foot - y - 1.0f;
            f32 shadow = 0.22f * begun * clamped(1.0f - ((near < 0.0f) ? -near : near) / 3.0f, 0.0f, 1.0f);

            if (at > 0.0f) {
                rows[y][x + 1] = blend(rows[y][x + 1], blend(wall_rows[y][x + 1], 0x000000FF, shadow), at);
            }
        }
    }
}

static void paint_side(const Picture* p, s32 side, Painted* painted) {
    Row* rows = painted->sides[side];
    s32 y;

    chance = side ? SEED_RIGHT : SEED_LEFT;
    lay(p, side, &sand, &rows[sand.top]);
    lay(p, side, &wall, painted->wall);
    lay_wall(rows, painted->wall);
    for (y = 0; y < SCREEN_H; y++) {
        u16 one = texel(p, side, SCREEN_W - 1, y);

        rows[y][0] = rgba(channel(one, 0), channel(one, 1), channel(one, 2));
        rows[y][SIDE_W + 1] = rows[y][SIDE_W];
    }
}

static void paint(const Picture* p, Painted* painted) {
    Gfx* list = commands;
    s32 side;
    s32 strip;
    s32 tile;
    s32 i;

    paint_side(p, 0, painted);
    paint_side(p, 1, painted);

    guOrtho(&projection, 0, SCREEN_W, SCREEN_H, 0, -1, 1, PROJECTION_SCALE);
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
        for (strip = 0; strip < STRIPS; strip++) {
            s32 top = strip * STRIP_ROWS;
            s32 bottom = (top + STRIP_ROWS > SCREEN_H) ? SCREEN_H : (top + STRIP_ROWS);
            s32 first = (top == 0) ? 0 : (top - 1);
            s32 last = (first + LOAD_ROWS > SCREEN_H) ? (SCREEN_H - 1) : (first + LOAD_ROWS - 1);

            for (tile = 0; tile < REACH; tile++) {
                Vtx* v = vertices[side][strip][tile];
                s32 back = tile >= TILES;
                s32 from = (back ? (TILES * 2 - 1 - tile) : tile) * TILE;

                for (i = 0; i < 4; i++) {
                    s32 outer = i >> 1;
                    // The picture's last column is soft where its edge falls inside a pixel of the window, so the right
                    // side begins a column under it, with that same column.
                    s32 under = side && (tile == 0) && !outer;
                    s32 out = (tile + outer) * TILE - under;

                    v[i].v.ob[0] = side ? (SCREEN_W + out) : -out;
                    v[i].v.ob[1] = (i & 1) ? bottom : top;
                    v[i].v.ob[2] = 0;
                    v[i].v.flag = 0;
                    // A texel lies at its left edge, as in the game's own rectangles, so the sides meet the picture as
                    // its columns meet each other.
                    v[i].v.tc[0] = (from + ((outer != back) ? TILE : 0) + side - under) << 5;
                    v[i].v.tc[1] = ((i & 1) ? bottom : top) << 5;
                    v[i].v.cn[0] = v[i].v.cn[1] = v[i].v.cn[2] = v[i].v.cn[3] = 0xFF;
                }
                gDPPipeSync(list++);
                gDPLoadTextureTile(list++, painted->sides[side], G_IM_FMT_RGBA, G_IM_SIZ_32b, SIDE_W + 2, SCREEN_H, from,
                                   first, from + TILE + 1, last, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                                   G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
                gSPVertex(list++, v, 4, 0);
                gSP2Triangles(list++, 0, 1, 3, 0, 0, 3, 2, 0);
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

// func_800579E4_main(gfx, sprite)'s start: a sprite's data at 0x84 (its frames, 12 bytes each, at +0, its palette at
// +0xC, its bits a texel at +0x18), the frame shown an s16 at 0x90: its texels, then its width and height, u16s.
void storm_chasers_sprite(Gfx** gfx, u8* sprite) {
    u8* data;
    u8* frame;
    Picture picture;
    u32 sum = 0x811C9DC5;
    s32 y;

    if (omovl != STORM_CHASERS) {
        return;
    }
    data = *(u8**)(sprite + 0x84);
    if ((data == NULL) || (*(u8**)data == NULL)) {
        return;
    }
    frame = *(u8**)data + *(s16*)(sprite + 0x90) * 12;
    picture.texels = *(const u8**)frame;
    picture.palette = *(const u16**)(data + 0xC);
    if ((*(u16*)(frame + 4) != SCREEN_W) || (*(u16*)(frame + 6) != SCREEN_H) || (*(u16*)(data + 0x18) != 8) ||
        (picture.texels == NULL) || (picture.palette == NULL)) {
        return;
    }

    for (y = 0; y < SCREEN_H; y++) {
        sum = (sum ^ texel(&picture, 0, SCREEN_W - 1, y)) * 0x01000193;
        sum = (sum ^ texel(&picture, 1, SCREEN_W - 1, y)) * 0x01000193;
    }
    if (!scene_patches_memory_lent || (made_from[0] != (u32)picture.texels) ||
        (made_from[1] != (u32)picture.palette) || (made_from[2] != sum)) {
        Painted* painted = scene_patches_memory(sizeof(Painted));

        if (painted == NULL) {
            return;
        }
        paint(&picture, painted);
        made_from[0] = (u32)picture.texels;
        made_from[1] = (u32)picture.palette;
        made_from[2] = sum;
    }
    gSPDisplayList((*gfx)++, commands);
}
