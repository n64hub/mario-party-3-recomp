// Coconut Conk (overlay 0x02): its ocean past each end, for a picture wider than 4:3.
//
// The ocean is a flat plane of its own behind the stage (data file 0x230004), its vertices' x from -1825 to 1825. At
// its far edge, by the horizon, that is just what a 4:3 picture shows, so in a wider window the sky backdrop showed in
// a wedge past each end, between the ocean and the outer bushes. The plane gets a copy against each of its ends, placed
// where it is plus or minus its width (its vertices' x from end to end, times its x scale) and shown to the same
// camera. The plane's ends match in shade and in texture (s 0 at one, 2048 at the other), so a copy carries on from it
// without a join. The copies share its model data (Hu3DModelLink), and the game scrolls the ocean's texture each frame
// by rewriting that data's vertices (func_801062D4_coconut_conk), so they move with it. A copy lies beyond what a 4:3
// picture shows, so at 4:3 nothing on screen changes; the next copy of the plane's bright middle shows only past about
// 2.4:1. They take 2 more of the game's 128 models.

#include "patches.h"
#include "game/hmfman.h"
#include "game/util.h"

// The ocean's texture scroll: what func_800335BC_main sets up, and how far it has scrolled.
extern u8 D_8010B0E4_coconut_conk[];
extern u8 D_8010B1E2_coconut_conk[];
extern f32 D_8010B418_coconut_conk;

void func_800335BC_main(void* arg0, void* arg1);
void func_801062D4_coconut_conk(omObjData* object);

// The width of a model's vertices from end to end in x, in its own units. Its data's vertices are at HmfData's unk40,
// their count the u16 at 0x18: what func_8001E888_main, the scroll, copies them by each frame.
static f32 conk_width(s16 model) {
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

// A copy of the ocean `model` against each of its ends, shown to `camera` as it is. The ocean stays where it is made
// (the frame's function only scrolls it), so the copies are placed once.
static void conk_ocean_copied(s16 model, s16 camera) {
    HmfModel* own = &HmfModelData[model];
    f32 width = conk_width(model);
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

// The game's, which makes the ocean: @recomp with its copies (conk_ocean_copied).
RECOMP_PATCH void func_80106394_coconut_conk(omObjData* object) {
    object->model[0] = func_8000B108_main(0x230004, 0x289);
    func_8001C954_main(object->model[0]);
    func_800335BC_main(D_8010B0E4_coconut_conk, D_8010B1E2_coconut_conk);
    D_8010B418_coconut_conk = 0.0f;
    object->trans.x = 0.0f;
    object->trans.y = 0.0f;
    object->trans.z = 0.0f;
    func_8001C8A8_main(object->model[0], 1);
    // @recomp The ocean past each end, placed once it is set up.
    conk_ocean_copied(object->model[0], 1);
    object->func = func_801062D4_coconut_conk;
}
