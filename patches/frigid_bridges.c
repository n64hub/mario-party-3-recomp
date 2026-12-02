// Frigid Bridges (overlay 0x24): its water past each end, for a picture wider than 4:3.
//
// Each player's quarter has a course of its own and a water plane of its own, the second shown only to that quarter's
// camera (func_801061C4_fridged_bridges, below). The water ends a little past what a 4:3 quarter shows, so with the
// quarters widened to a wide window's sides (patches/widescreen.c, split_scenes) black wedges showed past its ends at
// each quarter's outer corners, most in play with the camera pulled back. Each water plane gets a copy against each of
// its ends, placed where it is plus or minus its width (its vertices' x from end to end, times its x scale) and shown
// to the same camera. The copies share its model data (Hu3DModelLink), and the game scrolls the water's texture each
// frame by rewriting that data's vertices (func_801062F8_fridged_bridges), so they ripple with it. A copy lies beyond
// what a 4:3 quarter shows, so at 4:3 nothing on screen changes. They take 8 more of the game's 128 models.

#include "patches.h"
#include "game/hmfman.h"
#include "game/util.h"

// The quarters' courses and water planes (data files), and the camera each is shown to.
extern s32 D_8010CF54_fridged_bridges[4];
extern s32 D_8010CF64_fridged_bridges[4];
extern s16 D_8010CF48_fridged_bridges[4];
// The water's texture scroll: what func_800335BC_main sets up per quarter, and how far it has scrolled.
extern u8 D_8010D2B8_fridged_bridges[];
extern u8 D_8010D368_fridged_bridges[];
extern f32 D_8010D378_fridged_bridges[];
extern f32 D_8010D37C_fridged_bridges[];

void func_800335BC_main(void* arg0, void* arg1);
void func_8010B164_fridged_bridges(void);
void func_801062F8_fridged_bridges(omObjData* object);

// The width of a model's vertices from end to end in x, in its own units. Its data's vertices are at HmfData's unk40,
// their count the u16 at 0x18: what func_8001E888_main, the scroll, copies them by each frame.
static f32 frigid_width(s16 model) {
    HmfData* hmf = HmfModelData[model].hmf;
    Vtx* vertices;
    s32 count;
    s32 lo = 0x7FFF;
    s32 hi = -0x8000;
    s32 v;

    if (hmf == NULL || hmf->unk40 == NULL) {
        return 0.0f;
    }
    vertices = (Vtx*)hmf->unk40;
    count = *(u16*)((u8*)hmf + 0x18);
    for (v = 0; v < count; v++) {
        s32 x = vertices[v].v.ob[0];
        lo = (x < lo) ? x : lo;
        hi = (x > hi) ? x : hi;
    }
    return (hi > lo) ? (f32)(hi - lo) : 0.0f;
}

// A copy of the water plane `model` against each of its ends, shown to `camera` as it is. The water stays where it is
// made (the frame's function, func_801062F8_fridged_bridges, only scrolls it), so the copies are placed once.
static void frigid_water_copied(s16 model, s16 camera) {
    HmfModel* own = &HmfModelData[model];
    f32 width = frigid_width(model);
    s32 side;

    if (width <= 0.0f) {
        return;
    }
    for (side = 0; side < 2; side++) {
        s16 copy = Hu3DModelLink(model);
        HmfModel* it;

        if (copy < 0) {
            return;
        }
        it = &HmfModelData[copy];
        func_8001C8A8_main(copy, camera);
        it->pos.x = own->pos.x + ((side == 0) ? -1.0f : 1.0f) * width * own->scale.x;
        it->pos.y = own->pos.y;
        it->pos.z = own->pos.z;
        it->rot = own->rot;
        it->scale = own->scale;
    }
}

// The game's, which makes each quarter's course and water: @recomp with the water's copies (frigid_water_copied).
RECOMP_PATCH void func_801061C4_fridged_bridges(omObjData* object) {
    s32 i;

    for (i = 0; i < 4; i++) {
        object->model[i] = func_8000B108_main(D_8010CF54_fridged_bridges[i], 0x699);
        object->model[4 + i] = func_8000B108_main(D_8010CF64_fridged_bridges[i], 0x689);
        func_8001C8A8_main(object->model[i], D_8010CF48_fridged_bridges[i]);
        func_8001C8A8_main(object->model[4 + i], D_8010CF48_fridged_bridges[i]);
        D_8010D378_fridged_bridges[i * 2] = 0.0f;
        D_8010D37C_fridged_bridges[i * 2] = 0.0f;
        func_800335BC_main(D_8010D2B8_fridged_bridges, D_8010D368_fridged_bridges + i * 4);
        func_8001C954_main(object->model[4 + i]);
    }
    func_8010B164_fridged_bridges();
    // @recomp The water past each end of each quarter's, placed once the course is set up.
    for (i = 0; i < 4; i++) {
        frigid_water_copied(object->model[4 + i], D_8010CF48_fridged_bridges[i]);
    }
    object->func = func_801062F8_fridged_bridges;
}
