// A board's background to a picture wider than 4:3. A board is a map of 64x48 tiles, which the game streams in from
// the ROM as its camera moves (src/overlays/ovl_80_shared_board/FA250.c): func_800E7514 picks the 6x6 tiles under the
// camera's 320x240, func_800E7384 gives each a slot of the 36 it has and sends it to a thread that reads it
// (func_800E6C80) and one that decompresses it (func_800E6DEC), and func_800E86CC draws them, each as a 64x32 and a
// 64x16 rectangle (func_800E76EC), before the board's 3D, zoomed in by D_80101250 (MBCameraZoomSet), mirrored while
// D_80102DC0 has 0x10, and with another bank's tiles in place of some, or faded in over them, while D_80101268 is set.
// RT64's Aspect Ratio Expand widens the 3D but can't draw tiles the game never drew, and RT64 keeps a 4:3 picture's
// rectangles inside 4:3, so the board drew in a 4:3 box with its 3D spaces and characters out past it on black.
//
// Here the game picks the tiles under the window's picture, a 21:9 one's at the least and a 32:9 one's at the most
// (board_back_side), at this frame's view and the last one's (board_back_area: what a frame RT64 draws between two of
// the game's can show), those under 4:3 first, from 164 slots (the game's 36 and 128 more here), through queues as long,
// and draws them through lib/mario-party-engine's board_back.c: as quads at their places on the map, in a list of their
// own with black behind them, kept to the picture's aspect and moved by an interpolated scroll, so the window's sides
// show more of the map, and the board pans with its 3D spaces. A tile holds its compressed bytes until it is
// decompressed, on the game's heap (HuMemMemoryAllocPerm), which the game sized for its 36, so one in a slot past the
// game's holds them in board_back_archive's buffer for the slot, and the game's func_800E7018, which frees them once a
// tile is decompressed, leaves those. A tile past 4:3 that still takes the heap (in one of the game's slots) is sent
// only while fewer than EXTRA_IN_FLIGHT are on their way there. func_800E7018 took back the tiles the threads had
// finished by the time it ran, which this PC's speed decided; here it takes back every tile sent, waiting for any not
// finished yet (tiles_on_their_way), so the heap is the same every frame on any PC, and once more after the frame's
// tiles are sent, so each one is decompressed before it is drawn.
//
// The game keeps the board's camera where a 320x240 picture stays on the map (MBBackPosClamp, which every board's
// camera goes through), so at the map's edge the wider picture ran past it, where there are no tiles, and a black
// strip opened at the window's side. Here the camera is kept where the wider picture stays on the map
// (lib/mario-party-engine's src/aspect_ratio.cpp gives its width), so it stops short of the edge by as much of the
// map as the window shows past 4:3, and all a 4:3 picture showed there is still on screen. A map narrower than the
// picture keeps its camera in its middle, with black at both sides. The window's shape moves the camera and picks the
// tiles, both of which online play makes the match's shape (map_past_4x3 says how). A tile in a bank (D_8010345C, which
// Mario Party 3 never sets) is read from the bank's own bytes, as Mario Party 2 does, so a Mario Party 2 board in Mario
// Party Trinity animates by them. Everything else is the game's as it was.

#include "patches.h"
#include "game/board.h"
#include "mallocblock.h"
#include "malloc.h"
#include "../lib/mario-party-engine/patches/board_back.h"

#define TILE_WIDTH 64
#define TILE_HEIGHT 48
#define COLUMNS BOARD_BACK_COLUMNS
#define ROWS 8
#define GAME_SLOTS 36
#define SLOTS (GAME_SLOTS + COLUMNS * ROWS)
#define SLOT_BYTES 0x1800
#define EXTRA_IN_FLIGHT 12

// src/overlays/ovl_80_shared_board/FA250.c's own.
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
} MapSize;

