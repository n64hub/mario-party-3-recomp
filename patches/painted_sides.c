#include "painted_sides.h"
#include "rt64_extended_gbi.h"

// Painting a held scene's ground on past 4:3's sides, out of the pixels of its 320x240 picture (painted_sides.h).
//
// Each side is covered with overlapping pieces of the parts of the picture that have only that ground in them (a
// Cover's areas). A piece is the one of its `tries` random ones that differs least from what it overlaps, brought to
// the light of its place, and laid along the line on which the two differ least (least_line), softly. So nothing ends
// in a straight line, and no piece comes again at a regular distance. The first pieces overlap the picture's own edge,
// carried on for a few pixels, so the sides begin with exactly its colours.
//
// The sides are painted once for a picture and drawn before it. At 4:3 all of them is outside the window.

// The sides are RGBA32, 1024 texels of which fill the texture memory: 64 by 16 a load, a texel all round for the
// filter.
#define LOAD_ROWS 16
#define STRIP_ROWS 14
#define STRIPS ((SCREEN_H + STRIP_ROWS - 1) / STRIP_ROWS)
#define COMMANDS (64 + 2 * STRIPS * REACH * 10)
#define PROJECTION_SCALE 480.0f

// The memory of the engine's lists for the scenes with a table (scene_patches.c), which a scene painted here has none
// of.
void* scene_patches_memory(u32 size);
extern s32 scene_patches_memory_lent;
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);

#define MAX_PIECES 256
// The pixels over which a ground goes over from the picture's edge carried on, and, where that is its last column alone,
// for pieces as they are in the picture.
#define PICTURE_EDGE 8
#define COLUMN_EDGE 4

// A piece of the picture within SAME_X and SAME_Y pixels of one already laid less than SAME_REACH away counts as this
// much more different.
#define SAME_X 20
#define SAME_Y 10
#define SAME_REACH 160
#define SAME_WORSE 1.35f
// How far out the light goes over from the picture's at its edge to the same all along the side.
#define LIGHT_REACH 70

typedef struct {
    s16 x;
    s16 y;
    s16 to_x;
    s16 flipped;
    // Its height where it is upside down, or 0.
    s16 upended;
} Piece;

static Vtx vertices[2][STRIPS][REACH][4];
static Gfx commands[COMMANDS] __attribute__((aligned(8)));
static Mtx projection;
static Mtx identity;
static Vp viewport = { {
    { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 },
    { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 },
} };
// The picture the sides were painted from: its texels, palette and a sum of its outermost columns.
static u32 made_from[3];
static u32 chance;

void painted_sides_seed(u32 seed) {
    chance = seed;
}

s32 random_below(s32 count) {
    chance = chance * 1103515245 + 12345;
    return ((chance >> 16) & 0x7FFF) % count;
}

u16 picture_texel(const Picture* p, s32 side, s32 column, s32 y) {
    s32 x = side ? column : (SCREEN_W - 1 - column);

    if (p->edges_again) {
        x = (x == SCREEN_W - 1) ? (x - 1) : x;
        y = (y == 0) ? 1 : y;
    }
    if ((p->front_texels != NULL) && (y >= p->front_top)) {
        return p->front_palette[p->front_texels[(y - p->front_top) * SCREEN_W + x]];
    }
    return p->palette[p->texels[y * SCREEN_W + x]];
}

s32 texel_channel(u16 texel, s32 i) {
    s32 v = (texel >> (11 - 5 * i)) & 0x1F;

    return (v << 3) | (v >> 2);
}

