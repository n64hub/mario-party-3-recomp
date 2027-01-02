// Grounds and skies that end short of a wide window's sides, drawn out past them as their models load, for a picture
// wider than 4:3.
//
// A minigame's lava, grass, snow or sky is a model of its own (a data file of the game's HMF format), made from the
// file by Hu3DModelCreate in func_8000B0A0_main, func_8000B0D4_main or func_8000B108_main (src/util.c). Its corners
// past which a wide window showed black (the frame's clear) are moved out before the model is made, each away from its
// neighbour in the same face, by the face's own length times a gain: a corner O and its neighbour I go to
// O + (O - I) * gain, and O's texture coordinates the same way, so the texture carries on across the longer face at its
// own size. A face's texture that clamps where it would go on is set to mirror instead, so the stretch past it repeats
// the texture rather than drawing out its last row. A picture no wider than 4:3 loads each model as the game has it.
//
// - 0x0C, Baby Bowser Broadside: the lava (0x2D0003), one quad whose texture repeats 6 times across it, out at both
//   ends in x.
// - 0x0D, Pump Pump Away: the ground the rockets are pumped up on (0x2E0000's attribute 3) and the flight's two skies
//   (0x2E0001, 0x2E0002), every corner out to three times its x, the texture going on at its own rate; and the bank of
//   clouds under the flight (0x2E0004), its ends at x 875 and -875 out, its texture mirrored there so the clouds meet.
// - 0x35, Baby Bowser Bonkers: the lava (0x560000, the file the game names it_yogan, 0x560002 being the net between
//   the cage's bars), a ring of four quads round the hole under the cage, whose outer edge is a trapezoid as wide as a
//   4:3 view, black past its sloping sides; its outer corners out from the ring's inner ones, away from the hole, by
//   3.5 times the ring's width.
// - 0x3E, Dorrie Dip: the grass ring (0x5F0000, its attribute 0), a ring of quads sloping up from the water to its
//   outer edge (t 0), the outer corners out from those a row in (t 0.312), up and away from the water.
// - 0x28, Snowball Summit: the mountain's skirt (0x490003, its attribute 1), from the snow at y -49 down to its foot
//   at y -749, the foot out and down from there.
// - 0x36, Motor Rooter: the mouth of each course's first pipe (0x570003's at z 8000, 0x570005's at z 8500), an
//   octagon 70 from its axis that the camera looks into until the start, the frame's white clear past it in each
//   view's corners; its rim out to five times as far from the axis, the last ring of the pipe's wall a funnel to it,
//   its panels going on at their own size.
// - 0x37, Silly Screws: the checkered wall's segment (0x580000), which the game lays four times end to end along z,
//   the first copy's near end (its z 0) at z 1150; with the camera on the leftmost screws, at the start and when a
//   player is on them, a 16:9 half showed black past that end at its bottom left. That end goes on by a segment's
//   length, whose texture repeats twice along it, so where the copies overlap their checks fall on each other.
// - 0x3F, Swinging with Sharks: the cliff wall (0x600000's attribute 0), which ends at x -1551 at the left of the
//   opening's close shot of the swing and at x 1592 at the right of the play's view as its camera turns right, each
//   end on along the wall by as far again as its last panel; and the water (0x600001's attribute 0), one quad from
//   x -1500 to 1500, both its ends out by a quarter of its width.
// - 0x22, Curtain Call: the stage's two side curtains (0x430002's attribute 0), each one quad 190 wide, the left at
//   x -425 (its face 0, from x -75 at its outer edge to 115), the right at 425 (face 1, from -115 to 75 at its outer
//   edge), whose outer edges a 1.44 picture ends at: past them are the wings, where the Goombas, Boos and Koopas wait
//   to walk on. Each outer edge goes out by 5 times the curtain's width (to x 1450 from the middle, past a 32:9
//   window's sides at about 1190), its folds going on mirrored as its texture already wraps, so they hide the wings
//   at any width.
// - 0x06, Hide and Sneak: the stage's two narrow curtains and the drape over them (0x270002). The curtains (its
//   attribute 0, a quad each, each moved by a transform of its own: the left from x -112 at the foot of its outer
//   edge to 335, the right from -335 to 112 there) hang at 4:3's sides while the players hide and guess, and the
//   drape (attribute 1, x -879 to 878) is as wide as a 4:3 picture. Past them a wider window showed the forest, its
//   picture held at 4:3 and carried on there by its pattern (widescreen.c's held_scenes), and the black above it that
//   4:3 keeps behind the drape. Each curtain's outer edge (its corners between x -200 and 0, or 0 and 200, as the
//   other's inner edge lies past them) goes out by 4 times its width and each end of the drape by twice its half (to
//   x 2634, past a 32:9 window's sides at about 2340), their textures going on as they already wrap, so they hide the
//   forest past 4:3 as at 4:3.
// - 0x03, Spotlight Swim: the brick floor round the pool and the wall at its back (0x240000's attribute 0), a frame
//   of mitred strips from x -1125 to 1125 whose far ends a 1.55 picture ended at. Its corners past x 1000 either way
//   (the frame's outer edge and the wall's ends) go straight out along x to three times their x, z and y kept, so the
//   strips sharing a corner stay joined and the pool's rim and the frame's inner edge stay where they are; the bricks
//   go on at their own size, lit as the rest of the floor in both the lights' phases.
// - 0x34, Bowser Toss: the castle's wall with the gate (0x550001's attribute 11), whose end at z 412 the opening's view
//   down the arena showed inside a 16:9 window's left side, sky past it. That end goes on by the wall's own length, its
//   stones repeating as they do across it.
// - 0x2B, Three Door Monty: the moat's water under the doors (0x4C000D), one quad from x -1600 to 1600 that ends at
//   4:3's sides. Both its ends go out to three times as far, its ripples repeating as they do across it, so the moat
//   goes on with the castle's wall (scene_patches.c).
// - 0x1A, Locked Out: the room's two side walls (0x3B0000), their wallpaper (its attribute 5) and the baseboard under
//   it (attribute 4), one long quad each that ends 984 in front of the eye (the model's x -625, turned to run along z),
//   which a 1.45 picture ended at, black past it. That end comes on toward the eye and past it by the wall's own length,
//   so the walls reach a window's sides at any width, the clouds and the boards repeating at their own size. They are
//   the room's own faces, in the model's own draw, so whatever light or dimming the room gets they get too. The floor's
//   front edge lies under the picture's bottom, so it needs nothing.
// - 0x11, Puddle Paddle: the sand round the pool (0x320000's attribute 0), one level sheet from the pool's rim out to
//   four corners, x 2095 either way at the back and 1175 at the front, where a 1.55 picture ended at the front two.
//   Its four corners, the only ones further than 1600 from the pool's middle (the rim's furthest is 1315), go out to
//   2.8 times their x at the back, 4.5 times at the front, and 1.75 times their z, y kept, so the sand still meets the
//   rim and its two sides, which run from a back corner to a front one, are past a 32:9 window's. In z because its far
//   edge was in view: the screen's top 4 lines were black over it, at 4:3 too. The game lays its grains by two
//   maps, one in front of the pool's middle and one behind it, sheared into each other across the long faces at the
//   sides: 4:3 had the edges where they don't meet outside its picture or close to its sides, but drawn out with their
//   corners they were straight breaks in the sand's pattern across both sides of a wide window
//   (mario-party-trinity-recomp#1107). All of it is laid by the front's map instead (sand_map), which goes on over every
//   edge. A face's coordinates are kept within 16 repeats of 0, the most the vertices hold, and the back face, which
//   spans both back corners, would need more than that to reach 32:9 at the game's own size, so the grains are a ninth
//   larger.
// - 0x15, Treadmill Grill: the checkered floor (0x360005), one quad 1500 either way from its middle, which the game puts
//   at x 100, z -1200, its checks repeating 15 times across it. Its far left corner ended a 1.6 picture, black past it
//   (#691), so both its sides go out to three times as far, the checks repeating at their own size. Its near edge was in
//   view too, the screen's bottom lines black under it, so that one goes on toward the camera by 0.4 of its length.
// - 0x52, the Mushroom Genie's flight: the tunnel of light round it (0x1301F6), two octagonal tubes one inside the
//   other (attributes 1 and 2) along z, drawn 4 times their size by a camera of its own at z 5000 with a 100 degree
//   view. Both end at z 1000 (4000 as drawn), where the inner one is just wider than a 4:3 picture, so a wider window
//   showed its straight edges inside the sides with only the outer one past them. Both go on straight towards the
//   camera to z 1224 (4896, 104 from it, where they are wider than any window), their light repeating along them as
//   it does. The genie and the player are drawn by the other camera.
// - 0x3C, Hey, Batter, Batter!: the purple front of the field (0x5D0001's attribute 5), three triangles that meet at
//   the field's middle and end at z 498, where the fence behind the batter stands. The opening's camera looks past that
//   fence from behind it, and a 16:9 window showed the sky under the field's end at its bottom left. The two corners
//   there go on as far again from the field's middle, the sand going on at its own size.
// - 0x26, Cheep Cheep Chase: the doorway at the goal's far end (0x470002's one face with no picture), a flat grey as
//   light as the arch's stones, which 4:3 keeps past its right side and a wide window showed as the winner walks up to
//   it. It takes the model's own dark blue (its material 8, colour 0F0E3B), as the dark past a door.