// A bank: another picture of some of the map's tiles (Mario Party 2's background animations, its 80053AA0's): its
// count of tiles plus one, each tile's number on the map (tile_index's), and where each one's bytes start in the ROM,
// the tile's number first, then its compressed picture, one more for where the last one ends.
typedef struct {
    s32 unk_00;
    s32* unk_04;
    u32* rom;
} TileBank;

extern MapSize* D_80101248_shared_board;
extern u32* D_80101244_shared_board;
extern s32 D_80102DB8_shared_board;
extern u16 D_80102DC0_shared_board;
extern s16 D_80102DC2_shared_board;
extern s16 D_80102DC4_shared_board;
extern s16 D_80102DC6_shared_board;
extern s16 D_80102DC8_shared_board;
extern OverlayBgEntry D_80102DD8_shared_board[GAME_SLOTS];
extern OverlayBgEntry D_80103140_shared_board[];
extern s32 D_8010345C_shared_board;
extern s32 D_80103460_shared_board;
extern TileBank* D_80103464_shared_board;
extern OSMesgQueue D_80103468_shared_board;
extern OSThread D_80103510_shared_board;
extern OSThread D_80103EC0_shared_board;
extern s32 D_80104070_shared_board;
extern OSMesgQueue D_80104880_shared_board;
extern OSMesgQueue D_80104928_shared_board;
extern OSMesgQueue D_801049D0_shared_board;
extern void* D_801049E8_shared_board;
extern f32 D_801049F8_shared_board[];
extern f32 D_80101250_shared_board;
extern u8 D_8010124C_shared_board;
extern s32 D_80101268_shared_board;
extern u8 D_8010126C_shared_board;
extern Gfx D_80101270_shared_board[];

void func_800E6C80_shared_board_000FA8A0(void);
void func_800E6DEC_shared_board_000FAA0C(void);
void func_800E6FBC_shared_board(void);
void func_800E6FDC_shared_board_000FABFC(void);
void func_800E7018_shared_board_000FAC38(void);
void func_800E9AF0_shared_board(void* arg0, s32 arg1);
f32 mp_aspect_ratio(void);
// The engine's src/netplay/engine_native.cpp: the window shape the game plays by, the one every copy in a match agreed
// (the window's own out of one), for what stays in the game's memory (its docs/netplay.md, Window shapes in a match).
f32 mp_play_aspect_ratio(void);
s32 recomp_bg_zoom_2d(void);
f32 widescreen_map_zoom(f32* line);
// patches/netplay.c: online play's noise mask follows the loader (loader 0, a board's).
void netplay_loader_started(s32 loader);
void netplay_loader_drained(s32 loader);
void netplay_loader_stopped(s32 loader);

// The slots past the game's 36, and their tiles, whose buffers a duel board's slots (duel_background.c) have too: the
// game loads the two kinds of board's code at the same place, so only one is there at a time, and two sets are more than
// the patches' memory holds in a build that adds patches of its own.
static OverlayBgEntry extra_slots[SLOTS - GAME_SLOTS];
u16 board_slot_data[BOARD_BACK_ARCHIVES][SLOT_BYTES / 2] __attribute__((aligned(16)));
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
    return (i < GAME_SLOTS) ? &D_80102DD8_shared_board[i] : &extra_slots[i - GAME_SLOTS];
}

RECOMP_PATCH void func_800E6EC8_shared_board_000FAAE8(void) {
    // @recomp Online play's noise mask.
    netplay_loader_started(0);
    // @recomp None on their way yet.
    tiles_on_their_way = 0;
    // @recomp Queues as long as there are slots.
    osCreateMesgQueue(&D_80103468_shared_board, read_messages, SLOTS);
    osCreateMesgQueue(&D_80104880_shared_board, decompress_messages, SLOTS);
    osCreateMesgQueue(&D_80104928_shared_board, done_messages, SLOTS);
    osCreateMesgQueue(&D_801049D0_shared_board, &D_801049E8_shared_board, 2);
    D_80104070_shared_board = 1;
    osCreateThread(&D_80103EC0_shared_board, 0x64, (void (*)(void*))func_800E6DEC_shared_board_000FAA0C, NULL,
                   &D_80104880_shared_board, 1);
    osStartThread(&D_80103EC0_shared_board);
    osCreateThread(&D_80103510_shared_board, 0x65, (void (*)(void*))func_800E6C80_shared_board_000FA8A0, NULL,
                   &D_80103EC0_shared_board, 4);
    osStartThread(&D_80103510_shared_board);
}

