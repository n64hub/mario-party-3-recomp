// Party items (docs/items.md): five items beside the game's own, for a Battle Royal. src/game/party_items.cpp has the
// Items tab, with a switch for all of them and one for each. This file is all they are in the game: their names, pictures
// and words, where they are found, what each does, and when a COM player uses one.
//
// They are found where the game's own are:
// - An item space, when Toad has it: among what he gives (func_800F74E4_shared_board), the rare ones as his rare item
//   (func_800F7578_shared_board).
// - Toad's shop: a couple at a time, after the first of the game's (party_shop_stock).
// One that is switched off isn't found. One held, in a match saved before, still works.
//
// The game's items are 0 to 18, and 19 and 20 are its item bags' pictures. These are 40 and on, past the end of the
// tables the game looks an item up in, so us.toml's hooks answer for them:
// - The large pictures' table (D_8010197C_shared_board) has a word of padding at 40, where party_item_file_word writes
//   a file number of the item's own, and DataRead gives the picture for that number.
// - MBStatusAnimCreate_00107DB0 and MBStatusAnimKill_00107F68 make and free the small ones with the items' own, and the
//   two places that set an item's small picture take them.
// - MBItemSel_000F73AC calls party_item_use for them, and a rare item's name is asked of party_item_name.
// The item list's descriptions (MBItemDesc_000F7E1C) and the COM's choice (MBComItemDecide) are patched here whole.
//
// What they do:
// - Dash Mushroom and Custom Dice Block: us.toml's hook in MBMain takes party_items_roll's answer for the roll, once the
//   dice are done.
// - Gold Flower: three numbers of 1 to 10 drawn at once, as many coins.
// - Warp Pipe: the Warp Block's own exchange of places (MBItemWarpBlockSwap_000F5FB0) for one player. Then the turn goes
//   on as after a Warp Block: new dice, and the event of the space its player is on.
// - Super Warp Block: the game's Warp Block, whose player (func_800EF0D8_shared_board's answer) is picked first.
//
// An item is added at the end of party_items.h's list, of items here, of tools/item_icons.py's and of
// src/game/party_items.cpp's.

#include "party_items.h"
#include "party_item_icons.h"
#include "game/audio.h"
#include "game/board.h"
#include "game/window.h"
#include "game/wipe.h"
#include "overlays/ovl_80_shared_board/10C230.h"
#include "overlays/ovl_80_shared_board/101840.h"
#include "overlays/ovl_80_shared_board/F5B90.h"
#include "overlays/ovl_80_shared_board/106A50.h"
#include "overlays/ovl_80_shared_board/FFB10.h"
#include "overlays/ovl_80_shared_board/105D50.h"
#include "overlays/ovl_80_shared_board/1006F0.h"
#include "overlays/ovl_80_shared_board/113520.h"
#include "overlays/ovl_80_shared_board/ECA50.h"
#include "overlays/ovl_80_shared_board/EE660.h"
#include "overlays/ovl_80_shared_board/F5070.h"
#include "overlays/ovl_80_shared_board/FA250.h"

u32 mp3_party_items_on(void); // a bit for each that can be found, in their order

#define MODE_STORY 4
#define BATTLE_ROYAL_BOARDS 6
#define ITEM_FILE 0x13FF00 // with the item in its low byte: no file of the game's
#define ITEM_FILE_WORD (*(s32*)0x80101A1C) // D_8010197C_shared_board[40]
#define ITEM_FILE_FROM 0x80100000 // the table, less the 0x197C the game adds as it reads
#define GAME_RARE 4   // a rare item is one of as many, without these
#define TOAD_POOL 8
#define POOL_WEIGHT 4 // one of the game's items in a pool; a common one of these has as much, an uncommon one half
#define DESCRIPTIONS 20
#define ITEM_BAG 19
#define SHOP_PRICES ((u8*)0x80100F94) // D_80100F94_shared_board, by item
#define SHOP_COM_SPARE 20 // what a COM player keeps for a star
#define SHOP_COM_PERCENT 35

#define DASH_SPACES 5
#define GOLD_DICE 3
#define DIE_MOST 10
#define EVENT_PASS 1
#define MODEL_PUFF 0x1C
#define WARP_FRAMES 15
#define PLAYER_STAT_SCALED 4 // its model keeps the size it is given

#define SOUND_MOVE 1
#define SOUND_ACCEPT 2
#define SOUND_BACK 4
#define SOUND_ITEM 0x10
#define SOUND_WARP 0x107
#define SOUND_DOUBLE 0x140
#define PAD_A 0x8000
#define PAD_B 0x4000
#define PAD_UP 0x0800
#define PAD_DOWN 0x0400

// The game's text codes.
#define TEXT_CLEAR "\x0B"
#define TEXT_GREEN "\x05\x0F"
#define TEXT_YELLOW "\x07\x0F"
#define TEXT_PLAIN "\x16\x19"
#define TEXT_FACE "\x1A\x1A\x1A\x1A" // past a window's face
#define TEXT_STOP "\x85"
#define TEXT_COMMA "\x82"
#define TEXT_ASK "\xC3"
#define TEXT_BANG "\xC2"
#define TEXT_QUOTE "\x5C"    // an apostrophe
#define TEXT_WAIT "\x19\xFF" // until A is pressed

typedef enum { COMMON, UNCOMMON, RARE } Rarity;

typedef struct {
    const char* name;
    const char* text; // in the item list
    const u32* large;
    s32 large_size;
    const u32* small;
    Rarity rarity;
    s32 (*use)(void);    // as the game's own: 0 leaves it held
    s32 (*usable)(void); // by a COM player, or NULL when it always is
    u8 com_percent;      // how often a COM player that can uses it, in the first two places and in the last two
    u8 com_percent_behind;
} PartyItem;

