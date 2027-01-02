#include "painted_sides.h"

// Merry-Go-Chomp's (overlay 0x2D) circus past 4:3's sides (n64hub/mario-party-trinity-recomp#1141).
//
// The tent, the fence and the floor with the pillar's opening in it are a 320x214 picture behind the 3D, and the floor's
// front, lines 180 to 239, a second one the minigame draws over the pillar as it sinks (func_80106054_merry_go_chomp).
// Both are held at their 4:3 size (patches/widescreen.c's held_scenes, and us.toml's hooks on that function), so that
// the pillar fills the opening. Here the circus goes on to the window's sides, painted once.
//
// The tent is a ring of ten equal sides round the opening, a corner straight behind it, and the floor has twenty equal
// rays. So what is past the picture's sides is in the picture too, further round the ring: a pixel out there is a
// place on the floor, the fence, the stands or the curtain as the picture's camera sees it, and that place turned round
// the ring by whole sides (a floor's by whole rays) until the picture shows it has its colour. Both sides of the window
// are painted from the picture's left half, as in a mirror: its right one has the platform with its pole and shadow in
// front of the ring. Each is brought to the light and the colours of the picture's own edge, less and less further out.

#define MERRY_GO_CHOMP 0x2D
#define BACK_ROWS 214
#define FRONT_TOP 180

extern s32 omovl;
// The data of the floor's front.
extern u8* D_8010C414_merry_go_chomp;

// The picture's camera, worked out from the opening, the rays' tips and the floor's corners in it: a place x to the
// left of the opening's middle, y to the back of it and z over the floor, in the opening's radius, is at
//   x: 160 - CAMERA_X * x / w    y: (CAMERA_MIDDLE + CAMERA_Y * y + CAMERA_Z * z) / w    w: 1 + DEPTH_Y * y + DEPTH_Z * z
// on the screen.
#define CAMERA_X 47.35622f
#define CAMERA_MIDDLE 178.44603f
#define CAMERA_Y -9.546125f
#define CAMERA_Z -49.04721f
#define DEPTH_Y 0.11549015f
#define DEPTH_Z -0.06565846f

// The way from the camera to the pixel out to the left of the middle and down on the screen: out * LOOK_X, down *
// LOOK_Y + LOOK_Y0, down * LOOK_Z + LOOK_Z0; and where the camera is.
#define LOOK_X 0.0211166f
#define LOOK_Y -0.0104358f
#define LOOK_Y0 7.796095f
#define LOOK_Z -0.0183568f
#define LOOK_Z0 -1.517365f
#define EYE_Y -5.933749f
#define EYE_Z 4.793144f

// The middles of a side of the ring from its corners' distance, and half a side from its middle's (cos and tan of 18
// degrees).
#define SIDE_MIDDLE 0.9510565f
#define SIDE_HALF 0.3249197f

// What stands round the floor, from the inside out: the fence, upright, the stands behind it, whose cloth is seen over
// the fence, and the curtain, up from their back edge. Each goes from a distance (of its corners) and height to
// another.
typedef struct {
    f32 near;
    f32 low;
    f32 far;
    f32 high;
} Band;

#define FLOOR_CORNER 3.854422f
#define FENCE_TOP 0.68f
#define STANDS_CORNER 6.805263f
#define STANDS_BACK 0.256020f

static const Band bands[] = {
    { FLOOR_CORNER, 0.0f, FLOOR_CORNER, FENCE_TOP },
    { FLOOR_CORNER, FENCE_TOP, STANDS_CORNER, STANDS_BACK },
    { STANDS_CORNER, STANDS_BACK, STANDS_CORNER, 9.0f },
};

#define FENCE 0
#define BANDS 3

// The ring's sides past the picture's left one: where each faces outward (x and y). The last of them comes toward the
// camera so nearly in line with it that its fence is a few pixels wide: each of those is the average along the fence
// (EDGE_ON places SIDE / EDGE_ON apart), or its posts were a row of dots.
#define RING_SIDES 3
#define EDGE_ON_SIDE 2
#define EDGE_ON 8

static const f32 facing[RING_SIDES][2] = { { 0.8090170f, 0.5877853f }, { 1.0f, 0.0f }, { 0.8090170f, -0.5877853f } };

// cos and sin of 18 degrees times 1 to 8.
#define TURNS 8