#include "patches.h"
#include "game/hmfman.h"
#include "game/data.h"

f32 mp_aspect_ratio(void);
// The engine's src/netplay/engine_native.cpp: the shape the game plays by, the one every copy in a match agreed (the
// window's own out of one): a model widened or not stays in the game's memory.
f32 mp_play_aspect_ratio(void);

// Which corners of a face a widening moves.
enum {
    PICK_X_MAX, // the face's corners at its largest x
    PICK_X_MIN, // the face's corners at its smallest x
    PICK_T,     // the corners whose t is `value`
    PICK_Y,     // the corners whose y (in the model's units, after its scale) is `value`
    PICK_X_SCALE, // every corner, out from x 0 by its own x times the gain, its texture by the face's own rate across x
    PICK_X,     // the corners whose x (in the model's units, after its scale) is `value`
    PICK_Z_FLARE, // the corners whose z is `value`, out from the axis at `axis` (x, y) by their distance from it
                  // times the gain, their texture on at its own rate along the face
    PICK_X_BELOW, // the corners whose x (in the model's units, after its scale) is less than `value`
    PICK_X_ABOVE, // the corners whose x is more than `value`
    PICK_FAR,   // the corners further than `value` from the model's middle in x and z (in its units, after its scale)
    PICK_Z_MAX, // the face's corners at its largest z
    PICK_X_BETWEEN, // the corners whose x is between `value` and `axis`'s first (one edge of one face of a pair)
    PICK_Z,     // the corners whose z (in the model's units, after its scale) is `value`
    PICK_X_OUT, // the corners further than `value` from x 0, out from it straight along x by their own x times the
                // gain, their texture by the face's own rate across x (PICK_X_SCALE for those corners alone)
    PICK_FAR_X_OUT, // PICK_FAR's corners, out along x by their own x times the gain (`axis`'s second for those in
                    // front, z over 0) and along z by their own z times `axis`'s first; the texture of every
                    // corner of the attribute by `map`
    PICK_Z_MIDDLE, // PICK_Z's corners, in faces with a corner at the model's middle (x 0, z 0): on from that one
    PAINT_PLAIN, // no corner moves: the faces with no picture (attribute -1) take the model's material `value`
};

