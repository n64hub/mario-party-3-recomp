// The skips that are the game's own work (src/game/skips.cpp has the options, us.toml the hooks).
//
// - Board Introduction: a Battle Royal board starts with the first star's place, then its first turn (MBOvlCallInit).
//
// None of it changes how fast the game runs. In an online match every copy goes by the host's options.

#include "patches.h"
#include "overlays/ovl_80_shared_board/105D50.h"
#include "overlays/ovl_80_shared_board/10C230.h"

u32 mp3_skips_on(void); // a bit for each of these
#define SKIP_BOARD_INTRO 1

extern s16 D_800D6A48_main;
void MBSaveInit_0010C9A4(void);
void func_800ECF9C_shared_board(s32);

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
