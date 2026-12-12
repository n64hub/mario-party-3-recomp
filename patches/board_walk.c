// A player's walk from space to space on a board, with no stop at each space.
//
// The board's walk (MBMain, the decomp's 10C230.c) moves the player one space at a time with MBPlayerPosMoveSet(player,
// n): n is 5, 10 or 15 for a walk at the Fast, Normal and Slow message speeds, 7, 15 or 30 for a jump. It starts a
// mover and waits for it. The game's mover (func_800ED290_shared_board) sets the player n times, at 1/n of the way to
// 2/n and so on to the space, sleeping after each, then wakes once more only to end. The walk goes on when it has
// ended, so a hop takes n + 1 of the game's frames and the player stands still on the space for the last of them: at
// Fast, five frames of walking and one still, at every space. At 30 frames a second on a console that is a short pause
// within the walk. Here the frames drawn between the game's own make the walk smooth, and the still frame stands out:
// the player, and the camera following them, stop on every space for a moment, the walk choppy (Rainbow Castle's
// players walking after their dice, on Fast, held two of every twelve frames at 60).
//
// The mover here sets the player n + 1 times instead, at 1/(n + 1) of the way to 2/(n + 1) and so on, and ends where
// it set the last instead of sleeping first: the player moves on every frame of the hop and reaches the space on the
// frame the game's mover ended, so the walk takes as long as it did, its sounds and the events at each space come on
// the same frames, and the player's walk cycle is the game's. A jump's arc (the velocity the walk sets before it) lands
// about n + 1 frames after it starts, now as the player reaches the space rather than a frame after.
//
// The other movers MBPlayerPosMoveCreate starts (a board's own events) are the game's.

#include "patches.h"
#include "overlays/ovl_80_shared_board/1006F0.h"
#include "overlays/ovl_80_shared_board/105D50.h"
#include "overlays/ovl_80_shared_board/FA250.h"
#include "overlays/ovl_80_shared_board/EC3B0.h"
#include "overlays/ovl_80_shared_board/10C230.h"
#include "overlays/ovl_80_shared_board/101840.h"

// A space's place for a player on it (1006F0.c's, which no header declares).
void MBMasuPosGet(s16 playerNo, s16 spaceIdx, Vec* out);

// The game's mover's data (1006F0.c's UnkProcess).
typedef struct {
    Vec from;
    Vec to;
    Vec* out;
    s32 steps;
} WalkMove;

static void walk_mover(void) {
    WalkMove* move = HuPrcCurrentGet()->user_data;
    s32 steps = move->steps;
    s32 step;

    for (step = 1;; step++) {
        Vec v;

        HuVecSubtract(&v, &move->to, &move->from);
        HuVecMulScalar(&v, (f32)step / (f32)steps, &v);
        HuVecAdd(move->out, &v, &move->from);
        if (step >= steps) {
            break;
        }
        HuPrcVSleep();
    }
    omDelPrcObj(NULL);
}

RECOMP_PATCH void MBPlayerPosMoveSet(s16 playerNo, s32 interpolationFrameTotal) {
    Vec from;
    Vec to;
    GW_PLAYER* player = MBPlayerGet(playerNo);
    Process* process;
    WalkMove* move;

    MBMasuPosGet(playerNo, MBMasuLinkMasuIdGet(player->clink, player->cidx), &from);
    MBMasuPosGet(playerNo, MBMasuLinkMasuIdGet(player->nlink, player->nidx), &to);
    MBVecDirGet(&from, &to, &player->player_obj->rot);
    // @recomp The game's mover (MBPlayerPosMoveCreate) at the game's priority, over a step more.
    process = omAddPrcObj(walk_mover, 0x4002, 0, 0x50);
    move = HuMemMemoryAlloc(process->heap, sizeof(WalkMove));
    process->user_data = move;
    move->from = from;
    move->to = to;
    move->out = &player->player_obj->coords;
    move->steps = interpolationFrameTotal + 1;
    HuPrcChildLink(HuPrcCurrentGet(), process);
    HuPrcChildWait();
}