// Which of the attribute's texture clamps become mirrors, or repeats.
#define MIRROR_T 1
#define MIRROR_S 2
#define REPEAT_S 4 // s's clamp becomes a repeat instead, for a picture whose two ends meet

typedef struct {
    s32 file;   // the data file (directory << 16 | file)
    s16 attr;   // the faces' attribute (-1: every face)
    u8 pick;    // which corners (PICK_*)
    u8 wrap;    // which of the attribute's clamps become mirrors (MIRROR_*) or repeats (REPEAT_S)
    f32 value;  // PICK_T's t, PICK_Y's y, PICK_Z's z, PICK_X's, PICK_X_BELOW's and PICK_X_ABOVE's x, PICK_FAR's
                // and PICK_FAR_X_OUT's distance, PICK_X_OUT's distance in x
    f32 gain;   // how far past O, in face lengths from I (PICK_Z_FLARE: in O's distances from the axis)
    f32 axis[2]; // PICK_Z_FLARE's axis, its x and y; PICK_X_BETWEEN's other end in x; PICK_FAR_X_OUT's gain along z,
                // and its gain along x for the corners in front (z over 0), where `gain` is the back ones'
    const f32 (*map)[3]; // PICK_FAR_X_OUT's texture coordinates, s and t: how much each grows across x and across z (in
                         // the model's units, after its scale), and what it is at x 0, z 0
} Widening;

