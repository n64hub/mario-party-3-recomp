#ifndef PAINTED_SIDES_H
#define PAINTED_SIDES_H

#include "patches.h"

// The ground of a held scene's 320x240 picture carried on past 4:3's sides, painted from the picture's own pixels
// (painted_sides.c): Storm Chasers' canyon and sand (storm_chasers_sides.c), Ice Rink Risk's snow (ice_rink_sides.c),
// Merry-Go-Chomp's circus (merry_go_chomp_sides.c).

#define SCREEN_W 320
#define SCREEN_H 240

// A side is painted SIDE_W pixels out, past a 32:9 window's side at 267, in columns of TILE; from there it goes back
// over the same columns, turned over, to REACH of them.
#define TILE 62
#define TILES 5
#define SIDE_W (TILE * TILES)
#define REACH 10

// Part of the picture, in its own pixels.
typedef struct {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
} Area;

typedef struct {
    f32 c[3];
} Colour;

// The picture: its texels (CI8) and palette, and whether its last column is to be the one before it again and its first
// line the second one (Ice Rink Risk's have pixels there that are not its ground). Its rows from `front_top` on are
// another picture's, with a palette of its own, where there is one (Merry-Go-Chomp's floor in front of its pillar).
typedef struct {
    const u8* texels;
    const u16* palette;
    s32 edges_again;
    const u8* front_texels;
    const u16* front_palette;
    s16 front_top;
} Picture;

// How one kind of ground is laid: the parts of the picture that have only it, the screen's rows it covers, its pieces'
// size and how much more of each lies over the piece toward the picture (lap_w) and the one above (lap_h), and how far
// from its own row in the picture a piece may be laid.
typedef struct {
    const Area* areas;
    s32 count;
    s16 top;
    s16 bottom;
    s16 piece_w;
    s16 piece_h;
    s16 lap_w;
    s16 lap_h;
    s16 move;
    // The rows of the picture that have it at the picture's sides, for its light.
    s16 light_top;
    s16 light_bottom;
    // Whether the picture's edge is carried on as it is seen in a mirror, or its last column alone: cracks and streaks
    // that run down show beside their mirror image.
    s32 mirrored;
    // For ground as soft as snow, of which the picture has little: how many times as wide and high as in the picture a
    // piece is laid, which may be upside down too. 0 for pieces as they are in the picture.
    f32 wider;
    f32 higher;
    // How many pieces are tried for each place, and the pixels over which one goes over to the next.
    s32 tries;
    f32 soft;
    // The colour that is to be the average round a place `out` pixels out on a side, where that changes too much for a
    // piece to have one light: every piece is laid as light as LAID, and then the whole is brought to this. NULL for
    // the picture's own colour at its edge, going over to the same on both sides (light_at), a piece at a time.
    Colour (*light)(const Picture* p, s32 side, s32 out, s32 y);
} Cover;

#define MAX_LAP 16
#define MAX_PIECE 44

// A row of what is painted, from the picture outward: a column of the picture's own first and one more at its end for
// the filter.
typedef u32 Row[SIDE_W + 2];

// What a scene paints: its two sides' rows, and those it asked for besides.
typedef struct {
    Row* sides[2];
    Row* spare;
} Painting;

// The steps of a scene's hook at the start of func_800579E4_main(gfx, sprite) (us.toml), before the picture's own draw:
// whether the sprite is a picture to paint sides for; whether they are still to be painted, with `spare` rows besides;
// once the scene has painted them, painted_sides_finish; and their draw (Ice Rink Risk's is at the function's end).
s32 painted_sides_picture(Picture* picture, const u8* sprite);
// The same for a sprite whose picture is `rows` rows high, and for the front of a picture, from its own data.
s32 painted_sides_picture_rows(Picture* picture, const u8* sprite, s32 rows);
s32 painted_sides_front(Picture* picture, const u8* data, s32 top);
s32 painted_sides_begin(Painting* painting, const Picture* picture, s32 spare);
void painted_sides_finish(const Painting* painting, const Picture* picture);
void painted_sides_draw(Gfx** gfx);

// Where the random numbers of a side start: one whose side shows few repeats.
void painted_sides_seed(u32 seed);
s32 random_below(s32 count);
// Covers one side's rows with a ground. `rows` is the first of them, each with the picture's column before it.
void painted_sides_lay(const Picture* p, s32 side, const Cover* cover, Row* rows);

// A pixel of the picture, its column counted outward: from its right side for the left one, from its left for the
// right.
u16 picture_texel(const Picture* p, s32 side, s32 column, s32 y);
s32 texel_channel(u16 texel, s32 i);
// The average of a box of the picture, its columns counted outward as a texel's, every step-th pixel of it each way.
Colour picture_average(const Picture* p, s32 side, s32 column, s32 y, s32 width, s32 height, s32 step);
u32 rgba(f32 r, f32 g, f32 b);
u32 blend(u32 under, u32 over, f32 at);
f32 clamped(f32 v, f32 low, f32 high);

#endif
