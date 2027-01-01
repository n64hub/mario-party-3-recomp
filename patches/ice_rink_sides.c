#include "painted_sides.h"

// Ice Rink Risk's (overlay 0x19) snow past 4:3's sides (n64hub/mario-party-trinity-recomp#1113).
//
// The round rink and the snow with its pines are one 320x240 picture behind the 3D, held at its 4:3 size
// (patches/widescreen.c's held_scenes), so that the rink stays round and its edge where the players fall off it. Here
// the snow goes on to the window's sides, painted once from the picture's own pixels: painted_sides.c lays the parts of
// the picture that have only snow in them (snow_areas), in the light of snow_light, and a few of the picture's pines
// stand on it with their shadows, up at the back as the picture's do (planted).
//
// The picture's last column has a few dark pixels that are not snow, at lines 56, 153 to 155 and 223 to 226: at 4:3
// they are at the screen's edge, here they were in the middle of the snow. So its last column is taken to be the one
// before it again, and the sides are drawn after the picture (us.toml's hooks at the start and the end of
// func_800579E4_main), the right one from that column on. At 4:3 that column is all of them that is in the window.
//
// Its first line is dark, and never on the screen, which has the second one twice. Painted from, it was a dark line along
// the top of the sides, so it is taken to be the second one.

#define ICE_RINK_RISK 0x19

extern s32 omovl;

static const Area snow_areas[] = {
    { 0, 104, 34, 136 }, { 0, 150, 37, 90 },    { 0, 170, 45, 70 },  { 0, 184, 54, 56 },  { 0, 200, 64, 40 },
    { 0, 210, 72, 30 },  { 0, 50, 36, 36 },     { 0, 0, 21, 30 },    { 290, 168, 29, 72 }, { 278, 178, 41, 62 },
    { 272, 192, 47, 48 }, { 258, 200, 61, 40 }, { 250, 210, 69, 30 },
};

// The tower's shadow, which reaches the picture's right side, comes to its end past it: its middle there at line
// SHADOW_Y, its upper and lower edge SHADOW_ABOVE and SHADOW_BELOW lines nearer to that a pixel further out, which is
// how its lower edge runs in the picture.
#define SHADOW_Y 92
#define SHADOW_ABOVE 0.7f
#define SHADOW_BELOW 0.95f
// How far out the snow's light goes over from the picture's at its edge to snow_average.
#define LIGHT_REACH 60

// The average of the picture's snow, taken once.
static Colour snow_average;

static Colour snow_light(const Picture* p, s32 side, s32 out, s32 y) {
    Colour light;
    f32 at = clamped((f32)out / LIGHT_REACH, 0.0f, 1.0f);
    s32 from = y;
    s32 i;

    if (side) {
        from += (s32)((y < SHADOW_Y) ? -SHADOW_ABOVE * out : SHADOW_BELOW * out);
    }
    from = (from < 8) ? 8 : ((from > SCREEN_H - 9) ? (SCREEN_H - 9) : from);
    light = picture_average(p, side, SCREEN_W - 10, from - 8, 10, 17, 1);
    for (i = 0; i < 3; i++) {
        light.c[i] += (snow_average.c[i] - light.c[i]) * at;
    }
    return light;
}

static const Cover snow = { snow_areas, sizeof(snow_areas) / sizeof(snow_areas[0]), 0, SCREEN_H, 28, 20, 16, 14, 140, 0,
                            SCREEN_H, FALSE, 2.3f, 1.5f, 40, 9.0f, snow_light };

// Where each side's random numbers start, picked as the ones whose sides show the fewest repeats.
#define SEED_LEFT 12
#define SEED_RIGHT 13

// A part of the picture with a pine, the pine itself `body` pixels wide in it, its shadow to the right of it. White
// from line `caps` of the part down is the snow on the pine; above it, the bright snow behind its tip.
typedef struct {
    Area area;
    s16 body;
    s16 caps;
} Pine;

static const Pine pines[] = {
    { { 11, 32, 50, 18 }, 28, 4 }, // blue
    { { 62, 18, 34, 20 }, 23, 0 }, // green
    { { 222, 5, 46, 25 }, 29, 0 }, // green, larger
};

// Where a pine is put, by its part's left upper corner: pixels from 4:3's side on its side of the window, and the
// screen's line.
typedef struct {
    u8 side;
    u8 pine;
    s16 x;
    s16 y;
} Planted;