static s32 dash_mushroom_use(void);
static s32 dash_mushroom_usable(void);
static s32 gold_flower_use(void);
static s32 warp_pipe_use(void);
static s32 warp_pipe_usable(void);
static s32 super_warp_block_use(void);
static s32 custom_dice_block_use(void);
static s32 custom_dice_block_usable(void);

#define TOLD(name) TEXT_CLEAR TEXT_FACE TEXT_GREEN name TEXT_PLAIN "\n" TEXT_FACE
#define PICTURES(icon) icon##_large, ARRAY_COUNT(icon##_large), icon##_small

static const PartyItem items[] = {
    { TEXT_CLEAR "Dash Mushroom",
      TOLD("Dash Mushroom") "Use it before you roll" TEXT_STOP "\n" TEXT_FACE "You go 5 more spaces\nthan the dice say" TEXT_STOP,
      PICTURES(dash_mushroom), COMMON, dash_mushroom_use, dash_mushroom_usable, 50, 50 },
    { TEXT_CLEAR "Gold Flower",
      TOLD("Gold Flower") "Three numbers of 1 to 10" TEXT_COMMA "\n" TEXT_FACE "and you get as many coins\nas they make" TEXT_STOP,
      PICTURES(gold_flower), UNCOMMON, gold_flower_use, NULL, 60, 60 },
    { TEXT_CLEAR "Warp Pipe",
      TOLD("Warp Pipe") "It takes you to another\n" TEXT_FACE "player" TEXT_QUOTE "s space" TEXT_STOP
                        " You find out\nwhose when you get there" TEXT_STOP,
      PICTURES(warp_pipe), COMMON, warp_pipe_use, warp_pipe_usable, 25, 45 },
    { TEXT_CLEAR "Super Warp Block",
      TOLD("Super Warp Block") "Pick a player and trade\n" TEXT_FACE "places with them" TEXT_STOP,
      PICTURES(super_warp_block), RARE, super_warp_block_use, NULL, 15, 50 },
    { TEXT_CLEAR "Custom Dice Block",
      TOLD("Custom Dice Block") "Use it before you roll" TEXT_STOP "\n" TEXT_FACE "You pick the number" TEXT_COMMA " 1 to 10" TEXT_STOP,
      PICTURES(custom_dice_block), RARE, custom_dice_block_use, custom_dice_block_usable, 30, 50 },
};
_Static_assert(ARRAY_COUNT(items) == PARTY_ITEMS, "an item is missing");

extern s32 D_80100F90_shared_board;   // the item picked, of the three held
extern s16 mbItemCursorGrpId;         // the hand that points at it
extern s32 D_80101A20_shared_board[]; // what Toad gives
extern s32 D_80101A40_shared_board[]; // his rare items
extern s32 D_80105630_shared_board[]; // what is given now
extern s32 D_80105634_shared_board;
extern s32 D_8010565C_shared_board;
extern s32 (*D_80102BC4_shared_board)(void);
extern s32 D_801010F8_shared_board[];
extern s16 D_80101148_shared_board[];
extern Unk3* D_801010D4_shared_board;
extern Unk3* D_801010D8_shared_board;
extern Unk3* D_801010DC_shared_board;
extern s32 D_800A25D0_main[]; // the windows' faces
extern s32 D_80102CB4_shared_board; // the item picked while the list is what is on screen, or -1
void MBItemScaleEff_000F7218(void);
void* HuMemMemoryAllocPerm(s32 size);
void MBItemRemoveEmpty(s32 player);
s32 MBItemWarpBlockExec(void);
void func_8004A0E0_main(void);

// The players of what waits for the roll, or for the Warp Block, plus one: 0 for none.
NETPLAY_STATE static s32 dash_player;
NETPLAY_STATE static s32 custom_player;
NETPLAY_STATE static s32 custom_roll;
NETPLAY_STATE static s32 warp_target;
NETPLAY_STATE static s16 sprites[PARTY_ITEMS];
NETPLAY_STATE static s32 sprites_made;
NETPLAY_STATE static u8 text[192];

// Words.

static u8* text_put(u8* to, const char* from) {
    while (*from != 0) {
        *to++ = *from++;
    }
    *to = 0;
    return to;
}

// The player's name out of the game's own texts, where an extra character's stands in place of the one it plays as
// (src/game/extra_characters.cpp). A name is a text of its own; its codes, all under a space, are left out.
static u8* name_put(u8* to, s32 player) {
    u8* name = func_800364DC_main((void*)mbCharNameMesTbl[GwPlayer[player].chr]);
    s32 i;

    if (name != NULL) {
        for (i = 0; name[i] != 0; i++) {
            if (name[i] >= ' ') {
                *to++ = name[i];
            }
        }
        func_800365E8_main(name);
    }
    *to = 0;
    return to;
}

static u8* number_put(u8* to, s32 number) {
    char digits[4];
    s32 at = 0;

    if (number >= 100) {
        digits[at++] = '0' + number / 100 % 10;
    }
    if (number >= 10) {
        digits[at++] = '0' + number / 10 % 10;
    }
    digits[at++] = '0' + number % 10;
    digits[at] = 0;
    return text_put(to, digits);
}

static s32 is_party_item(s32 item) {
    return item >= PARTY_ITEMS_FIRST && item < PARTY_ITEMS_END;
}

static const PartyItem* item_of(s32 item) {
    return &items[item - PARTY_ITEMS_FIRST];
}

// A bit for each that can be found.
static u32 items_found(void) {
    if ((GwSystem.playMode & MODE_STORY) || GwSystem.current_board_index >= BATTLE_ROYAL_BOARDS) {
        return 0;
    }
    return mp3_party_items_on();
}

static s32 is_found(s32 i) {
    return (items_found() >> i) & 1;
}

