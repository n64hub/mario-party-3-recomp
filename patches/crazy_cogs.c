// Crazy Cogs' floor (overlay 0x05) out to a wide window's sides.
//
// The minigame's floor is one picture of the 4:3 screen (file 0x260000's first, drawn by a sprite 320 by 240), its cogs,
// screws and planks 3D on top. Zoomed together to fill a wide window, as it was, the top screw, the blue cog and the
// lowest screws were cut (Mario Party Trinity #1029). Held at 4:3's size instead (widescreen.c's held_scenes), the 3D
// goes on past 4:3 and the floor must too: crazy_cogs_floor.h works out a floor as wide as a 32:9 window from the game's
// own picture, in tiles of FLOOR_TILE_W by FLOOR_H, and here they are made into sprites that take the floor's place.
//
// The sprites are game state, and a match's PCs keep it alike with windows of different shapes, so all of them are made
// in any window and never change: what differs is their pixels, which are in the patches' memory. In a window wider than
// 4:3 they are the wide floor for its shape (the dark corners are the window's), worked out again when the shape
// changes; in one that shows the scene at 4:3 (or with 2D Backgrounds at Original) they are the game's picture as it is.

#include "patches.h"
#include "game/sprite.h"
#include "game/esprite.h"
#include "crazy_cogs_floor.h"

f32 mp_aspect_ratio(void);
s32 recomp_bg_zoom_2d(void);

void func_8000BC48_main(u16 sprite, u16 attr);

// The game's pictures: a slot each, NULL for a free one, and how many are taken.
#define PICTURES 256
extern HuSprite_Unk84_Struct* D_800C9530_main[PICTURES];
extern u16 D_800CC3E6_main;

// The game's floor sprite's attribute (func_80106270_crazy_cogs).
#define FLOOR_ATTR 0x5000
#define FLOOR_BITS 32

// The shape the tiles are the game's own picture for.
#define SHAPE_GAME (4.0f / 3.0f)

static u32 tile_texels[FLOOR_TILES][FLOOR_H * FLOOR_TILE_W] __attribute__((aligned(8)));
static HuSprite_Unk84_Unk00_Struct tile_images[FLOOR_TILES];
static HuSprite_Unk84_Struct tile_pictures[FLOOR_TILES];
static HuSprite_Unk84_Struct* game_floor;
// The window's shape the tiles are worked out for, and the one asked for the frame before.
static f32 floor_shape;
static f32 last_shape;

static f32 wanted_shape(void) {
    f32 aspect = mp_aspect_ratio();

    return (recomp_bg_zoom_2d() && (aspect > SHAPE_GAME + 0.01f)) ? aspect : SHAPE_GAME;
}

// The game's picture as it is, in the tiles it covers.
static void game_tile(u32* to, s32 left, const u8* texels, const u16* palette) {
    s32 x, y;

    for (y = 0; y < FLOOR_H; y++) {
        for (x = 0; x < FLOOR_TILE_W; x++) {
            u16 colour = palette[texels[y * FLOOR_W + left + x]];
            u32 red = (colour >> 11) & 31;
            u32 green = (colour >> 6) & 31;
            u32 blue = (colour >> 1) & 31;

            *to++ = (((red << 3) | (red >> 2)) << 24) | (((green << 3) | (green >> 2)) << 16) |
                    (((blue << 3) | (blue >> 2)) << 8) | 0xFF;
        }
    }
}

// Works out the tiles a window of this shape shows.
static void make_tiles(f32 shape) {
    const u8* texels = game_floor->unk00[0].unk00;
    const u16* palette = game_floor->unk0C;
    f32 half = shape * (FLOOR_H / 2);
    s32 i;

    for (i = 0; i < FLOOR_TILES; i++) {
        s32 left = (i - FLOOR_LEFT) * FLOOR_TILE_W;

        if (shape == SHAPE_GAME) {
            if ((left >= 0) && (left < FLOOR_W)) {
                game_tile(tile_texels[i], left, texels, palette);
            }
        } else if ((left < FLOOR_W / 2 + half) && (left + FLOOR_TILE_W > FLOOR_W / 2 - half)) {
            floor_tile(tile_texels[i], left, texels, palette, half);
        }
    }
    floor_shape = shape;
}

// The first free slot of the game's pictures, as func_80055810_main finds one, given to a picture.
static s32 add_picture(HuSprite_Unk84_Struct* picture) {
    s32 i;

    for (i = 0; i < PICTURES; i++) {
        if (D_800C9530_main[i] == NULL) {
            D_800C9530_main[i] = picture;
            D_800CC3E6_main++;
            return i;
        }
    }
    return -1;
}

// us.toml's hook, once the game has made its floor: its picture and its sprite. The tiles are freed with the scene's
// other sprites and pictures: what the game gives back of them to its heap is not the heap's, which it passes over.
void mp_crazy_cogs_floor_made(s16 picture, u16 sprite) {
    s32 i;

    game_floor = func_80055194_main(picture);
    floor_tables();
    last_shape = wanted_shape();
    make_tiles(last_shape);
    for (i = 0; i < FLOOR_TILES; i++) {
        HuSprite_Unk84_Unk00_Struct* image = &tile_images[i];
        HuSprite_Unk84_Struct* tile = &tile_pictures[i];
        s32 slot;
        s16 tile_sprite;

        image->unk00 = tile_texels[i];
        image->unk04 = FLOOR_TILE_W;
        image->unk06 = FLOOR_H;
        image->unk08 = FLOOR_TILE_W / 2;
        image->unk0A = FLOOR_H / 2;
        tile->unk00 = image;
        tile->unk04 = NULL;
        tile->unk08 = tile_texels[i];
        tile->unk0C = NULL;
        tile->unk10 = 1;
        tile->unk12 = 0;
        tile->unk14 = FLOOR_TILE_W;
        tile->unk16 = FLOOR_H;
        tile->unk18 = FLOOR_BITS;
        tile->unk1A = 0;
        slot = add_picture(tile);
        if (slot < 0) {
            return;
        }
        tile_sprite = InitEspriteSlot(slot, 0, 0);
        func_8000BC48_main(tile_sprite, FLOOR_ATTR);
        func_8000BBD4_main(tile_sprite, (i - FLOOR_LEFT) * FLOOR_TILE_W + FLOOR_TILE_W / 2, FLOOR_H / 2);
    }
    func_8000BB94_main(sprite);
}

// us.toml's hook, every frame: the tiles worked out again once the window has kept another shape for a frame, rather
// than at every step of a window being dragged.
void mp_crazy_cogs_floor_frame(void) {
    f32 shape = wanted_shape();

    if ((shape != floor_shape) && (shape == last_shape)) {
        make_tiles(shape);
    }
    last_shape = shape;
}
