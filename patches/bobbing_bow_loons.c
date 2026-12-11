// Bobbing Bow-loons (overlay 0x3D): its clouds past each end of the pair the game keeps, for a picture wider than 16:9.
//
// In front of the brick wall (which us.toml's func_8004BCE4_main hook repeats out to a wide window's sides) the clouds
// drift left in four layers (data files 0x5E0001, 0x5E0002, 0x5E0013 and 0x5E0014, made by
// func_801065C8_bobbing_bow_loons). Each layer is one model and a Hu3DModelLink copy of it, 1000 apart along x, and
// each frame (func_801068B0_bobbing_bow_loons) the game places them, moves them 3 or 1 to the left, and moves one that
// has reached -1000 on by 2000, to the pair's right end. So a layer only ever reaches 500 past the middle to each side
// for sure, about what a 16:9 picture shows: in a wider window the clouds ended in a hard edge short of its left or
// right side, with the bare wall past it. Each layer gets two more copies, against each end of the pair: one 2000 to the
// right of the game's copy left of the middle, one 2000 to the left of its copy right of it, so the four run on
// unbroken, 1000 apart, and reach 1500 past the middle to each side, about a 5.3:1 picture. A copy the game moves on
// takes the place of the extra that was there, so nothing jumps. The extras lie beyond what a 16:9 picture shows, so at
// 4:3 and 16:9 nothing on screen changes. They share their layer's model data, and take 8 more of the game's 128 models.

#include "patches.h"
#include "mallocblock.h"
#include "game/hmfman.h"
#include "game/object.h"
#include "game/util.h"

extern omObjData* D_80109B28_bobbing_bow_loons;

void func_801068B0_bobbing_bow_loons(omObjData* object);

#define BOW_LOONS_CLOUDS 8

// Each of the game's copies' extra, -1 where none could be made.
static s16 bow_loons_cloud_extra[BOW_LOONS_CLOUDS];

// Each extra placed against the end of the pair its copy is at, as above.
static void bow_loons_cloud_extras_placed(const f32* x, const f32* y, const f32* z) {
    s32 i;

    for (i = 0; i < BOW_LOONS_CLOUDS; i++) {
        if (bow_loons_cloud_extra[i] >= 0) {
            Hu3DModelPosSet(bow_loons_cloud_extra[i], (x[i] > 0.0f) ? x[i] - 2000.0f : x[i] + 2000.0f, y[i], z[i]);
        }
    }
}

// The game's, which makes the clouds: @recomp with their extras.
RECOMP_PATCH void func_801065C8_bobbing_bow_loons(void) {
    s32 files[2] = { 0x5E0013, 0x5E0014 };
    s32 attributes[2] = { 0xAC9, 0x2C9 };
    u8 alphas[2] = { 0x40, 0xB3 };
    omObjData* object;
    f32* clouds;
    s32 i;

    object = omAddObj(0xFF, BOW_LOONS_CLOUDS, 0, -1, func_801068B0_bobbing_bow_loons);
    D_80109B28_bobbing_bow_loons = object;
    clouds = HuMemAllocTag(0x60, 0x7918);
    object->data = clouds;
    // x, y and z of each copy.
    clouds[0] = 0.0f;
    clouds[1] = 1000.0f;
    clouds[2] = 0.0f;
    clouds[3] = 1000.0f;
    clouds[4] = 50.0f;
    clouds[5] = -950.0f;
    clouds[6] = 50.0f;
    clouds[7] = -950.0f;
    for (i = 0; i < BOW_LOONS_CLOUDS; i++) {
        clouds[8 + i] = -400.0f;
    }
    clouds[16] = 16.0f;
    clouds[17] = 16.0f;
    clouds[18] = 2.0f;
    clouds[19] = 2.0f;
    clouds[20] = 18.0f;
    clouds[21] = 18.0f;
    clouds[22] = 0.0f;
    clouds[23] = 0.0f;

    object->model[0] = func_8000B108_main(0x5E0001, 0x1699);
    object->model[1] = Hu3DModelLink(object->model[0]);
    object->model[2] = func_8000B108_main(0x5E0002, 0x699);
    object->model[3] = Hu3DModelLink(object->model[2]);
    for (i = 0; i < 2; i++) {
        s16 model = func_8000B108_main(files[i], attributes[i]);

        object->model[4 + i * 2] = model;
        func_8001C2FC_main(model, 0x20000, 0x20000);
        func_8001C954_main(model);
        func_8001FA68_main(model);
        func_8001F9E4_main(model, alphas[i]);
        func_8001C448_main(model);
        func_8001C514_main(model);
        object->model[5 + i * 2] = Hu3DModelLink(model);
    }
    // @recomp Made as the game makes its own copies.
    for (i = 0; i < BOW_LOONS_CLOUDS; i++) {
        bow_loons_cloud_extra[i] = Hu3DModelLink(object->model[i & ~1]);
    }

    omSetTra(object, clouds[0], clouds[8], clouds[16]);
    for (i = 1; i < BOW_LOONS_CLOUDS; i++) {
        Hu3DModelPosSet(object->model[i], clouds[i], clouds[8 + i], clouds[16 + i]);
    }
    // @recomp
    bow_loons_cloud_extras_placed(&clouds[0], &clouds[8], &clouds[16]);
}

// The game's, which places and moves the clouds: @recomp with the extras placed where their copies are drawn.
RECOMP_PATCH void func_801068B0_bobbing_bow_loons(omObjData* object) {
    static const f32 speeds[BOW_LOONS_CLOUDS] = { -3.0f, -3.0f, -1.0f, -1.0f, -3.0f, -3.0f, -1.0f, -1.0f };
    f32* clouds = object->data;
    s32 i;

    for (i = 0; i < BOW_LOONS_CLOUDS; i++) {
        if (i == 0) {
            omSetTra(object, clouds[0], clouds[8], clouds[16]);
        } else {
            Hu3DModelPosSet(object->model[i], clouds[i], clouds[8 + i], clouds[16 + i]);
        }
    }
    // @recomp
    bow_loons_cloud_extras_placed(&clouds[0], &clouds[8], &clouds[16]);
    for (i = 0; i < BOW_LOONS_CLOUDS; i++) {
        clouds[i] += speeds[i];
    }
    for (i = 0; i < BOW_LOONS_CLOUDS; i++) {
        if (clouds[i] <= -1000.0f) {
            clouds[i] += 2000.0f;
        }
    }
}