// The pictures.

// DataRead's answer for an item's file number.
void* party_item_file(s32 file) {
    const PartyItem* item;
    u32* data;
    s32 i;

    if (!is_party_item(file & 0xFF)) {
        return NULL;
    }
    item = item_of(file & 0xFF);
    data = HuMemMemoryAllocPerm(item->large_size * sizeof(u32));
    if (data != NULL) {
        for (i = 0; i < item->large_size; i++) {
            data[i] = item->large[i];
        }
    }
    return data;
}

// Where the game is about to read an item's file number from its table: past the table's end, the word that holds the
// item's.
u32 party_item_file_word(u32 from) {
    s32 item = (s32)(from - ITEM_FILE_FROM) / 4;

    if (!is_party_item(item)) {
        return from;
    }
    ITEM_FILE_WORD = ITEM_FILE | item;
    return ITEM_FILE_FROM + PARTY_ITEMS_FIRST * 4;
}

// A saved match can hold an item of another version, one this program doesn't have: its player loses it, and the ones
// after it move up.
static void unknown_items_drop(void) {
    s32 player;
    s32 i;

    for (player = 0; player < MB_MAX_PLAYERS; player++) {
        s8* held = GwPlayer[player].itemNo;
        s32 kept = 0;

        for (i = 0; i < ARRAY_COUNT(GwPlayer->itemNo); i++) {
            s32 item = held[i];

            if (item != ITEM_NONE && (is_party_item(item) || (item >= 0 && item <= ITEM_WACKY_WATCH))) {
                held[kept++] = item;
            }
        }
        while (kept < ARRAY_COUNT(GwPlayer->itemNo)) {
            held[kept++] = ITEM_NONE;
        }
    }
}

// A board's panels are made, at its start and after each minigame. Nothing used waits for a roll then.
void party_item_sprites_make(void) {
    s32 i;

    unknown_items_drop();
    dash_player = 0;
    custom_player = 0;
    warp_target = 0;
    for (i = 0; i < PARTY_ITEMS; i++) {
        sprites[i] = func_80055810_main((void*)items[i].small);
    }
    sprites_made = TRUE;
}

void party_item_sprites_kill(void) {
    s32 i;

    if (sprites_made) {
        for (i = 0; i < PARTY_ITEMS; i++) {
            HuSprKill(sprites[i]);
        }
        sprites_made = FALSE;
    }
}

s32 party_item_sprite(s32 item) {
    return is_party_item(item) ? sprites[item - PARTY_ITEMS_FIRST] : -1;
}

// The large picture of an item, shown in the middle of the screen while it is used.
typedef struct {
    s16 group;
    s16 sprite;
} ItemShown;

static ItemShown item_show(s32 item) {
    ItemShown shown;
    void* file = party_item_file(item);

    shown.sprite = func_80055810_main(file);
    DataClose(file);
    shown.group = HuSprGrpCreate(1, 5);
    func_80055024_main(shown.group, 0, shown.sprite, 0);
    HuSprPriSet(shown.group, 0, 0xA);
    HuSprAttrSet(shown.group, 0, 0x1000);
    func_80054904_main(shown.group, 0, 160, 76);
    HuSprScaleSet(shown.group, 0, 2.0f, 2.0f);
    HuAudFXPlay(SOUND_ITEM);
    return shown;
}

static void item_hide(ItemShown shown) {
    HuSprGrpKill(shown.group);
    HuSprKill(shown.sprite);
}

// Where they are found.

const char* party_item_name(s32 item) {
    return is_party_item(item) ? item_of(item)->name : NULL;
}

static const char* const game_item_names[] = {
    "Mushroom", "Skeleton Key", "Poison Mushroom", "Reverse Mushroom", "Cellular Shopper", "Warp Block",
    "Plunder Chest", "Bowser Phone", "Dueling Glove", "Lucky Lamp", "Golden Mushroom", "Boo Bell",
    "Boo Repellent", "Bowser Suit", "Magic Lamp", "Koopa Kard", "Barter Box", "Lucky Charm", "Wacky Watch",
};

// Any item's name, without the window's code before it.
static const char* any_name(s32 item) {
    if (is_party_item(item)) {
        return item_of(item)->name + sizeof(TEXT_CLEAR) - 1;
    }
    return item >= 0 && item < ARRAY_COUNT(game_item_names) ? game_item_names[item] : "";
}

static s32 pool_weight(s32 i) {
    if (!is_found(i)) {
        return 0;
    }
    switch (items[i].rarity) {
        case COMMON:
            return POOL_WEIGHT;
        case UNCOMMON:
            return POOL_WEIGHT / 2;
        default:
            return 0; // his rare item (func_800F7578_shared_board)
    }
}

// One of Toad's pool and these.
static s32 pool_pick(void) {
    s32 ours = 0;
    s32 pick;
    s32 i;

    for (i = 0; i < PARTY_ITEMS; i++) {
        ours += pool_weight(i);
    }
    if (ours == 0) {
        return D_80101A20_shared_board[MBRand((f32)TOAD_POOL)];
    }
    pick = MBRand((f32)(TOAD_POOL * POOL_WEIGHT + ours));
    if (pick < TOAD_POOL * POOL_WEIGHT) {
        return D_80101A20_shared_board[pick / POOL_WEIGHT];
    }
    pick -= TOAD_POOL * POOL_WEIGHT;
    for (i = 0; i < PARTY_ITEMS - 1 && pick >= pool_weight(i); i++) {
        pick -= pool_weight(i);
    }
    return PARTY_ITEMS_FIRST + i;
}

