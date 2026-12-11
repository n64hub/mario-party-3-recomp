// Grounds that end short of a wide window's sides, drawn out past them as their models load, for a picture wider than
// 4:3.
//
// A minigame's lava, grass or snow is a model of its own (a data file of the game's HMF format), made from the file by
// Hu3DModelCreate in func_8000B0A0_main, func_8000B0D4_main or func_8000B108_main (src/util.c). Its corners past which
// a wide window showed black (the frame's clear) are moved out before the model is made, each away from its neighbour
// in the same face, by the face's own length times a gain: a corner O and its neighbour I go to O + (O - I) * gain, and
// O's texture coordinates the same way, so the texture carries on across the longer face at its own size. A face's
// texture that clamps where it would go on is set to mirror instead, so the stretch past it repeats the texture rather
// than drawing out its last row. A picture no wider than 4:3 loads each model as the game has it.
//
// - 0x0C, Baby Bowser Broadside: the lava (0x2D0003), one quad whose texture repeats 6 times across it, out at both
//   ends in x.
// - 0x35, Baby Bowser Bonkers: the lava pit (0x560002), three quads under the cage, out at both ends in x and z: out
//   in x alone, a 21:9 window showed the clear's white at its near corners, under the cage's sides.
// - 0x3E, Dorrie Dip: the grass ring (0x5F0000, its attribute 0), a ring of quads sloping up from the water to its
//   outer edge (t 0), the outer corners out from those a row in (t 0.312), up and away from the water.
// - 0x28, Snowball Summit: the mountain's skirt (0x490003, its attribute 1), from the snow at y -49 down to its foot
//   at y -749, the foot out and down from there.

#include "patches.h"
#include "game/hmfman.h"
#include "game/data.h"

f32 mp_aspect_ratio(void);

// Which corners of a face a widening moves.
enum {
    PICK_X_MAX, // the face's corners at its largest x
    PICK_X_MIN, // the face's corners at its smallest x
    PICK_Z_MAX, // the face's corners at its largest z
    PICK_Z_MIN, // the face's corners at its smallest z
    PICK_T,     // the corners whose t is `value`
    PICK_Y,     // the corners whose y (in the model's units, after its scale) is `value`
};

typedef struct {
    s32 file;   // the data file (directory << 16 | file)
    s16 attr;   // the faces' attribute (-1: every face)
    u8 pick;    // which corners (PICK_*)
    u8 mirror;  // whether the attribute's t clamp becomes a mirror
    f32 value;  // PICK_T's t, PICK_Y's y
    f32 gain;   // how far past O, in face lengths from I
} Widening;

static const Widening widenings[] = {
    { 0x2D0003, -1, PICK_X_MAX, FALSE, 0.0f, 0.85f },
    { 0x2D0003, -1, PICK_X_MIN, FALSE, 0.0f, 0.85f },
    { 0x560002, -1, PICK_X_MAX, FALSE, 0.0f, 1.0f },
    { 0x560002, -1, PICK_X_MIN, FALSE, 0.0f, 1.0f },
    { 0x560002, -1, PICK_Z_MAX, FALSE, 0.0f, 1.0f },
    { 0x560002, -1, PICK_Z_MIN, FALSE, 0.0f, 1.0f },
    { 0x5F0000, 0, PICK_T, TRUE, 0.0f, 1.0f },
    { 0x490003, 1, PICK_Y, TRUE, -749.0f, 0.4f },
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
            switch (*p) {
                case 0x16:
                    c = 3;
                    break;
                case 0x35:
                    c = 4;
                    break;
                case 0x2F:
                case 0x30:
                case 0x31:
                case 0x32:
                    c = 2;
                    break;
                default:
                    c = 0;
                    break;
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
            for (k = 0; k < c; k++) {
                switch (wd->pick) {
                    case PICK_X_MAX:
                        pick[k] = (pos[k][0] > hi[0] - 1.0f);
                        break;
                    case PICK_X_MIN:
                        pick[k] = (pos[k][0] < lo[0] + 1.0f);
                        break;
                    case PICK_Z_MAX:
                        pick[k] = (pos[k][2] > hi[2] - 1.0f);
                        break;
                    case PICK_Z_MIN:
                        pick[k] = (pos[k][2] < lo[2] + 1.0f);
                        break;
                    case PICK_T: {
                        f32 t = rdf(corner[k] + 8) - wd->value;
                        pick[k] = (t > -0.002f) && (t < 0.002f);
                        break;
                    }
                    default: {
                        f32 y = pos[k][1] - wd->value;
                        pick[k] = (y > -1.0f) && (y < 1.0f);
                        break;
                    }
                }
            }
            // Each picked corner O moves away from its neighbour I in the face that isn't picked: the edge of picked
            // corners goes out as a whole.
            for (k = 0; k < c; k++) {
                s32 in;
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
                if (nuv < MOVES) {
                    uvs[nuv].corner = corner[k];
                    for (j = 0; j < 2; j++) {
                        uvs[nuv].d[j] = (rdf(corner[k] + 4 + 4 * j) - rdf(corner[in] + 4 + 4 * j)) * wd->gain;
                    }
                    nuv++;
                }
                // A vertex shared by faces moves once in each widening (a corner at both ends, x's and z's, by both).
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
                        moves[count].d[j] = (pos[k][j] - pos[in][j]) * wd->gain;
                    }
                    count++;
                }
            }
        }
        if (wd->mirror && (wd->attr >= 0)) {
            // The attributes: a count, then each a size and its bytes; the fifth byte after its size is t's wrap,
            // 0x2E clamp, 0x2D repeat, 0x2C mirror.
            atr = hmf_chunk(data, "ATR1", &asize);
            if (atr != NULL) {
                u8* r = atr + 0xA;
                for (a = 0; a < rd16(atr + 8); a++) {
                    if ((a == wd->attr) && (r[6] == 0x2E)) {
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

// The model of data file `file`, widened as it loads for a picture wider than 4:3.
static u16 backdrops_model(s32 file, s32 flags) {
    void* data = DataRead(file);

    if (mp_aspect_ratio() > 4.0f / 3.0f + 0.01f) {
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