// How Puddle Paddle's sand is laid in front of the pool's middle, the grains a ninth larger (the game's rates by 0.9).
static const f32 sand_map[2][3] = {
    { 0.00293916f * 0.9f, -0.00143296f * 0.9f, 0.22593956f },
    { -0.00058649f * 0.9f, -0.00404219f * 0.9f, 0.07338473f },
};

static const Widening widenings[] = {
    { 0x2D0003, -1, PICK_X_MAX, FALSE, 0.0f, 0.85f },
    { 0x2D0003, -1, PICK_X_MIN, FALSE, 0.0f, 0.85f },
    { 0x2E0000, 3, PICK_X_SCALE, FALSE, 0.0f, 2.0f },
    { 0x2E0001, -1, PICK_X_SCALE, FALSE, 0.0f, 2.0f },
    { 0x2E0002, -1, PICK_X_SCALE, FALSE, 0.0f, 2.0f },
    { 0x2E0004, 0, PICK_X, MIRROR_S, 875.0f, 1.0f },
    { 0x2E0004, 0, PICK_X, MIRROR_S, -875.0f, 1.0f },
    { 0x560000, -1, PICK_FAR, FALSE, 90.0f, 3.5f },
    { 0x5F0000, 0, PICK_T, MIRROR_T, 0.0f, 1.0f },
    { 0x490003, 1, PICK_Y, MIRROR_T, -749.0f, 0.4f },
    { 0x570003, 0, PICK_Z_FLARE, FALSE, 8000.0f, 4.0f, { 0.0f, 0.0f } },
    { 0x570005, 0, PICK_Z_FLARE, FALSE, 8500.0f, 4.0f, { -1646.875f, 0.0f } },
    { 0x600000, 0, PICK_X_BELOW, FALSE, -1500.0f, 1.0f },
    { 0x600000, 0, PICK_X_ABOVE, FALSE, 1500.0f, 1.0f },
    { 0x600001, 0, PICK_X_MAX, FALSE, 0.0f, 0.25f },
    { 0x600001, 0, PICK_X_MIN, FALSE, 0.0f, 0.25f },
    { 0x580000, 0, PICK_Z_MAX, FALSE, 0.0f, 1.0f },
    { 0x430002, 0, PICK_X, FALSE, -75.0f, 5.0f },
    { 0x430002, 0, PICK_X, FALSE, 75.0f, 5.0f },
    { 0x270002, 0, PICK_X_BETWEEN, FALSE, -200.0f, 4.0f, { 0.0f, 0.0f } },
    { 0x270002, 0, PICK_X_BETWEEN, FALSE, 0.0f, 4.0f, { 200.0f, 0.0f } },
    { 0x270002, 1, PICK_X_BELOW, FALSE, -800.0f, 2.0f },
    { 0x270002, 1, PICK_X_ABOVE, FALSE, 800.0f, 2.0f },
    { 0x240000, 0, PICK_X_OUT, FALSE, 1000.0f, 2.0f },
    { 0x550001, 11, PICK_Z, FALSE, 411.8f, 1.0f },
    { 0x4C000D, -1, PICK_X_SCALE, FALSE, 0.0f, 2.0f },
    { 0x3B0000, 4, PICK_X, REPEAT_S, -625.0f, 1.0f },
    { 0x3B0000, 5, PICK_X, FALSE, -625.0f, 1.0f },
    { 0x320000, 0, PICK_FAR_X_OUT, FALSE, 1600.0f, 1.8f, { 0.75f, 3.5f }, sand_map },
    { 0x360005, -1, PICK_X_SCALE, FALSE, 0.0f, 2.0f },
    { 0x360005, -1, PICK_Z_MAX, FALSE, 0.0f, 0.4f },
    { 0x5D0001, 5, PICK_Z_MIDDLE, FALSE, 498.3f, 1.0f },
    { 0x470002, -1, PAINT_PLAIN, FALSE, 8.0f, 0.0f },
    { 0x1301F6, 1, PICK_Z, FALSE, 1000.0f, 0.064f },
    { 0x1301F6, 2, PICK_Z, FALSE, 1000.0f, 0.064f },
};