// The three Toad offers.
RECOMP_PATCH void func_800F74E4_shared_board(void) {
    s32 before = ITEM_NONE;
    s32 i;

    for (i = 0; i < 3; i++) {
        s32 item;

        do {
            // @recomp These with the game's eight.
            item = pool_pick();
        } while (item == before);
        D_80105630_shared_board[i] = item;
        before = item;
    }
}

// His rare item.
RECOMP_PATCH void func_800F7578_shared_board(void) {
    u8 rare[PARTY_ITEMS];
    s32 count = 0;
    s32 item;
    s32 i;

    for (i = 0; i < PARTY_ITEMS; i++) {
        if (is_found(i) && items[i].rarity == RARE) {
            rare[count++] = PARTY_ITEMS_FIRST + i;
        }
    }
    while (1) {
        // @recomp These with the game's four.
        s32 pick = MBRand((f32)(GAME_RARE + count));

        item = (pick >= GAME_RARE) ? rare[pick - GAME_RARE] : D_80101A40_shared_board[pick];
        if (item != ITEM_WACKY_WATCH) {
            break;
        }
        if (GwSystem.wackyWatchUsedState == WATCH_AVAILABLE) {
            GwSystem.wackyWatchUsedState = WATCH_ISSUED;
            break;
        }
    }
    D_80105630_shared_board[0] = item;
    D_80105634_shared_board = -1;
    D_8010565C_shared_board = item;
}

// Toad's shop. A board's shop has a row of up to seven items for the part of the game and the place its player is in, and
// one message with all their names. As a player comes in, party_shop_stock keeps the row's first ones and puts some of
// these after them, and party_shop_message writes the list for it. The row is the game's again at the next visit. A visit
// keeps its stock while the list is opened again.

#define SHOP_ROW 7
#define SHOP_GAMES 3 // of the game's own that stay
#define SHOP_OURS 2
#define SHOP_TEXT 512

NETPLAY_STATE static s8* shop_row; // the row changed, in the board's own table
NETPLAY_STATE static s8 shop_row_kept[SHOP_ROW];
NETPLAY_STATE static s8 shop_row_ours[SHOP_ROW];
NETPLAY_STATE static u8 shop_visited; // this visit's stock is chosen
NETPLAY_STATE static u8 shop_is_ours;
NETPLAY_STATE static u8 shop_text[SHOP_TEXT];

static const u8 shop_rarity_price[] = { 10, 15, 25 };

// A price, for the game's items too: its table ends before these.
static s32 shop_price(s32 item) {
    return is_party_item(item) ? shop_rarity_price[item_of(item)->rarity] : SHOP_PRICES[item];
}

// Where the game is about to read one, from 0x80100000 and the item: the address less the table's place in it.
u32 party_shop_price_word(u32 from) {
    NETPLAY_STATE static u8 price;
    s32 item = (s32)(from - ITEM_FILE_FROM);

    if (!is_party_item(item)) {
        return from;
    }
    price = shop_price(item);
    return (u32)&price - ((u32)SHOP_PRICES - ITEM_FILE_FROM);
}

// A player comes to a shop.
void party_shop_visit(void) {
    s32 i;

    if (shop_row != NULL) {
        for (i = 0; i < SHOP_ROW && shop_row[i] == shop_row_ours[i]; i++) {
        }
        if (i == SHOP_ROW) { // the board's code is still the one it was changed in
            for (i = 0; i < SHOP_ROW; i++) {
                shop_row[i] = shop_row_kept[i];
            }
        }
    }
    shop_row = NULL;
    shop_visited = FALSE;
    shop_is_ours = FALSE;
}

static s32 sold_weight(s32 i, s32 but) {
    return (is_found(i) && PARTY_ITEMS_FIRST + i != but) ? 3 - items[i].rarity : 0;
}

static s32 sold_pick(s32 but) {
    s32 total = 0;
    s32 pick;
    s32 i;

    for (i = 0; i < PARTY_ITEMS; i++) {
        total += sold_weight(i, but);
    }
    if (total == 0) {
        return ITEM_NONE;
    }
    pick = MBRand((f32)total);
    for (i = 0; i < PARTY_ITEMS - 1 && pick >= sold_weight(i, but); i++) {
        pick -= sold_weight(i, but);
    }
    return PARTY_ITEMS_FIRST + i;
}

// The row about to be shown: the shop's (0 Toad's, 1 Baby Bowser's), of its five.
void party_shop_stock(s8* rows, s32 shop, s32 stock) {
    s8* row = rows + (shop * 5 + stock) * SHOP_ROW;
    s32 before = ITEM_NONE;
    s32 count;
    s32 i;

    if (shop_visited) {
        return;
    }
    shop_visited = TRUE;
    if (shop != 0 || items_found() == 0) {
        return;
    }
    for (i = 0; i < SHOP_ROW; i++) {
        shop_row_kept[i] = row[i];
        shop_row_ours[i] = ITEM_NONE;
    }
    for (count = 0; count < SHOP_GAMES && row[count] != ITEM_NONE; count++) {
        shop_row_ours[count] = row[count];
    }
    for (i = 0; i < SHOP_OURS; i++) {
        s32 item = sold_pick(before);

        if (item == ITEM_NONE) {
            break;
        }
        shop_row_ours[count++] = item;
        before = item;
    }
    for (i = 0; i < SHOP_ROW; i++) {
        row[i] = shop_row_ours[i];
    }
    shop_row = row;
    shop_is_ours = TRUE;
}

