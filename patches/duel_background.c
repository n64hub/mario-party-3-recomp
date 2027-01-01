// A duel board's background to a picture wider than 4:3, as patches/background.c does a board's. A duel board streams
// its map of 64x48 tiles with code of its own (src/overlays/ovl_81_name/CCD20.c), the board's own almost line for line:
// func_800E5DD8 picks the 6x6 tiles under the camera's 320x240, func_800E5D18 gives each a slot of the 50 it has and
// sends it to a thread that reads it (func_800E5618) and one that decompresses it (func_800E5784), and func_800E77D8
// draws them, each as a 64x32 and a 64x16 rectangle (func_800E5FB0), zoomed in by D_80101000 (MBDCameraZoomSet) and
// mirrored while D_80102D30 has 0x10, with no second bank. So a duel board had what a board had before
// patches/background.c: drawn in a 4:3 box with its 3D out past it on black, and a hard line along every part's and
// tile's edge at a high resolution, where a part loaded alone and filtered ends on its last texel (board_back.c).
//
// Here, as there, the game picks the tiles under the window's picture (21:9 to 32:9, board_back_side) at this frame's
// view and the last one's, those under 4:3 first, from the game's 50 slots and 128 more, through queues as long, and
// draws them through lib/mario-party-engine's board_back.c, each loaded with its neighbours' edge texels. A tile in a
// slot past the game's holds its compressed bytes in board_back_archive's buffer for the slot, and one past 4:3 in the
// game's slots is sent only while fewer than EXTRA_IN_FLIGHT are on their way on the heap. func_800E59B0 takes back
// every tile sent, waiting for any not finished yet (tiles_on_their_way), where the game's took those finished by then,
// and once more after the frame's tiles are sent, so each one is decompressed before it is drawn. The board's camera is
// kept where the wider picture stays on the map (MBDBackPosClamp, as MBBackPosClamp is there), by the window's shape
// (online play's change to that is marked in map_past_4x3). Everything else is the game's as it was.

#include "patches.h"
#include "game/board.h"
#include "mallocblock.h"
#include "malloc.h"
#include "../lib/mario-party-engine/patches/board_back.h"

#define TILE_WIDTH 64
#define TILE_HEIGHT 48
#define COLUMNS BOARD_BACK_COLUMNS
#define ROWS 8
#define GAME_SLOTS 50
#define SLOTS (GAME_SLOTS + COLUMNS * ROWS)
#define SLOT_BYTES 0x1800
#define EXTRA_IN_FLIGHT 12

// src/overlays/ovl_81_name/CCD20.c's UnkModelStruct, as far as the map's size: a tile's width and height, and the
// map's columns and rows.
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
} DuelMapSize;

extern DuelMapSize* D_80100FF8_name_81;
extern u32* D_80100FF4_name_81;
extern u32 D_80102D28_name_81;
extern u8 D_80100FFC_name_81;
extern f32 D_80101000_name_81;
extern Gfx D_80101010_name_81[];
extern u16 D_80102D30_name_81;
extern s16 D_80102D32_name_81;
extern s16 D_80102D34_name_81;
extern s16 D_80102D36_name_81;
extern s16 D_80102D38_name_81;
extern OverlayBgEntry D_80102D48_name_81[GAME_SLOTS];
extern OSMesgQueue D_80103210_name_81;
extern OSThread D_801032F0_name_81;
extern OSThread D_80103CA0_name_81;
extern OSPri D_80103E50_name_81;
extern OSMesgQueue D_80104660_name_81;
extern OSMesgQueue D_80104740_name_81;
extern OSMesgQueue D_80104820_name_81;
extern void* D_80104838_name_81;
extern f32 D_80104848_name_81[2];

void func_800E5618_name_81_000CD3E8(void);
void func_800E5784_name_81_000CD554(void);
void func_800E5954_name_81(void);
void func_800E5974_name_81_000CD744(void);
void func_800E890C_name_81(void* arg0, s32 arg1);
f32 mp_aspect_ratio(void);
// The engine's src/netplay/engine_native.cpp: the window shape the game plays by, the one every copy in a match agreed
// (the window's own out of one), for what stays in the game's memory (its docs/netplay.md, Window shapes in a match).
f32 mp_play_aspect_ratio(void);
s32 recomp_bg_zoom_2d(void);
// patches/netplay.c: online play's noise mask follows the loader (loader 1, a duel board's).
void netplay_loader_started(s32 loader);
void netplay_loader_drained(s32 loader);
void netplay_loader_stopped(s32 loader);