#define WIDENINGS (sizeof(widenings) / sizeof(widenings[0]))

// The model data is big-endian and packed (a vertex is 9 bytes, a face's corner 12 after a 1-byte type), so its values
// are read and written a byte at a time.
static u32 rd32(u8* p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}

static s16 rd16(u8* p) {
    return (s16)((p[0] << 8) | p[1]);
}

static void wr16(u8* p, s32 v) {
    p[0] = (u8)(v >> 8);
    p[1] = (u8)v;
}

static f32 rdf(u8* p) {
    union {
        u32 u;
        f32 f;
    } v;
    v.u = rd32(p);
    return v.f;
}

static void wrf(u8* p, f32 f) {
    union {
        u32 u;
        f32 f;
    } v;
    v.f = f;
    p[0] = (u8)(v.u >> 24);
    p[1] = (u8)(v.u >> 16);
    p[2] = (u8)(v.u >> 8);
    p[3] = (u8)v.u;
}

// The model's chunk `tag` (its data after the tag and size), or NULL.
static u8* hmf_chunk(u8* data, const char* tag, u32* size) {
    u32 i = 0xC;
    u32 n;

    for (;;) {
        n = rd32(data + i + 4);
        if ((data[i] == tag[0]) && (data[i + 1] == tag[1]) && (data[i + 2] == tag[2]) && (data[i + 3] == tag[3])) {
            *size = n;
            return data + i;
        }
        if ((data[i] == 'S') && (data[i + 1] == 'T') && (data[i + 2] == 'R') && (data[i + 3] == 'G')) {
            return NULL; // the last chunk
        }
        i += 8 + n + (n & 1);
        if (i > 0x100000) {
            return NULL;
        }
    }
}

// The most corners a face has, and the most vertices a model widened here has.
#define CORNERS 4
#define MOVES 256

typedef struct {
    u16 vertex;
    u16 widening;
    f32 d[3];
} Move;

// A face's corner and how far its texture coordinates move.
typedef struct {
    u8* corner;
    f32 d[2];
} UvMove;