// The list's message, or the game's own when none of these is in it.
s32 party_shop_message(s32 message) {
    s32 coins = GwPlayer[GwSystem.current_player_index].coin;
    u8* to = shop_text;
    s32 i;

    if (!shop_is_ours) {
        return message;
    }
    to = text_put(to, TEXT_CLEAR TEXT_FACE "Take your pick" TEXT_BANG "\n");
    for (i = 0; i < SHOP_ROW && shop_row_ours[i] != ITEM_NONE; i++) {
        s32 item = shop_row_ours[i];
        s32 price = shop_price(item);

        to = text_put(to, TEXT_FACE "\x1A\x0C");
        to = text_put(to, price <= coins ? TEXT_YELLOW : TEXT_PLAIN);
        to = text_put(to, item == ITEM_BAG ? "Item Bag" : any_name(item));
        to = text_put(to, TEXT_PLAIN "  ");
        to = number_put(to, price);
        to = text_put(to, "\r\n");
    }
    text_put(to, TEXT_FACE "\x1A\x0CWhat They Do\r\n" TEXT_FACE "\x1A\x0CLeave\r");
    return (s32)shop_text;
}

// What a COM player takes: one of these it can pay for with some to spare, now and then, as the times it presses, or 0
// for the game's own choice.
s32 party_shop_com(void) {
    s32 coins = GwPlayer[GwSystem.current_player_index].coin;
    s32 i;

    if (!shop_is_ours) {
        return 0;
    }
    for (i = 0; i < SHOP_ROW && shop_row_ours[i] != ITEM_NONE; i++) {
        if (is_party_item(shop_row_ours[i]) && shop_price(shop_row_ours[i]) + SHOP_COM_SPARE <= coins &&
            MBRand(100.0f) < SHOP_COM_PERCENT) {
            return i + 1;
        }
    }
    return 0;
}

// Their use.

// The one picked leaves its player's three.
static void item_spend(void) {
    s32 player = GwSystem.current_player_index;

    HuSprAttrSet(mbItemCursorGrpId, 0, 0x8000);
    GwPlayer[player].itemNo[D_80100F90_shared_board] = ITEM_NONE;
    MBItemRemoveEmpty(player);
    MBStatusShrink(-1);
    MBStatusItemDispSetAll(0);
    MBStatusGrow(-1);
}

// Says why one can't be used, which leaves it held.
static s32 item_refuse(const char* text) {
    HuSprAttrSet(mbItemCursorGrpId, 0, 0x8000);
    MBDlgResultWinExec((s32)text);
    HuSprAttrReset(mbItemCursorGrpId, 0, 0x8000);
    // The list goes on without what the game stopped as the item was picked.
    D_80102CB4_shared_board = D_80100F90_shared_board;
    omAddPrcObj(MBItemScaleEff_000F7218, 0x1005, 0, 0)->user_data = &D_80102CB4_shared_board;
    return 0;
}

static s32 party_item_use(void) {
    s32 item = GwPlayer[GwSystem.current_player_index].itemNo[D_80100F90_shared_board];

    return is_party_item(item) ? item_of(item)->use() : 0;
}

// For MBItemSel's call through a register.
s32 (*party_item_use_address(void))(void) {
    return party_item_use;
}

static s32 player_space(s32 player) {
    return MBMasuLinkMasuIdGet(GwPlayer[player].clink, GwPlayer[player].cidx);
}

// The number over the player again, as after two dice.
static void roll_show(s32 player, s32 roll) {
    HuPrcSleep(10);
    HuAudFXPlay(SOUND_DOUBLE);
    func_800DCD2C_shared_board(player, roll);
    func_800DBEC0_shared_board(player);
    func_800DB884_shared_board(player);
    HuPrcSleep(20);
}

// The roll, once the dice are done: the spaces to go.
s32 party_items_roll(s32 roll) {
    s32 player = GwSystem.current_player_index;
    s32 before = roll;

    if (roll <= 0) {
        return roll;
    }
    if (custom_player == player + 1) {
        custom_player = 0;
        roll = custom_roll;
    }
    if (dash_player == player + 1) {
        dash_player = 0;
        roll += DASH_SPACES;
    }
    if (roll != before) {
        roll_show(player, roll);
    }
    return roll;
}

// Dash Mushroom.

static s32 dash_mushroom_usable(void) {
    return custom_player == 0;
}

static s32 dash_mushroom_use(void) {
    ItemShown shown;

    item_spend();
    shown = item_show(ITEM_DASH_MUSHROOM);
    dash_player = GwSystem.current_player_index + 1;
    MBDlgResultWinExec((s32)(TEXT_CLEAR "This roll gets " TEXT_YELLOW "5 more spaces" TEXT_PLAIN TEXT_BANG TEXT_WAIT));
    item_hide(shown);
    return 1;
}

// Gold Flower.

static s32 gold_flower_use(void) {
    s32 player = GwSystem.current_player_index;
    s32 dice[GOLD_DICE];
    s32 total = 0;
    ItemShown shown;
    u8* to;
    s32 i;

    item_spend();
    shown = item_show(ITEM_GOLD_FLOWER);
    for (i = 0; i < GOLD_DICE; i++) {
        dice[i] = 1 + MBRand((f32)DIE_MOST);
        total += dice[i];
    }
    to = text_put(text, TEXT_CLEAR "The petals show " TEXT_YELLOW);
    to = number_put(to, dice[0]);
    to = text_put(to, TEXT_PLAIN TEXT_COMMA " " TEXT_YELLOW);
    to = number_put(to, dice[1]);
    to = text_put(to, TEXT_PLAIN " and " TEXT_YELLOW);
    to = number_put(to, dice[2]);
    to = text_put(to, TEXT_PLAIN TEXT_STOP "\nThat" TEXT_QUOTE "s " TEXT_YELLOW);
    to = number_put(to, total);
    text_put(to, " coins" TEXT_PLAIN TEXT_BANG TEXT_WAIT);
    MBDlgResultWinExec((s32)text);
    item_hide(shown);
    MBCoinChangeCreate(player, total);
    MBCoinTakeCreate(player, total);
    HuPrcSleep(30);
    return 1;
}

// The players' places.