u32 rgba(f32 r, f32 g, f32 b) {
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

u32 blend(u32 under, u32 over, f32 at) {
    f32 c[3];
    s32 i;

    for (i = 0; i < 3; i++) {
        f32 a = (under >> (24 - 8 * i)) & 0xFF;
        f32 b = (over >> (24 - 8 * i)) & 0xFF;

        c[i] = a + (b - a) * at;
    }
    return rgba(c[0], c[1], c[2]);
}

f32 clamped(f32 v, f32 low, f32 high) {
    return (v < low) ? low : ((v > high) ? high : v);
}

Colour picture_average(const Picture* p, s32 side, s32 column, s32 y, s32 width, s32 height, s32 step) {
    Colour mean;
    s32 sum[3] = { 0, 0, 0 };
    s32 count = 0;
    s32 i;
    s32 j;
    s32 k;

    for (j = y; j < y + height; j += step) {
        for (i = column; i < column + width; i += step) {
            u16 one = picture_texel(p, side, i, j);

            for (k = 0; k < 3; k++) {
                sum[k] += texel_channel(one, k);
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
    near = picture_average(p, side, SCREEN_W - 14, top, 14, bottom - top, 1);
    far = picture_average(p, !side, SCREEN_W - 14, top, 14, bottom - top, 1);
    for (i = 0; i < 3; i++) {
        near.c[i] += ((near.c[i] + far.c[i]) / 2 - near.c[i]) * at;
    }
    return near;
}

// A pixel of a piece, x outward from its side toward the picture, in the light it is laid in.
static u32 piece_pixel(const Picture* p, s32 side, const Cover* cover, const Piece* piece, const Colour* gain, s32 x,
                       s32 y) {
    f32 c[3] = { 0.0f, 0.0f, 0.0f };
    f32 across;
    f32 down;
    s32 i;
    s32 k;

    if (piece->flipped) {
        x = cover->piece_w + cover->lap_w - 1 - x;
    }
    if (cover->wider == 0.0f) {
        u16 one = picture_texel(p, side, piece->x + x, piece->y + y);

        return rgba(texel_channel(one, 0) * gain->c[0], texel_channel(one, 1) * gain->c[1],
                    texel_channel(one, 2) * gain->c[2]);
    }
    if (piece->upended) {
        y = piece->upended - 1 - y;
    }
    across = x / cover->wider;
    down = y / cover->higher;
    x = (s32)across;
    y = (s32)down;
    across -= x;
    down -= y;
    for (i = 0; i < 4; i++) {
        u16 one = picture_texel(p, side, piece->x + x + (i & 1), piece->y + y + (i >> 1));
        f32 part = ((i & 1) ? across : (1.0f - across)) * ((i >> 1) ? down : (1.0f - down));

        for (k = 0; k < 3; k++) {
            c[k] += texel_channel(one, k) * part;
        }
    }
    return rgba(c[0] * gain->c[0], c[1] * gain->c[1], c[2] * gain->c[2]);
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
static void least_line(s32 cost[][MAX_LAP], s32 length, s32 width, s8* line) {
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

// How much of a piece there is beside the line it is laid along: none of it to all of it over the cover's `soft` pixels.
// Snow's are most of the lap, and all of them stay inside it: cut off at its side, they left a straight edge.
static f32 beside(const Cover* cover, s32 at, s32 line, s32 lap) {
    f32 half = cover->soft * 0.5f;
    f32 middle = (cover->wider != 0.0f) ? clamped(line, half, lap - 1 - half) : line;

    return clamped((at - middle + half) / cover->soft, 0.0f, 1.0f);
}

// The light of a cover with one of its own, at every LIGHT_STEP pixels out and down.
#define LIGHT_STEP 8
#define LIGHT_COLUMNS ((SIDE_W + LIGHT_STEP - 1) / LIGHT_STEP + 1)
#define LIGHT_ROWS (SCREEN_H / LIGHT_STEP + 1)
#define LAID 170.0f

static const Colour laid_light = { { LAID, LAID, LAID } };
static Colour lights[LIGHT_ROWS][LIGHT_COLUMNS];

static void make_lights(const Picture* p, s32 side, const Cover* cover) {
    s32 i;
    s32 j;

    for (j = 0; j < LIGHT_ROWS; j++) {
        for (i = 0; i < LIGHT_COLUMNS; i++) {
            lights[j][i] = cover->light(p, side, i * LIGHT_STEP, cover->top + j * LIGHT_STEP);
        }
    }
}

// A colour laid as light as LAID in the light of its place, or, taken, the other way round.
static u32 lit(u32 colour, s32 out, s32 y, s32 taken) {
    s32 i = out / LIGHT_STEP;
    s32 j = y / LIGHT_STEP;
    f32 x_at = (f32)(out % LIGHT_STEP) / LIGHT_STEP;
    f32 y_at = (f32)(y % LIGHT_STEP) / LIGHT_STEP;
    f32 c[3];
    s32 k;

    for (k = 0; k < 3; k++) {
        f32 above = lights[j][i].c[k] + (lights[j][i + 1].c[k] - lights[j][i].c[k]) * x_at;
        f32 below = lights[j + 1][i].c[k] + (lights[j + 1][i + 1].c[k] - lights[j + 1][i].c[k]) * x_at;
        f32 light = above + (below - above) * y_at;

        light = (light < 1.0f) ? 1.0f : light;
        c[k] = ((colour >> (24 - 8 * k)) & 0xFF) * (taken ? (LAID / light) : (light / LAID));
    }
    return rgba(c[0], c[1], c[2]);
}

void painted_sides_lay(const Picture* p, s32 side, const Cover* cover, Row* rows) {
    static Piece laid[MAX_PIECES];
    static s32 cost[MAX_PIECE][MAX_LAP];
    s8 left[MAX_PIECE];
    s8 above[MAX_PIECE];
    s32 height = cover->bottom - cover->top;
    s32 width = cover->piece_w + cover->lap_w;
    s32 pieces = 0;
    // A piece drawn larger is looked at in half as many pixels across: its neighbours are nearly the same.
    s32 apart = (cover->wider != 0.0f) ? 2 : 1;
    s32 to_x;
    s32 to_y;
    s32 x;
    s32 y;
    s32 i;

    if (cover->light != NULL) {
        make_lights(p, side, cover);
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < cover->lap_w; x++) {
            u16 one = picture_texel(p, side, SCREEN_W - 1 - (cover->mirrored ? x : 0), cover->top + y);

            rows[y][x + 1] = rgba(texel_channel(one, 0), texel_channel(one, 1), texel_channel(one, 2));
            if (cover->light != NULL) {
                rows[y][x + 1] = lit(rows[y][x + 1], x, y, TRUE);
            }
        }
    }

    for (to_x = 0; to_x < SIDE_W; to_x += cover->piece_w) {
        for (to_y = 0; to_y < height; to_y += cover->piece_h) {
            s32 lap = (to_y == 0) ? 0 : cover->lap_h;
            s32 start = to_y - lap;
            s32 tall = cover->piece_h + lap;
            // A piece's size in the picture.
            s32 from_w = (cover->wider != 0.0f) ? ((s32)((width - 1) / cover->wider) + 2) : width;
            s32 from_h = (cover->wider != 0.0f) ? ((s32)((tall - 1) / cover->higher) + 2) : tall;
            s32 middle = cover->top + start + tall / 2;
            s32 out = to_x + width / 2;
            s32 row = (middle < SCREEN_H) ? middle : (SCREEN_H - 1);
            Colour light = (cover->light != NULL) ? laid_light : light_at(p, side, cover, out, row);
            Colour best_gain = { { 1.0f, 1.0f, 1.0f } };
            Piece best = { 0, 0, 0, 0, 0 };
            f32 least = -1.0f;
            s32 tries;
            s32 found = 0;

            for (tries = 0; (found < cover->tries) && (tries < cover->tries * 40); tries++) {
                const Area* area = &cover->areas[random_below(cover->count)];
                Colour gain;
                Piece piece;
                f32 sum = 0.0f;
                f32 over = 0.0f;
                f32 worse = 1.0f;
                s32 rows_in = (start + tall < height) ? tall : (height - start);
                s32 columns_in = (to_x + width < SIDE_W) ? width : (SIDE_W - to_x);
                s32 count = ((rows_in + 1) / 2) * ((cover->lap_w + apart - 1) / apart);
                s32 over_count = ((columns_in + 1) / 2) * ((lap + apart - 1) / apart);

                if ((area->w < from_w) || (area->h < from_h)) {
                    continue;
                }
                piece.x = (side ? area->x : (SCREEN_W - area->x - area->w)) + random_below(area->w - from_w + 1);
                piece.y = area->y + random_below(area->h - from_h + 1);
                piece.to_x = to_x;
                piece.flipped = random_below(2);
                piece.upended = ((cover->wider != 0.0f) && random_below(2)) ? tall : 0;
                i = piece.y - (cover->top + start);
                if ((i > cover->move) || (i < -cover->move)) {
                    continue;
                }
                found++;

                gain = picture_average(p, side, piece.x, piece.y, from_w, from_h, apart * 2);
                for (i = 0; i < 3; i++) {
                    gain.c[i] = clamped(light.c[i] / ((gain.c[i] < 1.0f) ? 1.0f : gain.c[i]), 0.75f, 1.33f);
                }
                for (i = 0; i < pieces; i++) {
                    s32 dx = laid[i].x - piece.x;
                    s32 dy = laid[i].y - piece.y;

                    if ((dx < SAME_X) && (dx > -SAME_X) && (dy < SAME_Y) && (dy > -SAME_Y) &&
                        (to_x - laid[i].to_x < SAME_REACH)) {
                        worse *= SAME_WORSE;
                    }
                }
                // A piece is left as soon as it is worse than the best one: most are after a few rows, and all of them
                // to their end held the game up as the scene began.
                for (y = 0; (y < rows_in) && ((least < 0.0f) || (sum / count * worse < least)); y += 2) {
                    for (x = 0; x < cover->lap_w; x += apart) {
                        sum += difference(rows[start + y][to_x + x + 1],
                                          piece_pixel(p, side, cover, &piece, &gain, x, y));
                    }
                }
                sum /= count;
                if (lap != 0) {
                    for (x = 0; (x < columns_in) && ((least < 0.0f) || ((sum + over / over_count) * worse < least));
                         x += 2) {
                        for (y = 0; y < lap; y += apart) {
                            over += difference(rows[start + y][to_x + x + 1],
                                               piece_pixel(p, side, cover, &piece, &gain, x, y));
                        }
                    }
                    sum += over / over_count;
                }
                sum *= worse;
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
                for (x = 0; x < cover->lap_w; x++) {
                    cost[y][x] = (start + y < height) ? difference(rows[start + y][to_x + x + 1],
                                                                  piece_pixel(p, side, cover, &best, &best_gain, x, y))
                                                      : 0;
                }
            }
            least_line(cost, tall, cover->lap_w, left);
            if (lap != 0) {
                for (x = 0; x < width; x++) {
                    for (y = 0; y < lap; y++) {
                        cost[x][y] = (to_x + x < SIDE_W)
                                         ? difference(rows[start + y][to_x + x + 1],
                                                      piece_pixel(p, side, cover, &best, &best_gain, x, y))
                                         : 0;
                    }
                }
                least_line(cost, width, lap, above);
            }
            for (y = 0; (y < tall) && (start + y < height); y++) {
                for (x = 0; (x < width) && (to_x + x < SIDE_W); x++) {
                    f32 at = (x < cover->lap_w) ? beside(cover, x, left[y], cover->lap_w) : 1.0f;
                    u32* to = &rows[start + y][to_x + x + 1];

                    // Nothing of a first piece at the picture's edge; all of it soon after an edge that is one column
                    // carried on.
                    if (to_x == 0) {
                        s32 edge = (cover->mirrored || (cover->wider != 0.0f)) ? PICTURE_EDGE : COLUMN_EDGE;
                        f32 begun = clamped((f32)x / edge, 0.0f, 1.0f);

                        at = (!cover->mirrored || (at > begun)) ? begun : at;
                    }
                    if (y < lap) {
                        at *= beside(cover, y, above[x], lap);
                    }
                    if (at > 0.0f) {
                        *to = blend(*to, piece_pixel(p, side, cover, &best, &best_gain, x, y), at);
                    }
                }
            }
        }
    }

    if (cover->light != NULL) {
        for (y = 0; y < height; y++) {
            for (x = 0; x < SIDE_W; x++) {
                rows[y][x + 1] = lit(rows[y][x + 1], x, y, FALSE);
            }
        }
    }
}

// A picture's data (its frames, 12 bytes each, at +0, its palette at +0xC, its bits a texel at +0x18): a frame's texels,
// then its width and height, u16s. Whether it is as wide as the screen, `rows` rows high and CI8.
static s32 picture_data(const u8* data, s32 frame, s32 rows, const u8** texels, const u16** palette) {
    const u8* at;

    if ((data == NULL) || (*(const u8**)data == NULL)) {
        return FALSE;
    }
    at = *(const u8**)data + frame * 12;
    *texels = *(const u8**)at;
    *palette = *(const u16**)(data + 0xC);
    return (*(const u16*)(at + 4) == SCREEN_W) && (*(const u16*)(at + 6) == rows) &&
           (*(const u16*)(data + 0x18) == 8) && (*texels != NULL) && (*palette != NULL);
}

// A sprite's data is at 0x84, the frame shown an s16 at 0x90.
s32 painted_sides_picture_rows(Picture* picture, const u8* sprite, s32 rows) {
    picture->edges_again = FALSE;
    picture->front_texels = NULL;
    return picture_data(*(const u8**)(sprite + 0x84), *(const s16*)(sprite + 0x90), rows, &picture->texels,
                        &picture->palette);
}

s32 painted_sides_picture(Picture* picture, const u8* sprite) {
    return painted_sides_picture_rows(picture, sprite, SCREEN_H);
}

s32 painted_sides_front(Picture* picture, const u8* data, s32 top) {
    picture->front_top = top;
    return picture_data(data, 0, SCREEN_H - top, &picture->front_texels, &picture->front_palette);
}

s32 painted_sides_begin(Painting* painting, const Picture* picture, s32 spare) {
    u32 sum = 0x811C9DC5;
    Row* rows;
    s32 y;

    for (y = 0; y < SCREEN_H; y++) {
        sum = (sum ^ picture_texel(picture, 0, SCREEN_W - 1, y)) * 0x01000193;
        sum = (sum ^ picture_texel(picture, 1, SCREEN_W - 1, y)) * 0x01000193;
    }
    if (scene_patches_memory_lent && (made_from[0] == (u32)picture->texels) &&
        (made_from[1] == (u32)picture->palette) && (made_from[2] == sum)) {
        return FALSE;
    }
    rows = scene_patches_memory((2 * SCREEN_H + spare) * sizeof(Row));
    if (rows == NULL) {
        return FALSE;
    }
    made_from[0] = (u32)picture->texels;
    made_from[1] = (u32)picture->palette;
    made_from[2] = sum;
    painting->sides[0] = rows;
    painting->sides[1] = rows + SCREEN_H;
    painting->spare = rows + 2 * SCREEN_H;
    return TRUE;
}

// Each row's first and last column, and the list that draws the sides.
void painted_sides_finish(const Painting* painting, const Picture* picture) {
    Gfx* list = commands;
    s32 side;
    s32 strip;
    s32 tile;
    s32 i;

    for (side = 0; side < 2; side++) {
        for (i = 0; i < SCREEN_H; i++) {
            Row* row = &painting->sides[side][i];
            u16 one = picture_texel(picture, side, SCREEN_W - 1, i);

            (*row)[0] = rgba(texel_channel(one, 0), texel_channel(one, 1), texel_channel(one, 2));
            (*row)[SIDE_W + 1] = (*row)[SIDE_W];
        }
    }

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
                gDPLoadTextureTile(list++, painting->sides[side], G_IM_FMT_RGBA, G_IM_SIZ_32b, SIDE_W + 2, SCREEN_H,
                                   from, first, from + TILE + 1, last, 0, G_TX_NOMIRROR | G_TX_CLAMP,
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

void painted_sides_draw(Gfx** gfx) {
    if (scene_patches_memory_lent) {
        gSPDisplayList((*gfx)++, commands);
    }
}