// Applies the widenings of `file` to its model data, before the model is made of it.
static void widen(u8* data, s32 file) {
    static Move moves[MOVES];
    static UvMove uvs[MOVES];
    s32 nuv = 0;
    u32 vsize, fsize, asize;
    u8* vtx;
    u8* fac;
    u8* atr;
    u8* p;
    u8* end;
    u8* corner[CORNERS];
    u8 pick[CORNERS];
    f32 pos[CORNERS][3];
    f32 scale;
    s32 count = 0;
    s32 nv, c, k, i, j, a;
    u32 w;

    if (data == NULL) {
        return;
    }
    for (w = 0; w < WIDENINGS; w++) {
        if (widenings[w].file == file) {
            break;
        }
    }
    if (w == WIDENINGS) {
        return;
    }
    vtx = hmf_chunk(data, "VTX1", &vsize);
    fac = hmf_chunk(data, "FAC1", &fsize);
    if ((vtx == NULL) || (fac == NULL)) {
        return;
    }
    nv = (u16)rd16(vtx + 8);
    scale = rdf(vtx + 0xC);

    for (w = 0; w < WIDENINGS; w++) {
        const Widening* wd = &widenings[w];

        if (wd->file != file) {
            continue;
        }
        p = fac + 0x10;
        end = fac + 8 + fsize;
        while (p < end) {
            s16 attr;
            f32 lo[3] = { 1e9f, 1e9f, 1e9f };
            f32 hi[3] = { -1e9f, -1e9f, -1e9f };

            // A face: its type (a triangle, a quad, or a line of 2 corners) and its corners, then 2 bytes and its
            // attribute.
            // (Not a switch, nor is the pick below: a jump table's label was written twice in the recompiled patches.)
            if (*p == 0x16) {
                c = 3;
            } else if (*p == 0x35) {
                c = 4;
            } else if ((*p >= 0x2F) && (*p <= 0x32)) {
                c = 2;
            } else {
                c = 0;
            }
            if (c == 0) {
                break;
            }
            if (c == 2) {
                p += 1 + 2 * 4 + 3;
                continue;
            }
            for (k = 0; k < c; k++) {
                u8* v;
                corner[k] = p + 1 + k * 12;
                v = vtx + 0x10 + 9 * (u16)rd16(corner[k]);
                for (j = 0; j < 3; j++) {
                    pos[k][j] = rd16(v + 2 * j) * scale;
                    if (pos[k][j] < lo[j]) {
                        lo[j] = pos[k][j];
                    }
                    if (pos[k][j] > hi[j]) {
                        hi[j] = pos[k][j];
                    }
                }
            }
            attr = rd16(p + 1 + c * 12 + 2);
            p += 1 + c * 12 + 5;
            if ((wd->attr >= 0) && (attr != wd->attr)) {
                continue;
            }
            if (wd->pick == PAINT_PLAIN) {
                // A corner's material is the two bytes after its vertex.
                for (k = 0; (k < c) && (attr == -1); k++) {
                    wr16(corner[k] + 2, (s32)wd->value);
                }
                continue;
            }
            if (wd->pick == PICK_FAR_X_OUT) {
                f32 uv[CORNERS][2];

                for (k = 0; k < c; k++) {
                    f32 dx = 0.0f;
                    f32 dz = 0.0f;

                    if ((pos[k][0] * pos[k][0] + pos[k][2] * pos[k][2]) > (wd->value * wd->value)) {
                        dx = pos[k][0] * ((pos[k][2] > 0.0f) ? wd->axis[1] : wd->gain);
                        dz = pos[k][2] * wd->axis[0];
                        i = (u16)rd16(corner[k]);
                        for (a = 0; a < count; a++) {
                            if ((moves[a].vertex == i) && (moves[a].widening == w)) {
                                break;
                            }
                        }
                        if ((a == count) && (count < MOVES) && (i < nv)) {
                            moves[count].vertex = i;
                            moves[count].widening = w;
                            moves[count].d[0] = dx;
                            moves[count].d[1] = 0.0f;
                            moves[count].d[2] = dz;
                            count++;
                        }
                    }
                    for (j = 0; j < 2; j++) {
                        uv[k][j] = wd->map[j][0] * (pos[k][0] + dx) + wd->map[j][1] * (pos[k][2] + dz) + wd->map[j][2];
                    }
                }
                // The texture repeats, so a face's coordinates are its own by whole repeats: those nearest 0.
                for (j = 0; j < 2; j++) {
                    f32 least = uv[0][j];
                    f32 most = uv[0][j];
                    f32 middle;
                    s32 whole;

                    for (k = 1; k < c; k++) {
                        if (uv[k][j] < least) {
                            least = uv[k][j];
                        }
                        if (uv[k][j] > most) {
                            most = uv[k][j];
                        }
                    }
                    middle = (least + most) * 0.5f;
                    whole = (s32)(middle < 0.0f ? middle - 0.5f : middle + 0.5f);
                    for (k = 0; k < c; k++) {
                        uv[k][j] -= (f32)whole;
                    }
                }
                for (k = 0; (k < c) && (nuv < MOVES); k++) {
                    uvs[nuv].corner = corner[k];
                    for (j = 0; j < 2; j++) {
                        uvs[nuv].d[j] = uv[k][j] - rdf(corner[k] + 4 + 4 * j);
                    }
                    nuv++;
                }
                continue;
            }
            if ((wd->pick == PICK_X_SCALE) || (wd->pick == PICK_X_OUT)) {
                // The face's texture coordinates' rate across x, from its first three corners in its plane: x and
                // whichever of y and z, o, it spans more of.
                s32 o = ((hi[1] - lo[1]) > (hi[2] - lo[2])) ? 1 : 2;
                f32 ax = pos[1][0] - pos[0][0];
                f32 ao = pos[1][o] - pos[0][o];
                f32 bx = pos[2][0] - pos[0][0];
                f32 bo = pos[2][o] - pos[0][o];
                f32 det = ax * bo - bx * ao;
                f32 rate[2] = { 0.0f, 0.0f };

                if ((det > 1e-3f) || (det < -1e-3f)) {
                    for (j = 0; j < 2; j++) {
                        f32 du = rdf(corner[1] + 4 + 4 * j) - rdf(corner[0] + 4 + 4 * j);
                        f32 dv = rdf(corner[2] + 4 + 4 * j) - rdf(corner[0] + 4 + 4 * j);
                        rate[j] = (du * bo - dv * ao) / det;
                    }
                }
                for (k = 0; k < c; k++) {
                    f32 dx = pos[k][0] * wd->gain;

                    if ((wd->pick == PICK_X_OUT) && (pos[k][0] <= wd->value) && (pos[k][0] >= -wd->value)) {
                        continue;
                    }
                    if (nuv < MOVES) {
                        uvs[nuv].corner = corner[k];
                        uvs[nuv].d[0] = rate[0] * dx;
                        uvs[nuv].d[1] = rate[1] * dx;
                        nuv++;
                    }
                    i = (u16)rd16(corner[k]);
                    for (a = 0; a < count; a++) {
                        if ((moves[a].vertex == i) && (moves[a].widening == w)) {
                            break;
                        }
                    }
                    if ((a == count) && (count < MOVES) && (i < nv)) {
                        moves[count].vertex = i;
                        moves[count].widening = w;
                        moves[count].d[0] = dx;
                        moves[count].d[1] = 0.0f;
                        moves[count].d[2] = 0.0f;
                        count++;
                    }
                }
                continue;
            }
            for (k = 0; k < c; k++) {
                if (wd->pick == PICK_X_MAX) {
                    pick[k] = (pos[k][0] > hi[0] - 1.0f);
                } else if (wd->pick == PICK_X_MIN) {
                    pick[k] = (pos[k][0] < lo[0] + 1.0f);
                } else if (wd->pick == PICK_Z_MAX) {
                    pick[k] = (pos[k][2] > hi[2] - 1.0f);
                } else if (wd->pick == PICK_T) {
                    f32 t = rdf(corner[k] + 8) - wd->value;
                    pick[k] = (t > -0.002f) && (t < 0.002f);
                } else if (wd->pick == PICK_X) {
                    f32 x = pos[k][0] - wd->value;
                    pick[k] = (x > -1.0f) && (x < 1.0f);
                } else if (wd->pick == PICK_X_BELOW) {
                    pick[k] = (pos[k][0] < wd->value);
                } else if (wd->pick == PICK_X_ABOVE) {
                    pick[k] = (pos[k][0] > wd->value);
                } else if (wd->pick == PICK_X_BETWEEN) {
                    pick[k] = (pos[k][0] > wd->value) && (pos[k][0] < wd->axis[0]);
                } else if ((wd->pick == PICK_Z_FLARE) || (wd->pick == PICK_Z) || (wd->pick == PICK_Z_MIDDLE)) {
                    f32 z = pos[k][2] - wd->value;
                    pick[k] = (z > -1.0f) && (z < 1.0f);
                } else if (wd->pick == PICK_FAR) {
                    pick[k] = (pos[k][0] * pos[k][0] + pos[k][2] * pos[k][2]) > (wd->value * wd->value);
                } else {
                    f32 y = pos[k][1] - wd->value;
                    pick[k] = (y > -1.0f) && (y < 1.0f);
                }
            }
            // Each picked corner O moves away from its neighbour I in the face that isn't picked: the edge of picked
            // corners goes out as a whole.
            for (k = 0; k < c; k++) {
                s32 in;
                f32 d[3];
                f32 along;

                if (!pick[k]) {
                    continue;
                }
                in = (k + c - 1) % c;
                if (pick[in]) {
                    in = (k + 1) % c;
                    if (pick[in]) {
                        continue;
                    }
                }
                if (wd->pick == PICK_Z_MIDDLE) {
                    for (i = 0; i < c; i++) {
                        if ((pos[i][0] * pos[i][0] + pos[i][2] * pos[i][2]) < 1.0f) {
                            in = i;
                        }
                    }
                }
                // O moves by d, and its texture coordinates on from I's by `along` face lengths: a flare moves O out
                // from the axis rather than on from I, its texture on by as many face lengths as O moves.
                along = wd->gain;
                for (j = 0; j < 3; j++) {
                    d[j] = (pos[k][j] - pos[in][j]) * wd->gain;
                }
                if (wd->pick == PICK_Z_FLARE) {
                    f32 length = 0.0f;

                    d[0] = (pos[k][0] - wd->axis[0]) * wd->gain;
                    d[1] = (pos[k][1] - wd->axis[1]) * wd->gain;
                    d[2] = 0.0f;
                    for (j = 0; j < 3; j++) {
                        length += (pos[k][j] - pos[in][j]) * (pos[k][j] - pos[in][j]);
                    }
                    along = (length > 1.0f) ? __builtin_sqrtf((d[0] * d[0] + d[1] * d[1]) / length) : 0.0f;
                }
                if (nuv < MOVES) {
                    uvs[nuv].corner = corner[k];
                    for (j = 0; j < 2; j++) {
                        uvs[nuv].d[j] = (rdf(corner[k] + 4 + 4 * j) - rdf(corner[in] + 4 + 4 * j)) * along;
                    }
                    nuv++;
                }
                // A vertex shared by faces moves once in each widening (a corner at both ends, by both).
                i = (u16)rd16(corner[k]);
                for (a = 0; a < count; a++) {
                    if ((moves[a].vertex == i) && (moves[a].widening == w)) {
                        break;
                    }
                }
                if ((a == count) && (count < MOVES) && (i < nv)) {
                    moves[count].vertex = i;
                    moves[count].widening = w;
                    for (j = 0; j < 3; j++) {
                        moves[count].d[j] = d[j];
                    }
                    count++;
                }
            }
        }
        if (wd->wrap && (wd->attr >= 0)) {
            // The attributes: a count, then each a size and its bytes; the fourth byte after its size is s's wrap
            // and the fifth t's, 0x2E clamp, 0x2D repeat, 0x2C mirror.
            atr = hmf_chunk(data, "ATR1", &asize);
            if (atr != NULL) {
                u8* r = atr + 0xA;
                for (a = 0; a < rd16(atr + 8); a++) {
                    if ((a == wd->attr) && (wd->wrap & MIRROR_S) && (r[5] == 0x2E)) {
                        r[5] = 0x2C;
                    }
                    if ((a == wd->attr) && (wd->wrap & REPEAT_S) && (r[5] == 0x2E)) {
                        r[5] = 0x2D;
                    }
                    if ((a == wd->attr) && (wd->wrap & MIRROR_T) && (r[6] == 0x2E)) {
                        r[6] = 0x2C;
                    }
                    r += 2 + rd16(r);
                }
            }
        }
    }
    // The moves, each from the model as the game has it (a corner at both ends of a face moves by both).
    for (a = 0; a < nuv; a++) {
        for (j = 0; j < 2; j++) {
            wrf(uvs[a].corner + 4 + 4 * j, rdf(uvs[a].corner + 4 + 4 * j) + uvs[a].d[j]);
        }
    }
    for (a = 0; a < count; a++) {
        u8* v = vtx + 0x10 + 9 * moves[a].vertex;
        for (j = 0; j < 3; j++) {
            f32 m = rd16(v + 2 * j) + moves[a].d[j] / scale;
            wr16(v + 2 * j, (s32)(m < 0.0f ? m - 0.5f : m + 0.5f));
        }
    }
}

// The model of data file `file`, widened as it loads for a picture wider than 4:3: the shape the game plays by
// (mp_play_aspect_ratio), as the model's vertices are game memory, the same on every copy in a match.
static u16 backdrops_model(s32 file, s32 flags) {
    void* data = DataRead(file);

    if (mp_play_aspect_ratio() > 4.0f / 3.0f + 0.01f) {
        widen(data, file);
    }
    return Hu3DModelCreate(data, flags);
}

RECOMP_PATCH u16 func_8000B0A0_main(s32 arg0, s32 arg1) {
    return backdrops_model(arg0, arg1);
}

RECOMP_PATCH u16 func_8000B0D4_main(s32 arg0, s32 arg1) {
    return backdrops_model(arg0, arg1);
}

RECOMP_PATCH u16 func_8000B108_main(s32 arg0, s32 arg1) {
    return backdrops_model(arg0, arg1);
}
