// The skips that are the game's own work (src/game/skips.cpp has the options, us.toml the hooks).
//
// - Board Introduction: a Battle Royal board starts with the first star's place, then its first turn (MBOvlCallInit).
// - Quick Bank: passing a bank pays the 5 coins as the player walks on, and a box shows for a moment what the bank then
//   holds. A Koopa Kard still asks, and landing on a bank is as ever.
// - Quick Shop: no stop at all when nothing can be bought (the last turn, no room, fewer than 5 coins), and otherwise
//   straight to the items. Leaving those leaves the shop. A computer player still answers the question in its box, which
//   is where it decides.
// - Quick Boo: what Boo says besides the two questions is left out. The box that tells a player being robbed how to
//   chase Boo away stays.
// - Quick Game Guy: he says one line, on his space or for a Lucky Charm, and his minigames' welcomes are their names.
// - Quick Doors: a locked door says nothing to a player without a Skeleton Key, and only asks one who has it.
//
// The six Battle Royal boards have their own copies of these events, with the same messages. None of it changes how
// fast the game runs. In an online match every copy goes by the host's options.

#include "patches.h"
#include "overlays/ovl_80_shared_board/105D50.h"
#include "overlays/ovl_80_shared_board/10C230.h"
#include "overlays/ovl_80_shared_board/F5E80.h"
#include "overlays/ovl_80_shared_board/106A50.h"
#include "overlays/ovl_80_shared_board/F5070.h"

u32 mp3_skips_on(void); // a bit for each of these
#define SKIP_BOARD_INTRO 1
#define QUICK_BANK 2
#define QUICK_SHOP 4
#define QUICK_BOO 8
#define QUICK_GAME_GUY 16
#define QUICK_DOORS 32

#define BANK_COINS 5
#define COINS_LOST_SOUND 0x10A
#define BANK_TOTAL_FRAMES 45
#define SHOP_CHEAPEST 5
#define WINDOW_LEFT_OUT -2

// The messages. Toad's shop and Baby Bowser's have theirs at the same places of two groups.
#define SHOP_TOAD 0x3B00
#define SHOP_BABY_BOWSER 0x3D00
#define SHOP_ENTER 0
#define SHOP_GOODBYE 4
#define BOO_FIRST 0x6200
#define BOO_NO_COINS 0x6201
#define BOO_FROM_WHOM 0x6204
#define BOO_COINS_FROM_LAST 0x620D
#define BOO_RESULT_FIRST 0x6210
#define BOO_RESULT_LAST 0x6214
#define GAME_GUY_COINS 0x2F00
#define GAME_GUY_NO_COINS 0x2F01
#define GAME_GUY_LEAVES 0x2F02
#define DOOR_QUESTION 0x4103
#define DOOR_OPENS 0x4104
#define DOOR_NO_KEY 0x4106

// The game's text codes.
#define TEXT_CLEAR "\x0B"
#define TEXT_YELLOW "\x07\x0F"
#define TEXT_PLAIN "\x16\x19"
#define TEXT_GREEN "\x05\x0F"
#define TEXT_FACE "\x1A\x1A\x1A\x1A" // past a window's face
#define TEXT_COMMA "\x82"
#define TEXT_BANG "\xC2"
#define TEXT_ASK "\xC3"
#define TEXT_QUOTE "\x5C" // an apostrophe
#define TEXT_WAIT "\x19\xFF" // until A is pressed

extern s16 mbDlgWinId;
extern s16 D_800D6A48_main;
s32 func_800DCD9C_shared_board(s32);
void MBSaveInit_0010C9A4(void);
void func_800ECF9C_shared_board(s32);

NETPLAY_STATE static u8 shop_asked;
NETPLAY_STATE static u8 bank_text[32];

// The players in a random order, each with the 10 coins the introduction's dice give.
static void random_order(void) {
    GW_PLAYER player;
    s32 i;

    for (i = MB_MAX_PLAYERS - 1; i > 0; i--) {
        s32 other = rand8() % (i + 1);

        player = GwPlayer[i];
        GwPlayer[i] = GwPlayer[other];
        GwPlayer[other] = player;
    }
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        MBPlayerCoinAdd(i, 10);
    }
}

// A board's overlays are called last first. The introduction is the board's opening (0x53: the title, the rules and the
// dice for the order). The board's event 1, which sets the board up, and its event 4, the guide showing where the first
// star is, stay.
RECOMP_PATCH void MBOvlCallInit(void) {
    s32 skipped = FALSE;

    D_800CD2A0_main.unk_02 = 1;
    mbovlhisidx = 0;

    if (GWBoardFlagCheck(1) == 0) {
        if (GwSystem.current_board_index != 6) {
            MBOvlCall(-2, 4, 0x192);
            // @recomp A Battle Royal board without its introduction.
            skipped = (mp3_skips_on() & SKIP_BOARD_INTRO) != 0;
            if (!skipped) {
                MBOvlCall(0x53, 0, 0x192);
            }
        } else {
            MBOvlCall(0x54, 0, 0x192);
        }
        MBOvlCall(-2, 1, 0x192);
    }

    MBSaveInit_0010C9A4();
    if (skipped) {
        random_order();
    }
    func_800ECF9C_shared_board(GwSystem.message_speed);
    _ClearFlag(0xC);
    D_800D6A48_main = 0;
}

static u8* text_put(u8* to, const char* text) {
    while (*text != 0) {
        *to++ = *text++;
    }
    *to = 0;
    return to;
}