static const f32 turns[TURNS][2] = {
    { 0.9510565f, 0.3090170f },  { 0.8090170f, 0.5877853f },  { 0.5877853f, 0.8090170f },  { 0.3090170f, 0.9510565f },
    { 0.0f, 1.0f },              { -0.3090170f, 0.9510565f }, { -0.5877853f, 0.8090170f }, { -0.8090170f, 0.5877853f },
};

// The columns in from the picture's left edge over which a place seen there goes over to the same one a turn further
// on.
#define FLOOR_SEAM 3.0f
#define RING_SEAM 12.0f

// The picture at x, y, between its pixels.
static void picture_at(const Picture* p, f32 x, f32 y, f32 part, f32* colour) {
    s32 column;
    s32 row;
    s32 i;
    s32 k;

    x = clamped(x, 0.0f, SCREEN_W - 2);
    y = clamped(y, 1.0f, SCREEN_H - 3);
    column = (s32)x;
    row = (s32)y;
    x -= column;
    y -= row;
    for (i = 0; i < 4; i++) {
        u16 one = picture_texel(p, 1, column + (i & 1), row + (i >> 1));
        f32 of = part * ((i & 1) ? x : (1.0f - x)) * ((i >> 1) ? y : (1.0f - y));

        for (k = 0; k < 3; k++) {
            colour[k] += texel_channel(one, k) * of;
        }
    }
}

// The colour of a place on the floor or round it, `part` of it: that of the first turns of it that the picture shows.
static void place_colour(const Picture* p, const f32* place, s32 floor, f32 part, f32* colour) {
    f32 seam = floor ? FLOOR_SEAM : RING_SEAM;
    f32 left = 1.0f;
    s32 i;

    for (i = floor ? 0 : 1; (i < TURNS) && (left > 0.0f); i += floor ? 1 : 2) {
        f32 x = place[0] * turns[i][0] - place[1] * turns[i][1];
        f32 y = place[0] * turns[i][1] + place[1] * turns[i][0];
        f32 w = 1.0f + DEPTH_Y * y + DEPTH_Z * place[2];
        f32 to_x = SCREEN_W / 2 - CAMERA_X * x / w;
        f32 to_y = (CAMERA_MIDDLE + CAMERA_Y * y + CAMERA_Z * place[2]) / w;
        f32 of = clamped(to_x / seam, 0.0f, left);

        if ((of <= 0.0f) || (w <= 0.0f) || (to_y >= SCREEN_H - 2)) {
            continue;
        }
        picture_at(p, to_x, to_y, of * part, colour);
        left -= of;
    }
}

// The place seen at a pixel, and its colour.
static u32 circus_pixel(const Picture* p, s32 out, s32 y) {
    f32 look[3];
    f32 place[3];
    f32 colour[3] = { 0.0f, 0.0f, 0.0f };
    f32 nearest = -1.0f;
    f32 at;
    s32 side = -1;
    s32 band = -1;
    s32 i;
    s32 j;

    look[0] = (SCREEN_W / 2 + out) * LOOK_X;
    look[1] = y * LOOK_Y + LOOK_Y0;
    look[2] = y * LOOK_Z + LOOK_Z0;

    // The floor, as far out as the ring is.
    at = -EYE_Z / look[2];
    place[0] = at * look[0];
    place[1] = EYE_Y + at * look[1];
    place[2] = 0.0f;
    for (i = 0; i < RING_SIDES; i++) {
        if (place[0] * facing[i][0] + place[1] * facing[i][1] > FLOOR_CORNER * SIDE_MIDDLE) {
            break;
        }
    }
    if (i == RING_SIDES) {
        place_colour(p, place, TRUE, 1.0f, colour);
        return rgba(colour[0], colour[1], colour[2]);
    }

    for (i = 0; i < RING_SIDES; i++) {
        f32 eye_out = EYE_Y * facing[i][1];
        f32 look_out = look[0] * facing[i][0] + look[1] * facing[i][1];

        for (j = 0; j < BANDS; j++) {
            const Band* one = &bands[j];
            f32 rise = one->high - one->low;
            f32 run = (one->far - one->near) * SIDE_MIDDLE;
            f32 across = look_out * rise - look[2] * run;
            f32 z;
            f32 distance;
            f32 along;

            if ((across < 0.00001f) && (across > -0.00001f)) {
                continue;
            }
            at = ((one->near * SIDE_MIDDLE - eye_out) * rise - (one->low - EYE_Z) * run) / across;
            if ((at <= 0.0f) || ((nearest > 0.0f) && (at >= nearest))) {
                continue;
            }
            z = EYE_Z + at * look[2];
            if ((z < ((rise < 0.0f) ? one->high : one->low)) || (z > ((rise < 0.0f) ? one->low : one->high))) {
                continue;
            }
            distance = eye_out + at * look_out;
            along = (EYE_Y + at * look[1]) * facing[i][0] - at * look[0] * facing[i][1];
            if ((along > distance * SIDE_HALF) || (along < -distance * SIDE_HALF)) {
                continue;
            }
            nearest = at;
            side = i;
            band = j;
        }
    }
    if (side < 0) {
        return 0x000000FF;
    }
    place[0] = nearest * look[0];
    place[1] = EYE_Y + nearest * look[1];
    place[2] = EYE_Z + nearest * look[2];
    if ((band == FENCE) && (side == EDGE_ON_SIDE)) {
        f32 middle = FLOOR_CORNER * SIDE_MIDDLE;
        f32 half = middle * SIDE_HALF;

        for (i = 0; i < EDGE_ON; i++) {
            f32 along = half * ((2 * i + 1.0f) / EDGE_ON - 1.0f);

            place[0] = middle * facing[side][0] - along * facing[side][1];
            place[1] = middle * facing[side][1] + along * facing[side][0];
            place_colour(p, place, FALSE, 1.0f / EDGE_ON, colour);
        }
    } else {
        place_colour(p, place, FALSE, 1.0f, colour);
    }
    return rgba(colour[0], colour[1], colour[2]);
}