typedef struct {
    u8 clink, cidx, nlink, nidx, blink, bidx, rev;
} Place;

static void place_read(Place* place, GW_PLAYER* player) {
    place->clink = player->clink;
    place->cidx = player->cidx;
    place->nlink = player->nlink;
    place->nidx = player->nidx;
    place->blink = player->blink;
    place->bidx = player->bidx;
    place->rev = player->rev & 1;
}

static void place_take(GW_PLAYER* player, Place* place) {
    player->clink = place->clink;
    player->cidx = place->cidx;
    player->nlink = place->nlink;
    player->nidx = place->nidx;
    player->blink = place->blink;
    player->bidx = place->bidx;
    player->rev = (player->rev & ~1) | place->rev;
}

// The players of the mask shrink into a puff of smoke, or grow out of one.
static void warp_puff(u32 moved, s32 out) {
    Object* puffs[MB_MAX_PLAYERS];
    s32 frame;
    s32 i;

    HuAudFXPlay(SOUND_WARP);
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        Object* model = GwPlayer[i].player_obj;

        if (!(moved & (1 << i))) {
            continue;
        }
        if (!out) {
            model->flags |= 2;
            MBModelDispOn(model);
        }
        puffs[i] = MBModelCreate(MODEL_PUFF, NULL);
        MBMotionSet(puffs[i], -1, 0);
        HuVecCopy3F(&puffs[i]->coords, &model->coords);
    }
    for (frame = 0; frame < WARP_FRAMES; frame++) {
        f32 gone = (f32)(out ? frame : WARP_FRAMES - 1 - frame) / (f32)WARP_FRAMES;

        for (i = 0; i < MB_MAX_PLAYERS; i++) {
            Object* model = GwPlayer[i].player_obj;

            if (moved & (1 << i)) {
                model->scale.x = 1.0f - gone;
                model->scale.y = 1.0f + gone;
                model->scale.z = 1.0f - gone;
                model->velocity.x += out ? 6.0f : -6.0f;
            }
        }
        HuPrcVSleep();
    }
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        Object* model = GwPlayer[i].player_obj;

        if (!(moved & (1 << i))) {
            continue;
        }
        MBModelKill(puffs[i]);
        if (out) {
            model->scale.x = 0.0f;
            model->scale.y = 0.0f;
            model->scale.z = 0.0f;
            model->flags &= ~2;
            MBModelDispOff(model);
        }
    }
}

// Each player goes to the place of the one that to has for it, all at once.
static void warp(const s8* to) {
    s32 current = GwSystem.current_player_index;
    Place places[MB_MAX_PLAYERS];
    u32 moved = 0;
    s32 i;

    func_800DCA64_shared_board(current); // the dice over the player
    func_800FC938_shared_board();        // an event that leaves the board comes back to the roll
    func_8004A0E0_main();                // the board moves again
    MBCameraFocusModeSet(0);
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        place_read(&places[i], &GwPlayer[i]);
        if (to[i] != i) {
            moved |= 1 << i;
            GwPlayer[i].stat |= PLAYER_STAT_SCALED;
        }
    }
    warp_puff(moved, TRUE);
    WipeCreateOut(0, 16);
    HuPrcSleep(16);
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        if (to[i] != i) {
            place_take(&GwPlayer[i], &places[to[i]]);
            MBPlayerPosMasuSet(i, player_space(i));
        }
    }
    func_800E9AF0_shared_board(&GwPlayer[current].player_obj->coords, 0);
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        MBPlayerPosFixSet(i, 1);
    }
    WipeCreateIn(0, 16);
    HuPrcSleep(16);
    warp_puff(moved, FALSE);
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        if (moved & (1 << i)) {
            GwPlayer[i].stat &= ~PLAYER_STAT_SCALED;
        }
    }
    MBPlayerVibrate(current, 3);
    HuPrcSleep(15);
    MBCameraFocusModeSet(1);
}

// The rest of a Warp Block's use (a board's IFUNC_WARP_BLOCK), once everyone has their place.
static void warp_end(void) {
    s32 current = GwSystem.current_player_index;
    s32 space = player_space(current);

    HuAudFXStop(func_800DC128_shared_board(current));
    func_800DC06C_shared_board(current);
    func_800DCD2C_shared_board(current, -1);
    MBMasuCurSet(space);
    MBMasuEventCall(space, EVENT_PASS);
    if (func_800FF834_shared_board() >= 0) {
        HuPrcSleep(-1);
    }
    func_800DAA40_shared_board(current);
}

// Warp Pipe.

// The players on another space than the one whose turn it is, as many as it returns.
static s32 players_elsewhere(s8* players) {
    s32 current = GwSystem.current_player_index;
    s32 count = 0;
    s32 i;

    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        if (i != current && player_space(i) != player_space(current)) {
            players[count++] = i;
        }
    }
    return count;
}

static s32 warp_pipe_usable(void) {
    s8 players[MB_MAX_PLAYERS];

    return players_elsewhere(players) != 0;
}

// The player whose turn it is goes to target's space.
static void pipe_to(s32 target) {
    s8 to[MB_MAX_PLAYERS];
    s32 i;

    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        to[i] = i;
    }
    to[GwSystem.current_player_index] = target;
    warp(to);
    text_put(name_put(text_put(text, TEXT_CLEAR "The pipe comes out at\n" TEXT_YELLOW), target),
             TEXT_PLAIN TEXT_QUOTE "s space" TEXT_BANG TEXT_WAIT);
    MBDlgResultWinExec((s32)text);
    warp_end();
}

