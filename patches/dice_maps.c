// View Map (R) and Board (Z) at a Mushroom's second dice block, and a Golden Mushroom's second and third.
//
// The window under a turn's dice block names both, and stays up until the last block is hit. The game lets them open
// while mbCameraBtnF is set, which it is as the window comes up, and clears it as a block is hit (func_800DCDD4), but
// never sets it again for the block after it: there R and Z did nothing.
//
// The maps couldn't open there either: both take the numbers rolled so far off the screen on the way in
// (func_800DBEC0), and put back only the number of the block they opened at (func_800DB884), which has none yet. The
// first block's stayed gone, and adding the numbers up then moved sprites that weren't there.
//
// Here the flag is set again as the next block comes, and leaving a map puts back every number rolled before it.

#include "patches.h"
#include "game/board.h"
#include "overlays/ovl_80_shared_board/EE660.h"

#define DICE_NOBODY 4      // rolls with no window under it and no pad: Bowser, for his Bomb
#define SPRITE_OFF 0x8000

extern u8 D_8010570E_shared_board;           // the turn's dice blocks: 1, 2 or 3
extern u8 D_801057D8_shared_board;           // the block is shown
extern s16 D_80100D94_shared_board[3][2];    // where each block's number goes once rolled

void func_800DE9B8_shared_board_000F25D8(s32 player, s32 roll, s32 x, s32 y); // places a number, one digit or two
void dice_row_place(s32 player); // patches/dice_number.c

// A turn's next block: called as a number leaves its place over the player, for the next block and after the last one.
RECOMP_PATCH void func_800DBE6C_shared_board(s32 arg0) {
    UnkDiceRelated* dice = &D_800CDBD0_main[arg0];

    if (dice->omObj != NULL) {
        omDelObj(dice->omObj);
        dice->omObj = NULL;
    }
    // @recomp The number goes to its place in the row next, which stands over the player at the map's edges too.
    if (arg0 != DICE_NOBODY && D_8010570E_shared_board > 1) {
        dice_row_place(arg0);
    }
    // @recomp The maps again, until this next block is hit.
    if (arg0 != DICE_NOBODY && dice->rollValueIdx + 1 < D_8010570E_shared_board) {
        mbCameraBtnF = 1;
    }
}

// The number of a block hit before this one, as it was: made by the game's own func_800DB6A8, which makes the current
// block's, then given its digits, its size and its place.
static void rolled_number_restore(s32 player, s32 roll) {
    UnkDiceRelated* dice = &D_800CDBD0_main[player];
    s8 current = dice->rollValueIdx;
    s8 made = dice->unk_0B;
    s16 group;

    dice->rollValueIdx = roll;
    func_800DB6A8_shared_board(player);
    dice->rollValueIdx = current;
    dice->unk_0B = made;

    group = dice->sprites[roll];
    func_80055140_main(group, 0, dice->rollValue[roll] % 10, 0);
    func_800550F4_main(group, 0, 1);
    func_80055140_main(group, 1, dice->rollValue[roll] / 10, 0);
    func_800550F4_main(group, 1, 1);
    HuSprScaleSet(group, 0, 0.5f, 0.5f);
    HuSprScaleSet(group, 1, 0.5f, 0.5f);
    HuSprAttrReset(group, 0, SPRITE_OFF);
    func_800DE9B8_shared_board_000F25D8(player, roll, D_80100D94_shared_board[roll][0],
                                        D_80100D94_shared_board[roll][1]);
}

// Both maps show the block again on the way out.
RECOMP_PATCH void func_800DC08C_shared_board(s32 arg0) {
    UnkDiceRelated* dice = &D_800CDBD0_main[arg0];
    s32 i;

    if (D_801057D8_shared_board != 0) {
        if (dice->unk_16 != -1) {
            func_8001C258_main(dice->unk_16, 4, 0);
        }
    }
    // @recomp The numbers of the blocks before it too.
    for (i = 0; i < dice->rollValueIdx; i++) {
        if (dice->sprites[i] == -1 && dice->rollValue[i] != 0) {
            rolled_number_restore(arg0, i);
        }
    }
}
