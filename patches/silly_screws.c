// Silly Screws (overlay 0x37): its wall, pipes, signs, screws and nuts shown as far to each side of a half as the half
// is drawn, for a picture wider than 4:3.
//
// Each player's half is a camera looking at a wall that runs along z, the players climbing it toward -z, which is to
// the half's right; the camera's target (CenterM's z) follows its player. Each frame the game shows a piece once it is
// within a reach ahead of that target and hides it once it is past another behind it: the checkered wall's segments
// and the platform at its end (m255_UpdateWall) and the two signs (m255_UpdateSigns) within 1050 ahead, hidden 1600
// behind; the wall's three pipes within 1500 ahead, 1700 behind; the screws (m255_UpdateScrews) within 800 ahead and
// behind; the coloured nuts that spin on them (m255_UpdateNutSpinning) within 800 ahead, 900 behind. The camera's
// opening pan hides the wall, pipes and nuts as it ends (unk04), each shown again that frame once within its reach.
// Those reaches are about as far as a 4:3 half shows: a 16:9 half, a third wider, showed black at its right edge
// where the pink wall and a pipe had been as the whistle blew, and the next screws, nuts, pipes and plates popped in
// well inside its right side as the camera scrolled on (#464). Each reach is stretched by as much as the picture is
// wider (the shape the game plays by, mp_play_aspect_ratio, as what is shown or hidden is game state, the same on
// every copy in a match), behind as well as ahead, so a piece the camera leaves stays until it is past the half's left
// side. Each function is the game's own with its reaches stretched; the nuts' spin keeps the game's, and its reaches
// are stretched after it in m255_UpdateNuts, which runs it. At 4:3 the stretch is 1 and nothing changes.

#include "patches.h"
#include "game/hmfman.h"
#include "game/object.h"

// The engine's src/netplay/engine_native.cpp: the shape the game plays by, the one every copy in a match agreed (the
// window's own out of one).
f32 mp_play_aspect_ratio(void);

typedef struct {
    s16 modelId;
    f32 startPosX;
} SillyScrewsNut;

typedef struct {
    s16 wallCount;
    s16 screwCount;
    SillyScrewsNut* nuts;
    char unk08[4];
} SillyScrewsWorld;

// The minigame's state (the decomp's MinigameData): its two players' worlds, and unk04, set as the camera's opening
// pan ends.
typedef struct {
    SillyScrewsWorld* worlds;
    s8 unk04;
} SillyScrewsGame;

extern SillyScrewsGame* m255_minigame_FFFFFFFF;

void m255_SetWall(s16 modelId, s16 worldId);
void m255_SetScrew(s16 modelId, s16 worldId);
void m255_UpdateFuncGroup(s8 groupId);
void m255_SyncWithModel(omObjData* object);

#define SILLY_SCREWS_SIGNS 2
#define SILLY_SCREWS_SCREWS 6
#define SILLY_SCREWS_NUTS 6
// The nuts' function group of the first player's world (the decomp's FGRP_NUTS_1).
#define SILLY_SCREWS_NUTS_GROUP 2

// How many times wider than 4:3 the game plays.
static f32 silly_screws_stretch(void) {
    f32 aspect = mp_play_aspect_ratio();

    return (aspect > 4.0f / 3.0f) ? aspect / (4.0f / 3.0f) : 1.0f;
}

// The game's, which shows and hides the wall's segments, its end and its pipes: @recomp with its reaches stretched.
RECOMP_PATCH void m255_UpdateWall(omObjData* object) {
    f32 stretch = silly_screws_stretch();
    s16 i;

    if (m255_minigame_FFFFFFFF->unk04 != 0) {
        for (i = 0; i < 8; i++) {
            func_8001C258_main(object->model[i], 4, 4);
        }
    }
    for (i = 0; i < 8; i++) {
        HmfModel* model = &HmfModelData[object->model[i]];

        if (i < 5) {
            if (CenterM[object->work[0]].z - 1050.0f * stretch < model->pos.z) {
                func_8001C258_main(object->model[i], 4, 0);
            }
            if (CenterM[object->work[0]].z + 1600.0f * stretch < model->pos.z) {
                func_8001C258_main(object->model[i], 4, 4);
                if (i != 4) {
                    m255_SetWall(object->model[i], object->work[0]);
                }
            }
        } else {
            if (CenterM[object->work[0]].z - 1500.0f * stretch < model->pos.z) {
                func_8001C258_main(object->model[i], 4, 0);
            }
            if (CenterM[object->work[0]].z + 1700.0f * stretch < model->pos.z) {
                func_8001C258_main(object->model[i], 4, 4);
            }
        }
    }
    m255_SyncWithModel(object);
}

// The game's, which shows and hides the signs: @recomp with its reaches stretched.
RECOMP_PATCH void m255_UpdateSigns(omObjData* object) {
    f32 stretch = silly_screws_stretch();
    s16 i;

    for (i = 0; i < SILLY_SCREWS_SIGNS; i++) {
        HmfModel* model = &HmfModelData[object->model[i]];

        if (CenterM[object->work[0]].z - 1050.0f * stretch < model->pos.z) {
            func_8001C258_main(object->model[i], 4, 0);
        }
        if (CenterM[object->work[0]].z + 1600.0f * stretch < model->pos.z) {
            func_8001C258_main(object->model[i], 4, 4);
            if (i != 4) {
                m255_SetWall(object->model[i], object->work[0]);
            }
        }
    }
    m255_SyncWithModel(object);
}

// The game's, which shows and hides the screws: @recomp with its reaches stretched.
RECOMP_PATCH void m255_UpdateScrews(omObjData* object) {
    f32 stretch = silly_screws_stretch();
    s16 i;

    for (i = 0; i < SILLY_SCREWS_SCREWS; i++) {
        HmfModel* model = &HmfModelData[object->model[i]];

        if (CenterM[object->work[0]].z - 800.0f * stretch < model->pos.z) {
            func_8001C258_main(object->model[i], 4, 0);
        }
        if (CenterM[object->work[0]].z + 800.0f * stretch < model->pos.z) {
            func_8001C258_main(object->model[i], 4, 4);
            if (i != 6) {
                m255_SetScrew(object->model[i], object->work[0]);
            }
        }
    }
    m255_SyncWithModel(object);
}

// The game's, which runs the nuts' spin (m255_UpdateNutSpinning, its reaches 800 ahead and 900 behind): @recomp with
// those reaches stretched after it, each nut shown or hidden as the spin would with them. The camera's target only
// moves on (-z) while the nuts are shown, so a nut past the stretched reach behind is one the spin hid too.
RECOMP_PATCH void m255_UpdateNuts(omObjData* object) {
    f32 stretch = silly_screws_stretch();
    s16 i;

    if (m255_minigame_FFFFFFFF->unk04 != 0) {
        for (i = 0; i < SILLY_SCREWS_NUTS; i++) {
            func_8001C258_main(object->model[i], 4, 4);
        }
    }
    m255_UpdateFuncGroup(SILLY_SCREWS_NUTS_GROUP + object->work[0]);
    if (stretch > 1.0f) {
        for (i = 0; i < SILLY_SCREWS_NUTS; i++) {
            HmfModel* model = &HmfModelData[object->model[i]];

            if (CenterM[object->work[0]].z - 800.0f * stretch < model->pos.z) {
                func_8001C258_main(object->model[i], 4, 0);
            }
            if (CenterM[object->work[0]].z + 900.0f * stretch < model->pos.z) {
                func_8001C258_main(object->model[i], 4, 4);
            }
        }
    }
    m255_SyncWithModel(object);
}
