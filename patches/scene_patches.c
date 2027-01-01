// What goes on past the sides of a minigame's painted picture held at its own 4:3 size (widescreen.c's held_scenes) in a
// wider window: blocks of the picture itself, as they are, never stretched and never turned over, drawn again side by
// side out to the window's (the engine's recomp_hud_scene_patches). Each block was picked from the part of the picture
// that has nothing of the arena in it, and where its edges meet the picture's, its own next copy's and the block's
// above it with the least step in color.

#include "patches.h"

// The engine's ScenePatch (lib/mario-party-engine/src/hud.cpp): how many rows its picture has, then a block of that
// picture, its left, top, width and height in pixels of the 4:3 screen, the left and top it is drawn again at, and how
// far on each next copy is, negative to the left, until the window's side.
typedef struct {
    f32 rows, x, y, w, h, to_x, to_y, step;
} ScenePatch;

typedef struct {
    u8 overlay;
    const ScenePatch* patches;
    s32 count;
} PatchedScene;

#define PATCHES(table) table, sizeof(table) / sizeof(table[0])

void recomp_hud_scene_patches(const ScenePatch* patches, s32 count, Gfx* lists, s32 commands);

// All Fired Up (0x29): the pit's wall darkens to near black before the picture's sides, past the three bolted panels, so
// the dark wall in its lower corners, which has no panel or seam in it, goes on from there: the picture's own shadow is
// what the wall fades into. The rail drawn over the players (120 rows) has nothing at its sides.
static const ScenePatch all_fired_up_sides[] = {
    { 240, 288, 192, 32, 48, 320, 0, 32 },
    { 240, 0, 192, 32, 48, -32, 0, -32 },
    { 240, 288, 192, 32, 48, 320, 48, 32 },
    { 240, 0, 192, 32, 48, -32, 48, -32 },
    { 240, 288, 192, 32, 48, 320, 96, 32 },
    { 240, 0, 192, 32, 48, -32, 96, -32 },
    { 240, 288, 192, 32, 48, 320, 144, 32 },
    { 240, 0, 192, 32, 48, -32, 144, -32 },
    { 240, 288, 192, 32, 48, 320, 192, 32 },
    { 240, 0, 192, 32, 48, -32, 192, -32 },
};