// The rows above and below over which a side's light at the picture's edge is taken, and those of its details; and how
// much of each is left a pixel further out.
#define LIGHT_ROWS 9
#define DETAIL_ROWS 1
#define LIGHT_KEPT 0.98f
#define DETAIL_KEPT 0.82f

static f32 average_over(f32 edge[][3], s32 y, s32 i, s32 rows) {
    f32 sum = 0.0f;
    s32 j;

    for (j = y - rows; j <= y + rows; j++) {
        sum += edge[(j < 0) ? 0 : ((j >= SCREEN_H) ? (SCREEN_H - 1) : j)][i];
    }
    return sum / (2 * rows + 1);
}

// Brings a side to the picture's own edge.
static void meet_edge(const Picture* p, s32 side, Row* rows) {
    static f32 edge[SCREEN_H][3];
    s32 x;
    s32 y;
    s32 i;

    for (y = 0; y < SCREEN_H; y++) {
        u16 one = picture_texel(p, side, SCREEN_W - 1, y);

        for (i = 0; i < 3; i++) {
            edge[y][i] = texel_channel(one, i) - (f32)((rows[y][1] >> (24 - 8 * i)) & 0xFF);
        }
    }
    for (y = 0; y < SCREEN_H; y++) {
        f32 light[3];
        f32 detail[3];

        for (i = 0; i < 3; i++) {
            light[i] = average_over(edge, y, i, LIGHT_ROWS);
            detail[i] = average_over(edge, y, i, DETAIL_ROWS) - light[i];
        }
        for (x = 0; x < SIDE_W; x++) {
            u32* to = &rows[y][x + 1];

            *to = rgba(((*to >> 24) & 0xFF) + light[0] + detail[0], ((*to >> 16) & 0xFF) + light[1] + detail[1],
                       ((*to >> 8) & 0xFF) + light[2] + detail[2]);
            for (i = 0; i < 3; i++) {
                light[i] *= LIGHT_KEPT;
                detail[i] *= DETAIL_KEPT;
            }
        }
    }
}

// func_800579E4_main(gfx, sprite)'s start.
void merry_go_chomp_sprite(Gfx** gfx, u8* sprite) {
    Picture picture;
    Painting painting;
    s32 side;
    s32 x;
    s32 y;

    if ((omovl != MERRY_GO_CHOMP) || !painted_sides_picture_rows(&picture, sprite, BACK_ROWS) ||
        !painted_sides_front(&picture, D_8010C414_merry_go_chomp, FRONT_TOP)) {
        return;
    }
    if (painted_sides_begin(&painting, &picture, 0)) {
        for (y = 0; y < SCREEN_H; y++) {
            for (x = 0; x < SIDE_W; x++) {
                painting.sides[0][y][x + 1] = circus_pixel(&picture, x + 1, y);
                painting.sides[1][y][x + 1] = painting.sides[0][y][x + 1];
            }
        }
        for (side = 0; side < 2; side++) {
            meet_edge(&picture, side, painting.sides[side]);
        }
        painted_sides_finish(&painting, &picture);
    }
    painted_sides_draw(gfx);
}