static const Planted planted[] = {
    { 0, 0, -56, 6 }, { 0, 2, -118, 14 }, { 0, 0, -164, 44 }, { 0, 1, -196, 6 }, { 0, 2, -258, 28 },
    { 1, 2, 9, 8 },   { 1, 0, 70, 26 },   { 1, 1, 126, 5 },   { 1, 2, 170, 34 }, { 1, 0, 228, 8 },
};

// The pixels over which a shadow goes out at the part's right edge, and at its upper and lower one.
#define SHADOW_OUT 10.0f
#define SHADOW_EDGE 3.0f
// The colour of the picture's shadows at their darkest.
#define SHADOW 0x001818FF

// Puts a pine on the snow: itself as it is, each row from its first to its last pixel that is a colour or the white of
// its snow; and right of it the snow darker by what its shadow is darker than the snow at the part's upper right
// corner. None of the picture's snow comes with it.
static void plant(const Picture* p, const Planted* at, Row* rows) {
    const Pine* pine = &pines[at->pine];
    const Area* area = &pine->area;
    Colour snow = picture_average(p, 1, area->x + area->w - 8, area->y, 8, 5, 1);
    s32 x;
    s32 y;
    s32 i;

    for (y = 0; y < area->h; y++) {
        s32 first = pine->body;
        s32 last = pine->body / 2;
        s32 y_in = (y < area->h - 1 - y) ? y : (area->h - 1 - y);

        for (x = 0; x < pine->body; x++) {
            u16 one = picture_texel(p, 1, area->x + x, area->y + y);
            s32 most = 0;
            s32 least = 255;

            for (i = 0; i < 3; i++) {
                s32 c = texel_channel(one, i);

                most = (c > most) ? c : most;
                least = (c < least) ? c : least;
            }
            if ((most - least > 50) || ((least > 235) && (y >= pine->caps))) {
                first = (x < first) ? x : first;
                last = (x > last) ? x : last;
            }
        }
        for (x = (first < pine->body / 2) ? first : (pine->body / 2); x < area->w; x++) {
            u16 one = picture_texel(p, 1, area->x + x, area->y + y);
            s32 to = at->x + x;
            u32* on = &rows[at->y + y][at->side ? (to + 1) : -to];
            f32 r = texel_channel(one, 0);
            f32 g = texel_channel(one, 1);
            f32 b = texel_channel(one, 2);

            if ((x >= first) && (x <= last)) {
                *on = rgba(r, g, b);
            } else {
                f32 dark = clamped(1.0f - 1.1f * (r + g + b) / (snow.c[0] + snow.c[1] + snow.c[2]), 0.0f, 1.0f) *
                           clamped((area->w - x) / SHADOW_OUT, 0.0f, 1.0f) *
                           clamped((y_in + 0.5f) / SHADOW_EDGE, 0.0f, 1.0f);

                *on = blend(*on, SHADOW, dark);
            }
        }
    }
}

// Whether the sprite being drawn is the picture, for its end.
static s32 drawing = FALSE;

// func_800579E4_main(gfx, sprite)'s start.
void ice_rink_sprite(Gfx** gfx, u8* sprite) {
    Picture picture;
    Painting painting;
    s32 side;
    u32 i;

    if ((omovl != ICE_RINK_RISK) || !painted_sides_picture(&picture, sprite)) {
        return;
    }
    picture.edges_again = TRUE;
    drawing = TRUE;
    if (painted_sides_begin(&painting, &picture, 0)) {
        snow_average = picture_average(&picture, 0, SCREEN_W - 34, 110, 34, 120, 4);
        for (side = 0; side < 2; side++) {
            painted_sides_seed(side ? SEED_RIGHT : SEED_LEFT);
            painted_sides_lay(&picture, side, &snow, painting.sides[side]);
        }
        for (i = 0; i < sizeof(planted) / sizeof(planted[0]); i++) {
            plant(&picture, &planted[i], painting.sides[planted[i].side]);
        }
        painted_sides_finish(&painting, &picture);
    }
}

// Its end, after the sprite's own draw.
void ice_rink_sprite_end(Gfx** gfx) {
    if (drawing) {
        drawing = FALSE;
        painted_sides_draw(gfx);
    }
}