// Storm Chasers (0x2F): the canyon's wall and the brush at its foot from between the cacti, then the sand around the
// fence, a row of blocks for each height, as the sand lightens toward the front. The fence's front, drawn over the
// players in rows of its own (106), has nothing at its sides.
static const ScenePatch storm_chasers_sides[] = {
    { 240, 175, 0, 16, 24, 320, 0, 160 },
    { 240, 32, 0, 112, 24, 336, 0, 160 },
    { 240, 143, 0, 32, 24, 448, 0, 160 },
    { 240, 237, 0, 64, 24, -64, 0, -176 },
    { 240, 48, 0, 80, 24, -144, 0, -176 },
    { 240, 16, 0, 32, 24, -176, 0, -176 },
    { 240, 8, 24, 24, 36, 320, 24, 56 },
    { 240, 291, 24, 16, 36, 344, 24, 56 },
    { 240, 303, 24, 16, 36, 360, 24, 56 },
    { 240, 295, 24, 20, 36, -20, 24, -52 },
    { 240, 16, 24, 16, 36, -36, 24, -52 },
    { 240, 1, 24, 16, 36, -52, 24, -52 },
    { 240, 186, 220, 64, 12, 320, 60, 176 },
    { 240, 77, 220, 48, 12, 384, 60, 176 },
    { 240, 124, 220, 64, 12, 432, 60, 176 },
    { 240, 178, 220, 48, 12, -48, 60, -144 },
    { 240, 130, 220, 48, 12, -96, 60, -144 },
    { 240, 82, 220, 48, 12, -144, 60, -144 },
    { 240, 26, 228, 48, 12, 320, 72, 144 },
    { 240, 74, 228, 48, 12, 368, 72, 144 },
    { 240, 122, 228, 48, 12, 416, 72, 144 },
    { 240, 122, 228, 48, 12, -48, 72, -112 },
    { 240, 170, 228, 64, 12, -112, 72, -112 },
    { 240, 169, 228, 64, 12, 320, 84, 208 },
    { 240, 17, 228, 80, 12, 384, 84, 208 },
    { 240, 97, 228, 64, 12, 464, 84, 208 },
    { 240, 85, 228, 80, 12, -80, 84, -208 },
    { 240, 21, 228, 64, 12, -144, 84, -208 },
    { 240, 166, 228, 64, 12, -208, 84, -208 },
    { 240, 17, 228, 48, 12, 320, 96, 208 },
    { 240, 65, 228, 48, 12, 368, 96, 208 },
    { 240, 113, 228, 112, 12, 416, 96, 208 },
    { 240, 105, 228, 64, 12, -64, 96, -128 },
    { 240, 169, 228, 64, 12, -128, 96, -128 },
    { 240, 68, 228, 48, 12, 320, 108, 160 },
    { 240, 116, 228, 64, 12, 368, 108, 160 },
    { 240, 180, 228, 48, 12, 432, 108, 160 },
    { 240, 182, 220, 48, 12, -48, 108, -176 },
    { 240, 136, 220, 48, 12, -96, 108, -176 },
    { 240, 37, 228, 80, 12, -176, 108, -176 },
    { 240, 135, 228, 48, 12, 320, 120, 208 },
    { 240, 183, 228, 48, 12, 368, 120, 208 },
    { 240, 23, 228, 112, 12, 416, 120, 208 },
    { 240, 82, 228, 48, 12, -48, 120, -144 },
    { 240, 34, 228, 48, 12, -96, 120, -144 },
    { 240, 130, 228, 48, 12, -144, 120, -144 },
    { 240, 139, 220, 64, 12, 320, 132, 160 },
    { 240, 27, 228, 48, 12, 384, 132, 160 },
    { 240, 91, 220, 48, 12, 432, 132, 160 },
    { 240, 109, 228, 64, 12, -64, 132, -160 },
    { 240, 62, 228, 48, 12, -112, 132, -160 },
    { 240, 14, 228, 48, 12, -160, 132, -160 },
    { 240, 185, 220, 64, 12, 320, 144, 176 },
    { 240, 77, 220, 64, 12, 384, 144, 176 },
    { 240, 141, 220, 48, 12, 448, 144, 176 },
    { 240, 31, 228, 64, 12, -64, 144, -144 },
    { 240, 94, 228, 80, 12, -144, 144, -144 },
    { 240, 62, 228, 48, 12, 320, 156, 160 },
    { 240, 168, 228, 64, 12, 368, 156, 160 },
    { 240, 14, 228, 48, 12, 432, 156, 160 },
    { 240, 30, 228, 64, 12, -64, 156, -144 },
    { 240, 94, 228, 80, 12, -144, 156, -144 },
    { 240, 54, 228, 48, 12, 320, 168, 176 },
    { 240, 102, 228, 80, 12, 368, 168, 176 },
    { 240, 182, 228, 48, 12, 448, 168, 176 },
    { 240, 52, 228, 80, 12, -80, 168, -176 },
    { 240, 182, 228, 48, 12, -128, 168, -176 },
    { 240, 134, 228, 48, 12, -176, 168, -176 },
    { 240, 151, 228, 48, 12, 320, 180, 160 },
    { 240, 39, 228, 64, 12, 368, 180, 160 },
    { 240, 103, 228, 48, 12, 432, 180, 160 },
    { 240, 61, 228, 64, 12, -64, 180, -160 },
    { 240, 13, 228, 48, 12, -112, 180, -160 },
    { 240, 125, 228, 48, 12, -160, 180, -160 },
    { 240, 129, 222, 64, 12, 320, 192, 112 },
    { 240, 81, 222, 48, 12, 384, 192, 112 },
    { 240, 89, 224, 64, 12, -64, 192, -192 },
    { 240, 15, 228, 48, 12, -112, 192, -192 },
    { 240, 152, 224, 80, 12, -192, 192, -192 },
    { 240, 96, 220, 48, 12, 320, 204, 160 },
    { 240, 144, 220, 64, 12, 368, 204, 160 },
    { 240, 30, 228, 48, 12, 432, 204, 160 },
    { 240, 142, 222, 64, 12, -64, 204, -160 },
    { 240, 82, 228, 48, 12, -112, 204, -160 },
    { 240, 35, 228, 48, 12, -160, 204, -160 },
    { 240, 33, 228, 48, 12, 320, 216, 144 },
    { 240, 81, 228, 48, 12, 368, 216, 144 },
    { 240, 129, 228, 48, 12, 416, 216, 144 },
    { 240, 32, 228, 48, 12, -48, 216, -144 },
    { 240, 128, 222, 48, 12, -96, 216, -144 },
    { 240, 80, 222, 48, 12, -144, 216, -144 },
    { 240, 88, 220, 48, 12, 320, 228, 160 },
    { 240, 136, 220, 64, 12, 368, 228, 160 },
    { 240, 26, 228, 48, 12, 432, 228, 160 },
    { 240, 157, 228, 48, 12, -48, 228, -176 },
    { 240, 92, 228, 48, 12, -96, 228, -176 },
    { 240, 12, 228, 80, 12, -176, 228, -176 },
};

static const PatchedScene patched_scenes[] = {
    { 0x29, PATCHES(all_fired_up_sides) },
    { 0x2F, PATCHES(storm_chasers_sides) },
};

// The engine's eight lists (PATCH_LISTS) the copies are drawn from, one for each picture in turn, with three commands a
// copy and one more for each of the picture's rectangles: a piece that doesn't fit isn't drawn, so there are as many as
// the scene with the most takes at 32:9, and some over.
#define PATCH_COMMANDS 14336

static Gfx patch_lists[8][PATCH_COMMANDS];

// widescreen_overlay, after recomp_hud_scene_zoom, for a scene held whole at 4:3 (held_scenes).
void scene_patches_overlay(s32 overlay) {
    u32 i;

    for (i = 0; i < sizeof(patched_scenes) / sizeof(patched_scenes[0]); i++) {
        if (patched_scenes[i].overlay == overlay) {
            recomp_hud_scene_patches(patched_scenes[i].patches, patched_scenes[i].count, &patch_lists[0][0],
                                     PATCH_COMMANDS);
        }
    }
}
