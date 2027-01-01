#include "painted_sides.h"

// Storm Chasers' (overlay 0x2F) desert past 4:3's sides (n64hub/mario-party-trinity-recomp#1106).
//
// The canyon's wall, the sand and the fenced arena are one 320x240 picture behind the 3D, held at its 4:3 size
// (patches/widescreen.c's held_scenes). Here the wall and the sand go on to the window's sides, painted once from the
// picture's own pixels: painted_sides.c paints each from the parts of the picture that have only sand, or only wall,
// in them (sand_areas, wall_areas).
//
// The wall's foot, which the arena's round shape takes lower toward the picture's sides, goes on down a little and then
// level, uneven as the picture's is (lay_wall).
//
// The sides are drawn before the picture (us.toml's hook at the start of func_800579E4_main). At 4:3 all of them is
// outside the window. The fence's front, which the game draws again over the players, has nothing at its sides.

#define STORM_CHASERS 0x2F

extern s32 omovl;

static const Area sand_areas[] = {
    { 0, 106, 33, 28 },   { 290, 116, 30, 56 }, { 290, 62, 30, 16 },  { 0, 213, 54, 23 },
    { 85, 220, 165, 17 }, { 288, 190, 32, 46 },
};
static const Area wall_areas[] = {
    { 8, 0, 24, 56 },  { 8, 0, 52, 26 },   { 96, 0, 104, 32 }, { 138, 0, 60, 40 },
    { 238, 0, 20, 45 }, { 222, 0, 98, 26 }, { 290, 0, 30, 53 },
};

#define WALL_BOTTOM 72

static const Cover sand = { sand_areas, sizeof(sand_areas) / sizeof(sand_areas[0]), 54, SCREEN_H, 20, 14, 8, 6, 60, 62,
                            SCREEN_H, TRUE, 0.0f, 0.0f, 32, 3.0f, NULL };
static const Cover wall = { wall_areas, sizeof(wall_areas) / sizeof(wall_areas[0]), 0, WALL_BOTTOM, 16, 26, 8, 8, 40, 0,
                            54, FALSE, 0.0f, 0.0f, 32, 3.0f, NULL };

// Where each side's random numbers start, picked as the ones whose sides show the fewest repeats.
#define SEED_LEFT 1
#define SEED_RIGHT 2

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

// func_800579E4_main(gfx, sprite)'s start. The wall is painted by itself before it is laid on the sand.
void storm_chasers_sprite(Gfx** gfx, u8* sprite) {
    Picture picture;
    Painting painting;
    s32 side;

    if ((omovl != STORM_CHASERS) || !painted_sides_picture(&picture, sprite)) {
        return;
    }
    if (painted_sides_begin(&painting, &picture, WALL_BOTTOM)) {
        for (side = 0; side < 2; side++) {
            painted_sides_seed(side ? SEED_RIGHT : SEED_LEFT);
            painted_sides_lay(&picture, side, &sand, &painting.sides[side][sand.top]);
            painted_sides_lay(&picture, side, &wall, painting.spare);
            lay_wall(painting.sides[side], painting.spare);
        }
        painted_sides_finish(&painting, &picture);
    }
    painted_sides_draw(gfx);
}