static s32 warp_pipe_use(void) {
    s8 players[MB_MAX_PLAYERS];
    s32 count = players_elsewhere(players);
    ItemShown shown;

    if (count == 0) {
        return item_refuse(TEXT_CLEAR "Everyone is on your space" TEXT_STOP TEXT_WAIT);
    }
    item_spend();
    shown = item_show(ITEM_WARP_PIPE);
    HuPrcSleep(30);
    item_hide(shown);
    pipe_to(players[MBRand((f32)count)]);
    return 1;
}

// Super Warp Block.

// The player a Warp Block changes places with, for func_800EF0D8_shared_board: the one picked, or -1 for one drawn.
s32 party_warp_target(void) {
    s32 target = warp_target - 1;

    warp_target = 0;
    return target;
}

static void pick_show(s16 window, const char* title, const s8* players, s32 count, s32 at) {
    u8* to = text_put(text, title);
    s32 i;

    for (i = 0; i < count; i++) {
        to = text_put(to, i == at ? "\n" TEXT_YELLOW : "\n");
        to = name_put(to, players[i]);
        if (i == at) {
            to = text_put(to, TEXT_PLAIN);
        }
    }
    func_8005B43C_main(window, (s32)text, -1, -1);
}

// The others, as many as it returns.
static s32 players_other(s8* players) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        if (i != GwSystem.current_player_index) {
            players[count++] = i;
        }
    }
    return count;
}

// One of the players, or -1 when B is pressed. A COM player moves to com_target.
static s32 player_pick(const char* title, const s8* players, s32 count, s32 com_target) {
    s32 current = GwSystem.current_player_index;
    s32 pad = GwPlayer[current].pad;
    s32 com = MBPlayerComCheck(current) != 0;
    s32 wait = 0;
    s32 at = 0;
    s32 picked = -1;
    s16 window;

    window = func_80061188_main(-1, 84, 72, 152, 32 + 16 * count, 0);
    pick_show(window, title, players, count, at);
    func_80061388_main(window); // opens it
    while (1) {
        s32 move = 0;
        u32 pressed;

        HuPrcVSleep();
        if (com) {
            if (++wait % 20 != 0) {
                continue;
            }
            move = players[at] != com_target;
            pressed = move ? 0 : PAD_A;
        } else {
            pressed = D_800C9520_main[pad];
            if (D_800D0590_main[pad] & PAD_DOWN) {
                move = 1;
            } else if (D_800D0590_main[pad] & PAD_UP) {
                move = count - 1;
            }
        }
        if (pressed & PAD_A) {
            HuAudFXPlay(SOUND_ACCEPT);
            picked = players[at];
            break;
        }
        if (pressed & PAD_B) {
            HuAudFXPlay(SOUND_BACK);
            break;
        }
        if (move != 0) {
            HuAudFXPlay(SOUND_MOVE);
            at = (at + move) % count;
            pick_show(window, title, players, count, at);
        }
    }
    func_80061A5C_main(window, 0); // closes it
    func_8005F364_main(window);
    return picked;
}

static s32 super_warp_block_use(void) {
    s8 players[MB_MAX_PLAYERS];
    s32 count = players_other(players);
    s32 target;

    HuSprAttrSet(mbItemCursorGrpId, 0, 0x8000);
    target = player_pick(TEXT_CLEAR "Trade places with" TEXT_ASK, players, count,
                         MBPlayerComCheck(GwSystem.current_player_index) ? func_800EF0D8_shared_board(TRUE) : -1);
    HuSprAttrReset(mbItemCursorGrpId, 0, 0x8000);
    if (target < 0) {
        return 0;
    }
    warp_target = target + 1;
    target = MBItemWarpBlockExec();
    warp_target = 0;
    return target;
}

// Custom Dice Block.

static void roll_pick_show(s16 window, s32 roll) {
    u8* to = text_put(text, TEXT_CLEAR "Pick your roll" TEXT_STOP "\n     " TEXT_YELLOW);

    to = number_put(to, roll);
    text_put(to, TEXT_PLAIN);
    func_8005B43C_main(window, (s32)text, -1, -1);
}

static void to_roll_text(s32 roll) {
    u8* to = text_put(text, TEXT_CLEAR "Hit the dice" TEXT_COMMA " and you go\n" TEXT_YELLOW);

    to = number_put(to, roll);
    text_put(to, roll == 1 ? " space" TEXT_PLAIN TEXT_BANG TEXT_WAIT : " spaces" TEXT_PLAIN TEXT_BANG TEXT_WAIT);
}

static s32 custom_dice_block_usable(void) {
    return custom_player == 0 && dash_player == 0;
}

static s32 custom_dice_block_use(void) {
    s32 current = GwSystem.current_player_index;
    s32 pad = GwPlayer[current].pad;
    s32 com = MBPlayerComCheck(current) != 0;
    s32 com_roll = 6 + MBRand(5.0f);
    s32 roll = 1;
    s32 wait = 0;
    s32 picked = 0;
    ItemShown shown;
    s16 window;

    HuSprAttrSet(mbItemCursorGrpId, 0, 0x8000);
    window = func_80061188_main(-1, 96, 84, 128, 48, 0);
    roll_pick_show(window, roll);
    func_80061388_main(window);
    while (1) {
        s32 move = 0;
        u32 pressed;

        HuPrcVSleep();
        if (com) {
            if (++wait % 12 != 0) {
                continue;
            }
            move = roll != com_roll;
            pressed = move ? 0 : PAD_A;
        } else {
            pressed = D_800C9520_main[pad];
            if (D_800D0590_main[pad] & PAD_UP) {
                move = 1;
            } else if (D_800D0590_main[pad] & PAD_DOWN) {
                move = DIE_MOST - 1;
            }
        }
        if (pressed & PAD_A) {
            HuAudFXPlay(SOUND_ACCEPT);
            picked = 1;
            break;
        }
        if (pressed & PAD_B) {
            HuAudFXPlay(SOUND_BACK);
            break;
        }
        if (move != 0) {
            HuAudFXPlay(SOUND_MOVE);
            roll = (roll - 1 + move) % DIE_MOST + 1;
            roll_pick_show(window, roll);
        }
    }
    func_80061A5C_main(window, 0);
    func_8005F364_main(window);
    HuSprAttrReset(mbItemCursorGrpId, 0, 0x8000);
    if (!picked) {
        return 0;
    }
    item_spend();
    shown = item_show(ITEM_CUSTOM_DICE_BLOCK);
    custom_player = current + 1;
    custom_roll = roll;
    to_roll_text(roll);
    MBDlgResultWinExec((s32)text);
    item_hide(shown);
    return 1;
}