RECOMP_PATCH void func_800E7068_shared_board_000FAC88(void) {
    s32 i;

    // @recomp Online play's noise mask.
    netplay_loader_stopped(0);
    // @recomp The threads stop with what they were sent unfinished: nothing to wait for.
    tiles_on_their_way = 0;
    osJamMesg(&D_80103468_shared_board, NULL, OS_MESG_NOBLOCK);
    osJamMesg(&D_80104880_shared_board, NULL, OS_MESG_NOBLOCK);
    func_800E6FBC_shared_board();
    func_800E6FDC_shared_board_000FABFC();
    osRecvMesg(&D_801049D0_shared_board, NULL, OS_MESG_BLOCK);
    osRecvMesg(&D_801049D0_shared_board, NULL, OS_MESG_BLOCK);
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

RECOMP_PATCH void func_800E7130_shared_board_000FAD50(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        s->unk0 = 0;
        s->unk1 = 0;
        s->unk2 = -1;
        // @recomp The game's 36 from its heap, as before, the others from here.
        s->pixels = (i < GAME_SLOTS) ? HuMemAlloc(SLOT_BYTES) : board_slot_data[i - GAME_SLOTS];
        s->compressedData = NULL;
    }
    bzero(grid, sizeof(grid));
}

RECOMP_PATCH void func_800E71A8_shared_board_000FADC8(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        if ((s->compressedData == NULL) && (s->unk0 == 0)) {
            s->unk2 = -1;
        }
        s->unk0 = 0;
    }
}

RECOMP_PATCH void func_800E71EC_shared_board_000FAE0C(void) {
    s32 i;

    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        s->unk0 = 0;
        s->unk2 = -1;
        // @recomp Only the game's 36 came from its heap.
        if ((i < GAME_SLOTS) && (s->pixels != NULL)) {
            HuMemFree(s->pixels);
        }
        s->pixels = NULL;
    }
}

// func_800E7300, func_800E7330 and func_800E7358: a tile's index in the map, and its bytes' size and place in the ROM.
static u16 tile_index(s32 x, s32 y) {
    return (((D_80101248_shared_board->unkC - y) - 1) * D_80101248_shared_board->unk8) + x + 1;
}

