// The COM label under a computer player's face, on their panel on a board, while the panels show items.
//
// A panel is a group of sprites (106A50.c), each placed from the panel's middle: COM, the group's sprite 9, at -20, 14
// from it. When a player opens their items, every panel closes (MBStatusShrink), changes to show the items big, and
// opens again (MBStatusGrow). Once open, the game places the panel's sprites on the screen instead, so that a hand can
// take an item off it, with func_800F6A88_shared_board(group, 0), and back from its middle, with 2, as it closes. It
// gives the face and the items their places on the screen, but leaves COM's as it was. So COM goes to -20, 14 on the
// screen, up at its left edge: past the edge at 4:3, where a computer's panel just loses its label, but in a wide
// window, where the panels at the right are moved out to its side (lib/mario-party-engine/src/hud.cpp), theirs came
// into the picture, on the first player's panel.
//
// Here COM is placed with the rest, both times, and stays on its own panel.

#include "patches.h"
#include "game/board.h"
#include "overlays/ovl_80_shared_board/106A50.h"

#define COM 9
#define COM_X -20 // from the panel's middle
#define COM_Y 14
#define MIDDLE_X 56 // the panel's middle from its corner, as MBStatusGrow has it
#define MIDDLE_Y 19

extern s16 PlayerBoardStatusRootPosition[8][2];

RECOMP_PATCH void func_800F6A88_shared_board(s16 group, u16 from_middle) {
    s32 i;

    HuSprGrpData[group]->unk_08 = from_middle;
    // @recomp COM's place, for a panel showing items (the game changes other groups this way too).
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        if (mbStatusData[i].uiUpdatePaused == TRUE && mbStatusData[i].playerIndex == group) {
            s16 x = COM_X;
            s16 y = COM_Y;

            if (from_middle == 0) {
                x += PlayerBoardStatusRootPosition[i][0] + MIDDLE_X;
                y += PlayerBoardStatusRootPosition[i][1] + MIDDLE_Y;
            }
            func_80054904_main(group, COM, x, y);
        }
    }
}