// What the boards' own choices see in an item's place. They don't know these, and read what an item is worth from
// tables that end before them: their player's own are out of sight, and another's is one of the game's worth as much.

static s32 stand_in(s32 item, s32 own) {
    if (own) {
        return ITEM_NONE;
    }
    return item_of(item)->rarity == RARE ? ITEM_LUCKY_CHARM : ITEM_MUSHROOM;
}

// A COM player's item for the turn, as its place of the three, or -1.
RECOMP_PATCH s32 MBComItemDecide(void) {
    s32 player = GwSystem.current_player_index;
    s32 behind = BoardPlayerRankCalc(player) >= 2;
    s8 held[MB_MAX_PLAYERS][3];
    s32 choice;
    s32 i;
    s32 j;

    // @recomp
    if (!(GwSystem.cur_player_used_item & 1)) {
        for (i = 0; i < 3; i++) {
            s32 item = GwPlayer[player].itemNo[i];
            const PartyItem* ours;
            s32 percent;

            if (!is_party_item(item)) {
                continue;
            }
            ours = item_of(item);
            percent = behind ? ours->com_percent_behind : ours->com_percent;
            if (percent != 0 && (ours->usable == NULL || ours->usable()) && MBRand(100.0f) < percent) {
                return i;
            }
        }
    }
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        for (j = 0; j < 3; j++) {
            held[i][j] = GwPlayer[i].itemNo[j];
            if (is_party_item(held[i][j])) {
                GwPlayer[i].itemNo[j] = stand_in(held[i][j], i == player);
            }
        }
    }
    choice = D_80102BC4_shared_board();
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        for (j = 0; j < 3; j++) {
            GwPlayer[i].itemNo[j] = held[i][j];
        }
    }
    return choice;
}

// The item list's descriptions, with these after the game's last: the ones to be found, and one held.

static s32 description_text(s32 item) {
    return is_party_item(item) ? (s32)item_of(item)->text : D_801010F8_shared_board[item];
}

static s32 description_face(s32 item) {
    return D_80101148_shared_board[is_party_item(item) ? 0 : item];
}

static void description_show(s16 window, s32 item) {
    s32 face = description_face(item);

    func_8005D294_main(window);
    func_8005B43C_main(window, description_text(item), -1, -1);
    if (is_party_item(item)) {
        s32 face_file = D_800A25D0_main[face];

        D_800A25D0_main[face] = ITEM_FILE | item;
        func_80061934_main(window, face);
        D_800A25D0_main[face] = face_file;
    } else {
        func_80061934_main(window, face);
    }
}

RECOMP_PATCH void MBItemDesc_000F7E1C(void) {
    s16 size[2];
    s16 window;
    s32 player = (s32)HuPrcCurrentGet()->user_data;
    s32 pad = GwPlayer[player].pad;
    u8 list[DESCRIPTIONS + PARTY_ITEMS + 1];
    s32 count = DESCRIPTIONS;
    s32 held = 0;
    s32 at = 0;
    s32 i;

    if (D_80100F90_shared_board != -1 && GwPlayer[player].itemNo[D_80100F90_shared_board] != ITEM_NONE) {
        held = GwPlayer[player].itemNo[D_80100F90_shared_board];
    }
    // @recomp
    for (i = 0; i < DESCRIPTIONS; i++) {
        list[i] = i;
    }
    for (i = 0; i < PARTY_ITEMS; i++) {
        if (is_found(i) || held == PARTY_ITEMS_FIRST + i) {
            list[count++] = PARTY_ITEMS_FIRST + i;
        }
    }
    for (i = 0; i < count; i++) {
        if (list[i] == held) {
            at = i;
        }
    }
    func_800604A8_main(size, 0x3E00, 0x3E0A);
    window = func_80061188_main(description_face(list[at]), 0xA0 - (size[0] / 2), 0x3C, size[0], size[1], 0);
    func_8005FBF8_main(window, 1, 0xBC, 0xE7);
    if (is_party_item(list[at])) {
        description_show(window, list[at]);
    } else {
        func_8005B43C_main(window, description_text(list[at]), -1, -1);
    }
    func_80061388_main(window);
    D_801010D4_shared_board = func_800E210C_shared_board(0x10, 0xA0, 0);
    D_801010D8_shared_board = func_800E210C_shared_board(0x11, 0xAE, 0);
    D_801010DC_shared_board = func_800E210C_shared_board(4, 0xBC, 0);
    while (!(D_800C9520_main[pad] & B_BUTTON)) {
        if (D_800D0590_main[pad] & R_CBUTTONS) {
            at = (at + 1) % count;
            description_show(window, list[at]);
        }
        if (D_800D0590_main[pad] & L_CBUTTONS) {
            at = (at + count - 1) % count;
            description_show(window, list[at]);
        }
        HuPrcVSleep();
    }
    MBHelpWinKill(D_801010D4_shared_board);
    MBHelpWinKill(D_801010D8_shared_board);
    MBHelpWinKill(D_801010DC_shared_board);
    func_80061A5C_main(window, 0);
    func_8005F364_main(window);
    omDelPrcObj(NULL);
}
