// Coconut Conk (overlay 0x02): its ocean past each end, for a picture wider than 4:3, and its sky's outermost columns.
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
//
// The sky, the sea and the bushes behind the stage are one picture the size of the screen (data file 0x23000E, which
// func_80105D98_coconut_conk draws as rectangles a few rows high, from the sprite data D_8010B1C4_coconut_conk keeps).
// At the horizon, the screen's rows 128 to 133, it has a flat blue (about 4a8cf7) in its first and last columns of
// texels where the rest of the row is the white haze or the deep blue sea. A TV's overscan hid those columns; the window shows them,
// so a small block of that blue stood at the screen's sides just above the horizon, at 4:3 as wider (stretched with
// the picture to the window's edges: 6 pixels wide at 1920x1013). Each row of the picture gets its second texel in its
// first column and its last but one in its last (conk_sky_edges), once it is loaded, before it is first drawn.

#include "patches.h"
#include "game/hmfman.h"
#include "game/util.h"
#include "game/esprite.h"
#include "game/sprite.h"

// The ocean's texture scroll: what func_800335BC_main sets up, and how far it has scrolled.
extern u8 D_8010B0E4_coconut_conk[];
extern u8 D_8010B1E2_coconut_conk[];
extern f32 D_8010B418_coconut_conk;

void func_800335BC_main(void* arg0, void* arg1);
void func_801062D4_coconut_conk(omObjData* object);

// A sprite, its sprite slot and where it is drawn, and the picture behind the stage: what func_801060C8_coconut_conk
// sets.
extern s16 D_8010B2B4_coconut_conk;
extern u16 D_8010B2B6_coconut_conk;
extern f32 D_8010B2B8_coconut_conk;
extern f32 D_8010B2BC_coconut_conk;
extern HuSprite_Unk84_Struct* D_8010B1C4_coconut_conk;

void func_8000BC48_main(u16 arg0, u16 arg1);
void func_80105D98_coconut_conk(Gfx** gfx, s32 arg1, s32 arg2);
void func_801060C0_coconut_conk(omObjData* object);

// The texel at `x` of a row of `bits` a texel.
static u32 conk_texel(u8* row, s32 x, s32 bits) {
    switch (bits) {
        case 4:
            return (x & 1) ? (row[x >> 1] & 0xF) : (row[x >> 1] >> 4);
        case 8:
            return row[x];
        case 16:
            return ((u16*)row)[x];
        default:
            return ((u32*)row)[x];
    }
}

// The texel at `x` of a row of `bits` a texel set to `value`.
static void conk_texel_set(u8* row, s32 x, s32 bits, u32 value) {
    switch (bits) {
        case 4:
            row[x >> 1] = (x & 1) ? ((row[x >> 1] & 0xF0) | (value & 0xF)) : ((row[x >> 1] & 0x0F) | (value << 4));
            break;
        case 8:
            row[x] = value;
            break;
        case 16:
            ((u16*)row)[x] = value;
            break;
        default:
            ((u32*)row)[x] = value;
            break;
    }
}

// The picture `desc`'s images, each row's first texel its second's and its last its last but one's.
static void conk_sky_edges(HuSprite_Unk84_Struct* desc) {
    s32 bits;
    s32 i;

    if (desc == NULL || desc->unk00 == NULL) {
        return;
    }
    bits = desc->unk18 & 0x7FFF;
    if (bits != 4 && bits != 8 && bits != 16 && bits != 32) {
        return;
    }
    for (i = 0; i < desc->unk10; i++) {
        HuSprite_Unk84_Unk00_Struct* image = &desc->unk00[i];
        s32 width = image->unk04;
        s32 y;

        if (image->unk00 == NULL || width < 3) {
            continue;
        }
        for (y = 0; y < image->unk06; y++) {
            u8* row = (u8*)image->unk00 + y * width * bits / 8;

            conk_texel_set(row, 0, bits, conk_texel(row, 1, bits));
            conk_texel_set(row, width - 1, bits, conk_texel(row, width - 2, bits));
        }
    }
}

// The game's, which makes a sprite, the picture behind the stage and the display list that draws it: @recomp with the
// picture's outermost columns as their neighbours (conk_sky_edges).
RECOMP_PATCH void func_801060C8_coconut_conk(omObjData* object) {
    D_8010B2B4_coconut_conk = func_8000B838_main(0x23000D);
    D_8010B2B6_coconut_conk = InitEspriteSlot(D_8010B2B4_coconut_conk, 0, 0);
    func_8000BC48_main(D_8010B2B6_coconut_conk, 0x4000);
    D_8010B2B8_coconut_conk = 160.0f;
    D_8010B2BC_coconut_conk = 67.0f;
    func_8000BBD4_main(D_8010B2B6_coconut_conk, 160, 67);
    D_8010B1C4_coconut_conk = func_80055194_main(func_8000B838_main(0x23000E));
    // @recomp Before the picture is first drawn.
    conk_sky_edges(D_8010B1C4_coconut_conk);
    func_8001C8A8_main(func_8001AC8C_main(0, func_80105D98_coconut_conk, 2), 1);
    object->func = func_801060C0_coconut_conk;
}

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