// The slots past the game's 50, and their tiles, in a board's buffers (background.c).
static OverlayBgEntry extra_slots[SLOTS - GAME_SLOTS];
extern u16 board_slot_data[BOARD_BACK_ARCHIVES][SLOT_BYTES / 2];
// The tiles to draw: [column][row], from (first_column, first_row) on the map.
static OverlayBgEntry* grid[COLUMNS][ROWS];
static s32 first_column, first_row;
// The columns picked, as many as the picture's shape needs (board_back_columns): COLUMNS at the most.
static s32 columns;
// The three queues' messages, as many as there are slots.
static OSMesg read_messages[SLOTS];
static OSMesg decompress_messages[SLOTS];
static OSMesg done_messages[SLOTS];
// Tiles sent to be read and not yet taken back from the decompressing thread's queue. The game's drain took whatever
// the threads had finished by the time it ran, which depends on the PC's speed, not the game: so a tile's compressed
// bytes were freed a frame early or late, and the heap and tile_slot's count of tiles on their way to it went with them
// (two PCs playing online parted there). Here the drain takes every tile sent, waiting for any not finished yet, which
// is normally none: they have had a frame. So the same tiles are freed on the same frame, on any PC. (From drwienerful's
// online play for this game, GPL-3.0, which waited for them the same way.)
static s32 tiles_on_their_way;

_Static_assert(SLOTS - GAME_SLOTS <= BOARD_BACK_ARCHIVES, "a buffer for each slot past the game's");

static OverlayBgEntry* slot(s32 i) {
    return (i < GAME_SLOTS) ? &D_80102D48_name_81[i] : &extra_slots[i - GAME_SLOTS];
}

RECOMP_PATCH void func_800E5860_name_81_000CD630(void) {
    // @recomp Online play's noise mask.
    netplay_loader_started(1);
    // @recomp None on their way yet.
    tiles_on_their_way = 0;
    // @recomp Queues as long as there are slots.
    osCreateMesgQueue(&D_80103210_name_81, read_messages, SLOTS);
    osCreateMesgQueue(&D_80104660_name_81, decompress_messages, SLOTS);
    osCreateMesgQueue(&D_80104740_name_81, done_messages, SLOTS);
    osCreateMesgQueue(&D_80104820_name_81, &D_80104838_name_81, 2);
    D_80103E50_name_81 = 1;
    osCreateThread(&D_80103CA0_name_81, 0x64, (void (*)(void*))func_800E5784_name_81_000CD554, NULL,
                   &D_80104660_name_81, D_80103E50_name_81);
    osStartThread(&D_80103CA0_name_81);
    osCreateThread(&D_801032F0_name_81, 0x65, (void (*)(void*))func_800E5618_name_81_000CD3E8, NULL,
                   &D_80103CA0_name_81, 4);
    osStartThread(&D_801032F0_name_81);
}

// func_800E59B0: the decompressed tiles' compressed bytes freed.
RECOMP_PATCH void func_800E59B0_name_81_000CD780(void) {
    OverlayBgEntry* s;

    // @recomp Online play's noise mask.
    netplay_loader_drained(1);
    // @recomp Every tile sent, waiting for those the threads haven't finished yet (tiles_on_their_way says why).
    while (tiles_on_their_way > 0) {
        osRecvMesg(&D_80104740_name_81, (OSMesg*)&s, OS_MESG_BLOCK);
        tiles_on_their_way--;
        if (s != NULL) {
            // @recomp Not board_back_archive's.
            if (!board_back_own_archive(s->compressedData)) {
                HuMemMemoryFreePerm(s->compressedData);
            }
            s->compressedData = NULL;
        }
    }
}