// func_800E7018: the decompressed tiles' compressed bytes freed.
RECOMP_PATCH void func_800E7018_shared_board_000FAC38(void) {
    OverlayBgEntry* s;

    // @recomp Online play's noise mask.
    netplay_loader_drained(0);
    // @recomp Every tile sent, waiting for those the threads haven't finished yet (tiles_on_their_way says why).
    while (tiles_on_their_way > 0) {
        osRecvMesg(&D_80104928_shared_board, (OSMesg*)&s, OS_MESG_BLOCK);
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

// func_800E7384: the slot holding a tile, or a free one it is sent to be read into, or NULL if there is none or it
// isn't the game's own and too many are on their way on the heap.
static OverlayBgEntry* tile_slot(u16 tile, s32 games) {
    OverlayBgEntry* free_slot = NULL;
    void* archive = NULL;
    s32 free_index = 0;
    u16 index;
    u16 bank = 0;
    s32 banked = 0;
    s32 in_flight = 0;
    s32 i;

    if (D_8010345C_shared_board != 0) {
        for (i = 0; i < D_80103464_shared_board[D_80103460_shared_board].unk_00 - 1; i++) {
            if (tile == D_80103464_shared_board[D_80103460_shared_board].unk_04[i]) {
                bank = D_8010345C_shared_board;
                banked = i;
            }
        }
    }

    for (i = 0; i < SLOTS; i++) {
        OverlayBgEntry* s = slot(i);
        if (s->unk2 == -1) {
            free_slot = s;
            free_index = i;
        } else if ((s->unk2 == tile) && (s->unk1 == bank)) {
            s->unk0 = 1;
            return s;
        }
        in_flight += (s->compressedData != NULL) && !board_back_own_archive(s->compressedData);
    }

    if (free_slot == NULL) {
        return NULL;
    }
    index = tile + 1;
    free_slot->romAddr = D_80102DB8_shared_board + D_80101244_shared_board[index];
    free_slot->compressedSize = D_80101244_shared_board[index + 1] - D_80101244_shared_board[index];
    // @recomp A bank's tile is read from the bank, past its number, as Mario Party 2 does (its 800518B8, by 80053EB0
    // and 80053EEC). The game kept the bank's slot apart from the map's tile but read the map's: Mario Party 3 never
    // sets a bank, and Mario Party Trinity's Mario Party 2 boards do, for their background animations.
    if (bank != 0) {
        u32* rom = D_80103464_shared_board[D_80103460_shared_board].rom;
        free_slot->romAddr = rom[banked] + 4;
        free_slot->compressedSize = rom[banked + 1] - rom[banked] - 4;
    }
    // @recomp A slot past the game's has its own buffer for them, and a tile past 4:3 takes the heap only while few
    // are on their way there.
    if (free_index >= GAME_SLOTS) {
        archive = board_back_archive(free_index - GAME_SLOTS, free_slot->compressedSize);
    }
    if ((archive != NULL) || games || (in_flight < EXTRA_IN_FLIGHT)) {
        free_slot->unk0 = 1;
        free_slot->unk2 = tile;
        free_slot->unk1 = bank;
        free_slot->compressedData = (archive != NULL) ? archive : HuMemMemoryAllocPerm(free_slot->compressedSize);
        if (osSendMesg(&D_80103468_shared_board, free_slot, OS_MESG_NOBLOCK) == 0) {
            tiles_on_their_way++;
        }
        return free_slot;
    }
    return NULL;
}

// How much of the map the window shows past each side of the 4:3 picture, at the zoom: a screen x is the map's
// (x - left) * zoom, and the window reaches 120 * aspect from the picture's middle, as far as the map has room for.
static f32 map_past_4x3(f32 zoom) {
    // @recomp The shape the game plays by (mp_play_aspect_ratio): the window's shape moves the camera here, and the
    // camera is game state, so in a match every copy clamps it by the one shape the match agreed (the widest window's)
    // and copies with windows of different shapes stay the same game; drwienerful's online play kept every PC at 16:9.
    f32 side = 120.0f * mp_play_aspect_ratio() - 160.0f;

    if (side > D_80102DC6_shared_board * zoom - 160.0f) {
        side = D_80102DC6_shared_board * zoom - 160.0f;
    }
    if (side < 0.0f) {
        side = 0.0f;
    }
    return side / zoom;
}

// MBBackPosClamp: the camera's place at the scale arg1, kept where the picture stays on the map; what it was kept from,
// a bit for each edge.
RECOMP_PATCH u16 MBBackPosClamp_000FA6E4(Vec2f* arg0, f32 arg1) {
    // @recomp Each x bound in by the map the window shows past 4:3.
    f32 side = map_past_4x3(D_80101250_shared_board) / arg1;
    s32 var_v1;

    var_v1 = 0;
    if (arg0->x <= (((-D_80102DC6_shared_board + 160.0f) / arg1) + 160.0f + side)) {
        arg0->x = ((-D_80102DC6_shared_board + 160.0f) / arg1) + 160.0f + side;
        var_v1 = 1;
    }
    if (((D_80102DC6_shared_board - 160.0f) / arg1) + 160.0f + ((320.0f / arg1) - (320.0f / (arg1 * D_80101250_shared_board))) - side <= arg0->x) {
        arg0->x = ((D_80102DC6_shared_board - 160.0f) / arg1) + 160.0f + ((320.0f / arg1) - (320.0f / (arg1 * D_80101250_shared_board))) - side;
        var_v1 |= 2;
    }
    if (arg0->y <= ((-D_80102DC8_shared_board + 120.0f) / arg1) + 120.0f) {
        arg0->y = ((-D_80102DC8_shared_board + 120.0f) / arg1) + 120.0f;
        var_v1 |= 4;
    }
    if (((D_80102DC8_shared_board - 120.0f) / arg1) + 120.0f + ((240.0f / arg1) - (240.0f / (arg1 * D_80101250_shared_board))) <= arg0->y) {
        arg0->y = ((D_80102DC8_shared_board - 120.0f) / arg1) + 120.0f + ((240.0f / arg1) - (240.0f / (arg1 * D_80101250_shared_board)));
        var_v1 |= 8;
    }
    return var_v1;
}

// Where the picture's left and top edges are on the map at a zoom of 1, as func_800E76EC draws: the scroll, less the
// part of a pixel the 3D's viewport (D_801049F8, in quarter pixels) is past a whole one. That part is half a pixel (the
// viewport is centred at 159.5), so a map no wider than the screen (a board's opening, 320x240) is drawn from 0.5 to
// 320.5, with a strip of half a pixel the tiles never cover at the picture's left edge: a black line beside 4:3's left
// bar, and at the window's own left edge once 2D Backgrounds zooms the picture to the window's sides (2 of 1280's
// pixels). Such a map doesn't scroll under the 3D, so it is drawn on the whole pixels, from 0 to 320, in that direction.
static f32 viewport_part(f32 quarters, s32 map_pixels, s32 screen_pixels) {
    f32 pixels = quarters / 4.0f;
    return (map_pixels <= screen_pixels) ? 0.0f : (pixels - (f32)(s32)pixels);
}

static f32 left_edge(void) {
    s32 width = (D_80101248_shared_board != NULL) ? (D_80101248_shared_board->unk8 * TILE_WIDTH) : 0;
    return (f32)((D_80102DC6_shared_board + D_80102DC2_shared_board) - 160) -
           viewport_part(D_801049F8_shared_board[0], width, 320);
}

static f32 top_edge(void) {
    s32 height = (D_80101248_shared_board != NULL) ? (D_80101248_shared_board->unkC * TILE_HEIGHT) : 0;
    return (f32)((D_80102DC8_shared_board + D_80102DC4_shared_board) - 120) -
           viewport_part(D_801049F8_shared_board[1], height, 240);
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

RECOMP_PATCH void func_800E7514_shared_board_000FB134(void) {
    f32 zoom = D_80101250_shared_board;
    f32 left = left_edge();
    f32 top = top_edge();
    // The map under the 4:3 picture: a screen x is the map's (x - left) * zoom, or mirrored, (320 - (x - left)) * zoom.
    f32 low_x = (D_80102DC0_shared_board & 0x10) ? (left + 320.0f - 320.0f / zoom) : left;
    f32 high_x = low_x + 320.0f / zoom;
    f32 low_y = top;
    f32 high_y = top + 240.0f / zoom;
    f32 area[4];
    f32 side = board_back_side(mp_play_aspect_ratio());
    s32 pass, i, j;

    // From the map under the wide picture at this frame's view and the last one's: columns x ROWS from there cover
    // both at a zoom of 1 or more.
    board_back_area(left, top, zoom, (D_80102DC0_shared_board & 0x10) != 0, side, area);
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
                if ((column < 0) || (row < 0) || (column >= D_80101248_shared_board->unk8) ||
                    (row >= D_80101248_shared_board->unkC)) {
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

RECOMP_PATCH void func_800EA364_shared_board(s16 arg0) {
    s32 i;
    u32 offset;

    switch (arg0) {
        case 0:
            func_800E9AF0_shared_board(NULL, 0);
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

// The other bank's tile in place of this one, as the game finds it, or NULL.
static OverlayBgEntry* other_bank(OverlayBgEntry* entry) {
    s32 i;

    for (i = 0; (i < (D_80103464_shared_board->unk_00 - 1)) && (i < GAME_SLOTS); i++) {
        if (entry->unk2 == D_80103140_shared_board[i].unk2) {
            break;
        }
    }
    if ((i != (D_80103464_shared_board->unk_00 - 1)) && (i != GAME_SLOTS)) {
        return &D_80103140_shared_board[i];
    }
    return NULL;
}

// The pixels of the tile at (j, i) in the grid drawn first (the other bank's once it has faded in), or with faded the
// other bank's faded in over it; NULL past the grid or where there is none.
static u16* tile_pixels(s32 j, s32 i, s32 faded) {
    OverlayBgEntry* entry;
    OverlayBgEntry* other;

    if ((j < 0) || (i < 0) || (j >= columns) || (i >= ROWS) || (grid[j][i] == NULL)) {
        return NULL;
    }
    entry = grid[j][i];
    other = (D_80101268_shared_board != 0) ? other_bank(entry) : NULL;
    if (faded) {
        return (other != NULL) ? other->pixels : NULL;
    }
    return ((other != NULL) && (D_8010126C_shared_board == 0xFF)) ? other->pixels : entry->pixels;
}

u8* recomp_background_colors(void* const* around, BoardBackColors* colors);

// The board_back.c tiles' 32-bit pixels, where Background Colors is Full Color (lib/mario-party-engine's
// src/background_tiles.cpp).
static u8* background_colors_of(void* const* around, BoardBackColors* colors) {
    return recomp_background_colors(around, colors);
}

// @recomp func_800E76EC's 64x32 and 64x16 parts, each loaded alone and filtered, met in a seam at a high resolution:
// a tile is loaded with its neighbours' edge texels (board_back.c says why).
static void draw_tile(Gfx** gfx, s32 j, s32 i, s32 faded) {
    void* around[9];
    s32 k;

    for (k = 0; k < 9; k++) {
        around[k] = tile_pixels(j + k % 3 - 1, i + k / 3 - 1, faded);
    }
    board_back_tile_around(gfx, (first_column + j) * TILE_WIDTH, (first_row + i) * TILE_HEIGHT, around);
}

RECOMP_PATCH void func_800E86CC_shared_board_000FC2EC(Gfx** game_gfx, s32 arg1, u8 arg2) {
    s16 saved;
    s32 i, j;
    Gfx** gfx;

    if (arg2 || !(D_80102DC0_shared_board & 4)) {
        return;
    }
    func_800E7018_shared_board_000FAC38();
    if (!(D_80102DC0_shared_board & 1)) {
        return;
    }
    func_800E71A8_shared_board_000FADC8();
    saved = func_8004D6AC_main(0xC8, 0, 0);
    func_800E7514_shared_board_000FB134();
    func_8004D6E8_main(saved);
    // @recomp The tiles just sent taken back too, each one decompressed before the list that draws it is built. The
    // game drew a tile in the frame it sent it, from its slot's pixels as they were when RT64 read them: one not
    // decompressed by then drew the tile its slot held before, for a frame (a Mario Party 2 board's bank tiles in
    // Mario Party Trinity, sent at each bank step, past 4:3 last, showed another part of the map).
    func_800E7018_shared_board_000FAC38();

    // @recomp In a list of the tiles' own, black behind them, to the window's edges.
    gfx = board_back_begin(game_gfx);
    gSPDisplayList((*gfx)++, D_80101270_shared_board);
    gDPSetEnvColor((*gfx)++, 0xFF, 0xFF, 0xFF, D_8010124C_shared_board);
    if (D_8010124C_shared_board < 0xFF) {
        if (D_80102DC0_shared_board & 8) {
            gDPSetCombineLERP((*gfx)++, ENVIRONMENT, TEXEL0, ENVIRONMENT, 0, 0, 0, 0, ENVIRONMENT, ENVIRONMENT, TEXEL0,
                              ENVIRONMENT, 0, 0, 0, 0, ENVIRONMENT);
        } else {
            gDPSetCombineLERP((*gfx)++, 0, 0, 0, TEXEL0, 0, 0, 0, ENVIRONMENT, 0, 0, 0, TEXEL0, 0, 0, 0, ENVIRONMENT);
        }
        gDPSetRenderMode((*gfx)++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    } else {
        if (D_80102DC0_shared_board & 8) {
            gDPSetCombineLERP((*gfx)++, ENVIRONMENT, TEXEL0, ENVIRONMENT, 0, 0, 0, 0, TEXEL0, ENVIRONMENT, TEXEL0,
                              ENVIRONMENT, 0, 0, 0, 0, TEXEL0);
        }
        gDPSetRenderMode((*gfx)++, G_RM_AA_SUB_SURF, G_RM_AA_SUB_SURF2);
    }

    // @recomp The tiles at their places on the map, moved by the scroll, zoomed and mirrored as the game draws them.
    {
        f32 bg_left = left_edge();
        f32 bg_top = top_edge();
        f32 bg_scale = D_80101250_shared_board;
        s32 bg_width = D_80101248_shared_board->unk8 * TILE_WIDTH;
        f32 aspect = mp_aspect_ratio();
        if ((bg_width > 0) && (bg_width <= 320) && recomp_bg_zoom_2d() && (aspect > (4.0f / 3.0f) + 0.01f)) {
            // The map view's picture by the zoom of the spaces and marks on it (patches/widescreen.c).
            f32 line = 120.0f;
            f32 map_zoom = widescreen_map_zoom(&line);
            f32 zoom_factor = (map_zoom > 0.0f) ? map_zoom : aspect / (4.0f / 3.0f);
            bg_left += (160.0f / bg_scale) * (1.0f - (1.0f / zoom_factor));
            bg_top += (line / bg_scale) * (1.0f - (1.0f / zoom_factor));
            bg_scale *= zoom_factor;
        }
        board_back_view(gfx, bg_left, bg_top, bg_scale, (D_80102DC0_shared_board & 0x10) != 0, bg_width);
    }
    board_back_colors(background_colors_of);
    for (i = 0; i < ROWS; i++) {
        for (j = 0; j < columns; j++) {
            if (grid[j][i] == NULL) {
                continue;
            }
            draw_tile(gfx, j, i, FALSE);
            if ((tile_pixels(j, i, TRUE) != NULL) && (D_8010126C_shared_board > 0) && (D_8010126C_shared_board < 0xFF)) {
                gDPSetEnvColor((*gfx)++, 0xFF, 0xFF, 0xFF, D_8010126C_shared_board);
                gDPSetCombineLERP((*gfx)++, 0, 0, 0, TEXEL0, 0, 0, 0, ENVIRONMENT, 0, 0, 0, TEXEL0, 0, 0, 0,
                                  ENVIRONMENT);
                gDPSetRenderMode((*gfx)++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
                draw_tile(gfx, j, i, TRUE);
                gDPSetEnvColor((*gfx)++, 0xFF, 0xFF, 0xFF, D_8010124C_shared_board);
                gDPSetCombineMode((*gfx)++, G_CC_DECALRGBA, G_CC_DECALRGBA);
                gDPSetRenderMode((*gfx)++, G_RM_AA_SUB_SURF, G_RM_AA_SUB_SURF2);
            }
        }
    }
    board_back_end(gfx);
    func_800E6FDC_shared_board_000FABFC();
}