// A box with what the bank holds, for a moment, as the player walks on.
static void bank_total_process(void) {
    s16 window = func_80061188_main(-1, 104, 68, 112, 30, 0);

    func_8005B43C_main(window, (s32)bank_text, -1, -1);
    func_80061388_main(window);
    HuPrcSleep(BANK_TOTAL_FRAMES);
    func_80061A5C_main(window, 0);
    func_8005F364_main(window);
    omDelPrcObj(NULL);
}

static void bank_total_show(void) {
    u8* to = text_put(bank_text, TEXT_CLEAR "Bank  " TEXT_YELLOW);
    char digits[6];
    s32 total = GwSystem.bank_coins;
    s32 at = sizeof(digits) - 1;

    digits[at] = 0;
    do {
        digits[--at] = '0' + total % 10;
        total /= 10;
    } while (total > 0 && at > 0);
    text_put(text_put(to, &digits[at]), TEXT_PLAIN);
    omAddPrcObj(bank_total_process, 0x4001, 0x800, 0);
}

// Whether the bank just passed is paid without its event.
s32 quick_bank(void) {
    s32 player = GwSystem.current_player_index;
    s32 coins;

    if (!(mp3_skips_on() & QUICK_BANK) || func_800DCD9C_shared_board(player) <= 0 ||
        MBItemFind(player, ITEM_KOOPA_KARD) != -1) {
        return FALSE;
    }
    coins = GwPlayer[player].coin < BANK_COINS ? GwPlayer[player].coin : BANK_COINS;
    if (coins > 0) {
        GwSystem.bank_coins += coins;
        MBCoinChangeCreate(player, -coins);
        // All at once: counted off one by one as the player walks on, they were still there to buy a star with on the
        // space after the bank.
        MBPlayerCoinAdd(player, -coins);
        HuAudFXPlay(COINS_LOST_SOUND);
        bank_total_show();
    }
    return TRUE;
}

// Whether the shop just reached is walked past. One called with a Cellular Shopper is not: it says why it sells nothing.
s32 quick_shop(void) {
    s32 player = GwSystem.current_player_index;

    shop_asked = FALSE;
    return (mp3_skips_on() & QUICK_SHOP) && GwSystem.forceShopHost == 0 &&
           (GwSystem.current_turn == GwSystem.total_turns || MBItemFindEmpty(player) == -1 ||
            GwPlayer[player].coin < SHOP_CHEAPEST);
}

// Whether a message's box is left out. The functions for the box last opened then have none to act on.
s32 quick_message(s32 message) {
    u32 skips = mp3_skips_on();
    s32 group = message & 0xFF00;
    s32 out = FALSE;

    if ((u32)message >= 0x10000) {
        return FALSE; // words by address
    }
    if ((skips & QUICK_SHOP) && (group == SHOP_TOAD || group == SHOP_BABY_BOWSER)) {
        s32 com = GwPlayer[GwSystem.current_player_index].stat & 1;

        out = (message & 0xFF) == SHOP_GOODBYE || ((message & 0xFF) == SHOP_ENTER && !com);
    } else if ((skips & QUICK_BOO) && group == BOO_FIRST) {
        out = (message >= BOO_NO_COINS && message <= BOO_COINS_FROM_LAST && message != BOO_FROM_WHOM) ||
              (message >= BOO_RESULT_FIRST && message <= BOO_RESULT_LAST);
    } else if ((skips & QUICK_GAME_GUY) && message == GAME_GUY_LEAVES) {
        out = TRUE;
    } else if (skips & QUICK_DOORS) {
        out = message >= DOOR_OPENS && message <= DOOR_NO_KEY;
    }
    if (out) {
        mbDlgWinId = WINDOW_LEFT_OUT;
    }
    return out;
}

// The answer to the one question left out, a shop's: in, and after its items, out.
s32 quick_answer(void) {
    s32 answer = shop_asked ? 1 : 0;

    shop_asked = TRUE;
    return answer;
}

// The words a box opens with: a shorter message for some, and the message itself for the rest.
s32 quick_words(s32 message) {
    u32 skips = mp3_skips_on();

    if ((skips & QUICK_GAME_GUY) && message == GAME_GUY_COINS) {
        return (s32)(TEXT_CLEAR TEXT_FACE "All your coins are at stake" TEXT_BANG TEXT_WAIT);
    }
    if ((skips & QUICK_GAME_GUY) && message == GAME_GUY_NO_COINS) {
        return (s32)(TEXT_CLEAR TEXT_FACE "No coins" TEXT_COMMA " no game" TEXT_BANG TEXT_WAIT);
    }
    if ((skips & QUICK_DOORS) && message == DOOR_QUESTION) {
        return (s32)(TEXT_CLEAR TEXT_FACE "Use the key" TEXT_ASK "\n" TEXT_FACE "\x1A\x0COpen It\r\n" TEXT_FACE
                                "\x1A\x0C" "Don" TEXT_QUOTE "t Open It\r\n" TEXT_FACE "\x1A\x0CView Map\r");
    }
    return message;
}

// The welcome of one of Game Guy's minigames (0 to 3, in their overlays' order), or 0 for its own.
s32 game_guy_welcome(s32 game) {
    static char* const names[] = {
        TEXT_CLEAR TEXT_GREEN "Roulette" TEXT_PLAIN TEXT_BANG TEXT_WAIT,
        TEXT_CLEAR TEXT_GREEN "Lucky 7" TEXT_PLAIN TEXT_BANG TEXT_WAIT,
        TEXT_CLEAR TEXT_GREEN "Magic Boxes" TEXT_PLAIN TEXT_BANG TEXT_WAIT,
        TEXT_CLEAR TEXT_GREEN "Sweet Surprise" TEXT_PLAIN TEXT_BANG TEXT_WAIT,
    };

    return (mp3_skips_on() & QUICK_GAME_GUY) ? (s32)names[game] : 0;
}