RECOMP_PATCH void func_800E5A00_name_81_000CD7D0(void) {
    s32 i;

    // @recomp Online play's noise mask.
    netplay_loader_stopped(1);
    // @recomp The threads stop with what they were sent unfinished: nothing to wait for.
    tiles_on_their_way = 0;
    osJamMesg(&D_80103210_name_81, NULL, OS_MESG_NOBLOCK);
    osJamMesg(&D_80104660_name_81, NULL, OS_MESG_NOBLOCK);
    func_800E5954_name_81();
    func_800E5974_name_81_000CD744();
    osRecvMesg(&D_80104820_name_81, NULL, OS_MESG_BLOCK);
    osRecvMesg(&D_80104820_name_81, NULL, OS_MESG_BLOCK);
    // @recomp Every slot.
    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        if (s->compressedData != NULL) {
            if (!board_back_own_archive(s->compressedData)) {
                HuMemMemoryFreePerm(s->compressedData);
            }
            s->compressedData = NULL;
        }
    }
}

RECOMP_PATCH void func_800E5AC8_name_81_000CD898(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        s->unk0 = 0;
        s->unk2 = -1;
        // @recomp The game's 50 from its heap, as before, the others from here.
        s->pixels = (i < GAME_SLOTS) ? HuMemAlloc(SLOT_BYTES) : board_slot_data[i - GAME_SLOTS];
        s->compressedData = NULL;
    }
    bzero(grid, sizeof(grid));
}

RECOMP_PATCH void func_800E5B3C_name_81_000CD90C(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        if ((s->compressedData == NULL) && (s->unk0 == 0)) {
            s->unk2 = -1;
        }
        s->unk0 = 0;
    }
}

RECOMP_PATCH void func_800E5B80_name_81_000CD950(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        s->unk0 = 0;
        s->unk2 = -1;
        // @recomp Only the game's 50 came from its heap.
        if ((i < GAME_SLOTS) && (s->pixels != NULL)) {
            HuMemFree(s->pixels);
        }
        s->pixels = NULL;
    }
}

// func_800E5C94: a tile's index in the map.
static u16 tile_index(s32 x, s32 y) {
    return (((D_80100FF8_name_81->unkC - y) - 1) * D_80100FF8_name_81->unk8) + x + 1;
}

// func_800E5D18: the slot holding a tile, or a free one it is sent to be read into, or NULL if there is none or it
// isn't the game's own and too many are on their way on the heap.
static OverlayBgEntry* tile_slot(u16 tile, s32 games) {
    OverlayBgEntry* free_slot = NULL;
    void* archive = NULL;
    s32 free_index = 0;
    s32 in_flight = 0;
    u16 index;
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        if (s->unk2 == -1) {
            free_slot = s;
            free_index = i;
        } else if (s->unk2 == tile) {
            s->unk0 = 1;
            return s;
        }
        in_flight += (s->compressedData != NULL) && !board_back_own_archive(s->compressedData);
    }

    if (free_slot == NULL) {
        return NULL;
    }
    // func_800E5CEC and func_800E5CC4: its bytes' place in the ROM and their size.
    index = tile + 1;
    free_slot->romAddr = D_80102D28_name_81 + D_80100FF4_name_81[index];
    free_slot->compressedSize = D_80100FF4_name_81[index + 1] - D_80100FF4_name_81[index];
    // @recomp A slot past the game's has its own buffer for them, and a tile past 4:3 takes the heap only while few
    // are on their way there.
    if (free_index >= GAME_SLOTS) {
        archive = board_back_archive(free_index - GAME_SLOTS, free_slot->compressedSize);
    }
    if ((archive != NULL) || games || (in_flight < EXTRA_IN_FLIGHT)) {
        free_slot->unk0 = 1;
        free_slot->unk2 = tile;
        free_slot->compressedData = (archive != NULL) ? archive : HuMemMemoryAllocPerm(free_slot->compressedSize);
        if (osSendMesg(&D_80103210_name_81, free_slot, OS_MESG_NOBLOCK) == 0) {
            tiles_on_their_way++;
        }
        return free_slot;
    }
    return NULL;
}

// The game's own func_800E5D18, which only func_800E5DD8 calls: as tile_slot, never held back.
RECOMP_PATCH OverlayBgEntry* func_800E5D18_name_81(u16 tile) {
    return tile_slot(tile, TRUE);
}

