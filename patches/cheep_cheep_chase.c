// Cheep Cheep Chase: its water past each end of the strip the game keeps, for a picture wider than 4:3.
//
// The water is four tiles 500 long along the course (one model, made by func_80106388_cheep_cheep_chase, and three
// Hu3DModelLink copies of it), in a row. Each frame (func_80106484_cheep_cheep_chase) a tile is shown once it is within
// 900 ahead of the camera's target along the course (Center.z), and once it is 1000 behind it the tile is hidden and
// moved on to the row's front (func_801093CC_cheep_cheep_chase, and for the first, the object's own place). So the row
// only ever reaches 750 past the camera's target to each side, about as far as a 4:3 picture shows at the wall: with a
// wide window the water ended on a slant short of its right side, with the bare floor past it, and past its left side
// once a tile was moved on. The show reach is stretched by as much as the picture is wider (as us.toml's hooks stretch
// the course's pieces), and the row gets two more tiles at each end, placed each frame where the game would put its
// next tiles there: the front ones shown within that stretched reach, the back ones within 1000 stretched and only
// where the game had water (from -250 on, its first tile). A tile the game moves on it hides, and shows the next frame
// at the earliest, while the front ones are placed past it at once: for that frame the water ended where it did before,
// short of a wide picture's right side, as a slant with the bare floor past it. So a tile moved on is shown that frame
// where it now is, if within the stretched reach. At 4:3 the stretch is 1, a tile moved on is never within 900, the
// front ones are never within 900 and the back ones never within 1000, so nothing on screen changes. They share the
// water's model data, so they scroll with it (func_8001E65C_main), and take 4 more of the game's 128 models.

#include "patches.h"
#include "game/hmfman.h"
#include "game/object.h"
#include "game/util.h"

// The course's state: at 0x14 (s16) how many water tiles the game has placed, at 0x18 (f32) the water's scroll per frame.
extern u8* D_8010E360_cheep_cheep_chase;
// How far the water's texture has scrolled.
extern f32 D_8010E014_cheep_cheep_chase;
extern u8 D_800D6A90_main;

// The engine's src/netplay/engine_native.cpp: the shape the game plays by, the one every copy in a match agreed (the
// window's own out of one): what is shown or hidden here is game state.
f32 mp_play_aspect_ratio(void);
void func_8001E65C_main(s16 model, s32 arg1, f32 scroll, s32 arg3, s32 arg4);
void func_801093CC_cheep_cheep_chase(s16 model);
void func_80106484_cheep_cheep_chase(omObjData* object);

#define CHEEP_WATER_TILE 500.0f
#define CHEEP_WATER_EXTRA 2

// The tiles past the row's front (ahead along the course, -z) and past its back, -1 where none could be made.
static s16 cheep_water_front[CHEEP_WATER_EXTRA];
static s16 cheep_water_back[CHEEP_WATER_EXTRA];

static f32 cheep_widening(void) {
    f32 widening = mp_play_aspect_ratio() / (4.0f / 3.0f);

    return (widening > 1.0f) ? widening : 1.0f;
}

static s16* cheep_water_count(void) {
    return (s16*)(D_8010E360_cheep_cheep_chase + 0x14);
}

// Each extra tile where the game would put its next one past that end, shown as above.
static void cheep_water_extra_placed(f32 widening) {
    // The game's tile n (counting from 0) is at -250 - 500n, and it has placed `count` of them, the last four of which
    // are the row: its front tile is the last placed, its back one three before.
    f32 front = -250.0f - (f32)(*cheep_water_count() - 1) * CHEEP_WATER_TILE;
    f32 back = front + 3.0f * CHEEP_WATER_TILE;
    f32 camera = Center.z;
    s32 j;

    for (j = 0; j < CHEEP_WATER_EXTRA; j++) {
        f32 z;

        if (cheep_water_front[j] >= 0) {
            z = front - (f32)(j + 1) * CHEEP_WATER_TILE;
            Hu3DModelPosSet(cheep_water_front[j], 0.0f, 110.0f, z);
            func_8001C258_main(cheep_water_front[j], 4, (camera - 900.0f * widening <= z) ? 0 : 4);
        }
        if (cheep_water_back[j] >= 0) {
            z = back + (f32)(j + 1) * CHEEP_WATER_TILE;
            Hu3DModelPosSet(cheep_water_back[j], 0.0f, 110.0f, z);
            func_8001C258_main(cheep_water_back[j], 4, (z <= -250.0f && z < camera + 1000.0f * widening) ? 0 : 4);
        }
    }
}

// The game's, which makes the water: @recomp with its extra tiles.
RECOMP_PATCH void func_80106388_cheep_cheep_chase(omObjData* object) {
    s32 i;

    object->model[0] = func_8000B108_main(0x470003, 0x2009D);
    for (i = 1; i < 4; i++) {
        object->model[i] = Hu3DModelLink(object->model[0]);
    }
    // @recomp Made as the game makes its own copies, hidden until they are placed.
    for (i = 0; i < CHEEP_WATER_EXTRA; i++) {
        cheep_water_front[i] = Hu3DModelLink(object->model[0]);
        cheep_water_back[i] = Hu3DModelLink(object->model[0]);
        if (cheep_water_front[i] >= 0) {
            func_8001C258_main(cheep_water_front[i], 4, 4);
        }
        if (cheep_water_back[i] >= 0) {
            func_8001C258_main(cheep_water_back[i], 4, 4);
        }
    }
    func_8001C954_main(object->model[0]);
    object->trans.x = 0.0f;
    object->trans.z = -250.0f;
    object->trans.y = 110.0f;
    (*cheep_water_count())++;
    for (i = 1; i < 4; i++) {
        func_801093CC_cheep_cheep_chase(object->model[i]);
    }
    object->func = func_80106484_cheep_cheep_chase;
}

// The game's, which scrolls the water and shows, hides and moves on its tiles: @recomp with the show reach stretched,
// and the extra tiles placed.
RECOMP_PATCH void func_80106484_cheep_cheep_chase(omObjData* object) {
    f32 widening = cheep_widening();
    s32 i;

    func_8001E65C_main(object->model[0], 0, D_8010E014_cheep_cheep_chase, 0x40, 0x40);
    if ((func_80049F98_main() & 0xFFFF) + D_800D6A90_main == 0) {
        D_8010E014_cheep_cheep_chase += *(f32*)(D_8010E360_cheep_cheep_chase + 0x18);
    }
    for (i = 0; i < 4; i++) {
        HmfModel* tile = &HmfModelData[object->model[i]];

        // @recomp 900 stretched.
        if (Center.z - 900.0f * widening <= tile->pos.z) {
            func_8001C258_main(object->model[i], 4, 0);
        }
        if (Center.z + 1000.0f <= tile->pos.z) {
            func_8001C258_main(object->model[i], 4, 4);
            if (i != 0) {
                func_801093CC_cheep_cheep_chase(object->model[i]);
            } else {
                object->trans.z = (f32)(-250.0 - (f64)*cheep_water_count() * 500.0);
                (*cheep_water_count())++;
                // @recomp Where the object's place puts it after this.
                Hu3DModelPosSet(object->model[0], object->trans.x, object->trans.y, object->trans.z);
            }
            // @recomp Shown where it now is, as above.
            if (Center.z - 900.0f * widening <= tile->pos.z) {
                func_8001C258_main(object->model[i], 4, 0);
            }
        }
    }
    // @recomp
    cheep_water_extra_placed(widening);
}