// How much of the map the window shows past each side of the 4:3 picture, at the zoom: a screen x is the map's
// (x - left) * zoom, and the window reaches 120 * aspect from the picture's middle, as far as the map has room for.
static f32 map_past_4x3(f32 zoom) {
    // @recomp The shape the game plays by (mp_play_aspect_ratio): the window's shape moves the camera here, and the
    // camera is game state, so in a match every copy clamps it by the one shape the match agreed (the widest window's)
    // and copies with windows of different shapes stay the same game; drwienerful's online play kept every PC at 16:9.
    f32 side = 120.0f * mp_play_aspect_ratio() - 160.0f;

    if (side > D_80102D36_name_81 * zoom - 160.0f) {
        side = D_80102D36_name_81 * zoom - 160.0f;
    }
    if (side < 0.0f) {
        side = 0.0f;
    }
    return side / zoom;
}

// MBDBackPosClamp: the camera's place at the scale arg1, kept where the picture stays on the map; what it was kept
// from, a bit for each edge.
RECOMP_PATCH u16 MBDBackPosClamp_000CD22C(Vec2f* arg0, f32 arg1) {
    // @recomp Each x bound in by the map the window shows past 4:3.
    f32 side = map_past_4x3(D_80101000_name_81) / arg1;
    u16 var_v1;

    var_v1 = 0;
    if (arg0->x <= (((-D_80102D36_name_81 + 160.0f) / arg1) + 160.0f + side)) {
        arg0->x = ((-D_80102D36_name_81 + 160.0f) / arg1) + 160.0f + side;
        var_v1 = 1;
    }
    if (((D_80102D36_name_81 - 160.0f) / arg1) + 160.0f + ((320.0f / arg1) - (320.0f / (arg1 * D_80101000_name_81))) - side <= arg0->x) {
        arg0->x = ((D_80102D36_name_81 - 160.0f) / arg1) + 160.0f + ((320.0f / arg1) - (320.0f / (arg1 * D_80101000_name_81))) - side;
        var_v1 |= 2;
    }
    if (arg0->y <= ((-D_80102D38_name_81 + 120.0f) / arg1) + 120.0f) {
        arg0->y = ((-D_80102D38_name_81 + 120.0f) / arg1) + 120.0f;
        var_v1 |= 4;
    }
    if (((D_80102D38_name_81 - 120.0f) / arg1) + 120.0f + ((240.0f / arg1) - (240.0f / (arg1 * D_80101000_name_81))) <= arg0->y) {
        arg0->y = ((D_80102D38_name_81 - 120.0f) / arg1) + 120.0f + ((240.0f / arg1) - (240.0f / (arg1 * D_80101000_name_81)));
        var_v1 |= 8;
    }
    return var_v1;
}

// Where the picture's left and top edges are on the map at a zoom of 1, as func_800E5FB0 draws: the scroll, less the
// part of a pixel the 3D's viewport (D_80104848, in quarter pixels) is past a whole one, except for a map no wider (or
// taller) than the screen, which is drawn on the whole pixels in that direction (patches/background.c's left_edge says
// why: half a pixel's black strip at the picture's left edge).
static f32 viewport_part(f32 quarters, s32 map_pixels, s32 screen_pixels) {
    f32 pixels = quarters / 4.0f;
    return (map_pixels <= screen_pixels) ? 0.0f : (pixels - (f32)(s32)pixels);
}

static f32 left_edge(void) {
    s32 width = (D_80100FF8_name_81 != NULL) ? (D_80100FF8_name_81->unk8 * TILE_WIDTH) : 0;
    return (f32)((D_80102D36_name_81 + D_80102D32_name_81) - 160) - viewport_part(D_80104848_name_81[0], width, 320);
}

static f32 top_edge(void) {
    s32 height = (D_80100FF8_name_81 != NULL) ? (D_80100FF8_name_81->unkC * TILE_HEIGHT) : 0;
    return (f32)((D_80102D38_name_81 + D_80102D34_name_81) - 120) - viewport_part(D_80104848_name_81[1], height, 240);
}

static s32 floor_div(f32 value, s32 by) {
    s32 whole = (s32)value;
    if ((f32)whole > value) {
        whole--;
    }
    return (whole >= 0) ? (whole / by) : -((by - 1 - whole) / by);
}

// Whether a picture's x (or y) on the map, from..to, is past [low, high) of the 4:3 picture's.
static s32 inside(s32 from, s32 to, f32 low, f32 high) {
    return (to > low) && (from < high);
}

RECOMP_PATCH void func_800E5DD8_name_81_000CDBA8(void) {
    f32 zoom = D_80101000_name_81;
    f32 left = left_edge();
    f32 top = top_edge();
    // The map under the 4:3 picture: a screen x is the map's (x - left) * zoom, or mirrored, (320 - (x - left)) * zoom.
    f32 low_x = (D_80102D30_name_81 & 0x10) ? (left + 320.0f - 320.0f / zoom) : left;
    f32 high_x = low_x + 320.0f / zoom;
    f32 low_y = top;
    f32 high_y = top + 240.0f / zoom;
    f32 area[4];
    f32 side = board_back_side(mp_play_aspect_ratio());
    s32 pass, i, j;

    // From the map under the wide picture at this frame's view and the last one's: columns x ROWS from there cover
    // both at a zoom of 1 or more.
    board_back_area(left, top, zoom, (D_80102D30_name_81 & 0x10) != 0, side, area);
    columns = board_back_columns(side);
    first_column = floor_div(area[0], TILE_WIDTH);
    first_row = floor_div(area[1], TILE_HEIGHT);

    // @recomp The tiles under the 4:3 picture first, so that they come first when there are too few slots and are
    // never held back, then the others.
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < ROWS; i++) {
            s32 row = first_row + i;
            for (j = 0; j < columns; j++) {
                s32 column = first_column + j;
                s32 games = inside(column * TILE_WIDTH, (column + 1) * TILE_WIDTH, low_x, high_x) &&
                            inside(row * TILE_HEIGHT, (row + 1) * TILE_HEIGHT, low_y, high_y);
                if (games != (pass == 0)) {
                    continue;
                }
                if ((column < 0) || (row < 0) || (column >= D_80100FF8_name_81->unk8) ||
                    (row >= D_80100FF8_name_81->unkC)) {
                    grid[j][i] = NULL;
                } else {
                    grid[j][i] = tile_slot(tile_index(column, row), games);
                }
            }
        }
    }
}

// Tells lib/mario-party-engine's src/background_tiles.cpp of a tile turned gray in place: before (0) and after (1).
void recomp_background_gray(void* tile, s32 done);

RECOMP_PATCH void func_800E924C_name_81(s16 arg0) {
    s32 i;
    u32 offset;

    switch (arg0) {
        case 0:
            func_800E890C_name_81(NULL, 0);
            break;

        case 1:
            // @recomp Every slot's tile in gray.
            for (i = 0; i < SLOTS; i++) {
                OverlayBgEntry* entry = slot(i);
                if (entry->pixels == NULL) {
                    continue;
                }
                recomp_background_gray(entry->pixels, 0);
                for (offset = 0; offset < TILE_WIDTH * TILE_HEIGHT; offset++) {
                    u16 color = entry->pixels[offset];
                    u8 r = (((color >> 11) & 0x1F) * 8) + 4;
                    u8 g = (((color >> 6) & 0x1F) * 8) + 4;
                    u8 b = (((color >> 1) & 0x1F) * 8) + 4;
                    s32 lum = (r * 0.299f) + (g * 0.587f) + (b * 0.114f);
                    if (lum > 255) {
                        lum = 255;
                    }
                    lum = (lum >> 3) & 0x1F;
                    entry->pixels[offset] = (lum << 11) + (lum << 6) + (lum << 1);
                }
                recomp_background_gray(entry->pixels, 1);
            }
            break;
    }
}

// The pixels of the tile at (j, i) in the grid, NULL past the grid or where there is none.
static u16* tile_pixels(s32 j, s32 i) {
    return ((j >= 0) && (i >= 0) && (j < columns) && (i < ROWS) && (grid[j][i] != NULL))
               ? grid[j][i]->pixels : NULL;
}

u8* recomp_background_colors(void* const* around, BoardBackColors* colors);

// The board_back.c tiles' 32-bit pixels, where Background Colors is Full Color (lib/mario-party-engine's
// src/background_tiles.cpp).
static u8* background_colors_of(void* const* around, BoardBackColors* colors) {
    return recomp_background_colors(around, colors);
}

RECOMP_PATCH void func_800E77D8_name_81(Gfx** game_gfx, s32 arg1, u8 arg2) {
    s16 saved;
    s32 i, j;
    Gfx** gfx;

    if (arg2 || !(D_80102D30_name_81 & 4)) {
        return;
    }
    func_800E59B0_name_81_000CD780();
    if (!(D_80102D30_name_81 & 1)) {
        return;
    }
    func_800E5B3C_name_81_000CD90C();
    saved = func_8004D6AC_main(0xC8, 0, 0);
    func_800E5DD8_name_81_000CDBA8();
    func_8004D6E8_main(saved);
    // @recomp The tiles just sent taken back too, each one decompressed before it is drawn (patches/background.c's).
    func_800E59B0_name_81_000CD780();

    // @recomp In a list of the tiles' own, black behind them, to the window's edges.
    gfx = board_back_begin(game_gfx);
    gSPDisplayList((*gfx)++, D_80101010_name_81);
    gDPSetEnvColor((*gfx)++, 0xFF, 0xFF, 0xFF, D_80100FFC_name_81);
    if (D_80100FFC_name_81 < 0xFF) {
        if (D_80102D30_name_81 & 8) {
            gDPSetCombineLERP((*gfx)++, ENVIRONMENT, TEXEL0, ENVIRONMENT, 0, 0, 0, 0, ENVIRONMENT, ENVIRONMENT, TEXEL0,
                              ENVIRONMENT, 0, 0, 0, 0, ENVIRONMENT);
        } else {
            gDPSetCombineLERP((*gfx)++, 0, 0, 0, TEXEL0, 0, 0, 0, ENVIRONMENT, 0, 0, 0, TEXEL0, 0, 0, 0, ENVIRONMENT);
        }
        gDPSetRenderMode((*gfx)++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    } else {
        if (D_80102D30_name_81 & 8) {
            gDPSetCombineLERP((*gfx)++, ENVIRONMENT, TEXEL0, ENVIRONMENT, 0, 0, 0, 0, TEXEL0, ENVIRONMENT, TEXEL0,
                              ENVIRONMENT, 0, 0, 0, 0, TEXEL0);
        }
        gDPSetRenderMode((*gfx)++, G_RM_AA_SUB_SURF, G_RM_AA_SUB_SURF2);
    }

    // @recomp The tiles at their places on the map, moved by the scroll, zoomed and mirrored as the game draws them,
    // each loaded with its neighbours' edge texels.
    {
        f32 bg_left = left_edge();
        f32 bg_top = top_edge();
        f32 bg_scale = D_80101000_name_81;
        s32 bg_width = D_80100FF8_name_81->unk8 * TILE_WIDTH;
        f32 aspect = mp_aspect_ratio();
        if ((bg_width > 0) && (bg_width <= 320) && recomp_bg_zoom_2d() && (aspect > (4.0f / 3.0f) + 0.01f)) {
            f32 zoom_factor = aspect / (4.0f / 3.0f);
            bg_left += (160.0f / bg_scale) * (1.0f - (1.0f / zoom_factor));
            bg_top += (120.0f / bg_scale) * (1.0f - (1.0f / zoom_factor));
            bg_scale *= zoom_factor;
        }
        board_back_view(gfx, bg_left, bg_top, bg_scale, (D_80102D30_name_81 & 0x10) != 0, bg_width);
    }
    board_back_colors(background_colors_of);
    for (i = 0; i < ROWS; i++) {
        for (j = 0; j < columns; j++) {
            if (grid[j][i] == NULL) {
                continue;
            }
            void* around[9];
            s32 k;

            for (k = 0; k < 9; k++) {
                around[k] = tile_pixels(j + k % 3 - 1, i + k / 3 - 1);
            }
            board_back_tile_around(gfx, (first_column + j) * TILE_WIDTH, (first_row + i) * TILE_HEIGHT, around);
        }
    }
    board_back_end(gfx);
    func_800E5974_name_81_000CD744();
}
