// The roll, the steps left and an item handed over, over the player at a map's edges too.
//
// The game puts the number at the screen's middle, 24 up at zoom 1 (func_800DB884 makes it, func_800DAF1C keeps it
// there each frame), as its camera stands on the player. Near the map's edge the camera is held back (MBBackPosClamp),
// sooner in a wider window (patches/background.c), and the player walks on away from the middle, where the number
// stayed. Here it moves off the middle by as much as the edge holds the camera back from the player, which is nothing
// wherever the camera reaches them. The rest of both functions is the game's. The row a Mushroom's numbers wait in moves
// the same way (dice_row_place, called by patches/dice_maps.c).
//
// An item shown over the player is a sprite the game puts at (160, 90) by the same reasoning: a shop's, its Item Bag and
// each item knocked out of it, a hidden block's and the one a computer player gets for an Item minigame not shown.
// us.toml's hooks call item_over_player right after the game has placed each, to move it off the middle as the number.

#include "patches.h"
#include "game/board.h"
#include "math.h"
#include "overlays/ovl_80_shared_board/EE660.h"
#include "overlays/ovl_80_shared_board/10C230.h"
#include "overlays/ovl_80_shared_board/FA250.h"

extern f32 D_80101250_shared_board; // the board's zoom
extern f32 D_8010341C_shared_board; // the scale the camera's place is kept at
extern f32 D_80105708_shared_board; // the dice block's height above its player
extern u8 D_8010570F_shared_board;  // the dice block's kind
extern s16 D_80100D94_shared_board[3][2]; // where each block's number goes once rolled

u16 MBBackPosClamp_000FA6E4(Vec2f* arg0, f32 arg1);
void func_800DB318_shared_board_000EEF38(omObjData* arg0); // the number of a big or plain block, put over the player
void func_800DE9B8_shared_board_000F25D8(s32 player, s32 roll, s32 x, s32 y); // places a number, one digit or two

static s32 nearest(f32 value) {
    return value < 0.0f ? (s32)(value - 0.5f) : (s32)(value + 0.5f);
}

// Where the camera would stand for a place on the board, before the map's edges hold it (MBCameraPos3DSet's sum).
static void camera_target(Vec* pos, Vec2f* target) {
    Vec at;
    f32 halfW = 320.0f / (2.0f * D_8010341C_shared_board);
    f32 halfH = 240.0f / (2.0f * D_8010341C_shared_board);

    HuVecCopyXYZ(&at, pos->x, pos->y + 10.0f, pos->z);
    Hu3DCam3DToScreen(0, &at, target);
    target->x += halfW - (halfW / D_80101250_shared_board);
    target->y += halfH - (halfH / D_80101250_shared_board);
}

// How far off the screen's middle the map's edges leave the player. Weak: the combined program's boards have their own
// scale, and so their own of this.
__attribute__((weak)) void player_edge_shift(s32 player, s32* x, s32* y) {
    Vec2f target;
    Vec2f held;
    f32 scale = D_8010341C_shared_board * D_80101250_shared_board;

    camera_target(&GwPlayer[player].player_obj->coords, &target);
    held = target;
    MBBackPosClamp_000FA6E4(&held, D_8010341C_shared_board);
    *x = nearest((target.x - held.x) * scale);
    *y = nearest((target.y - held.y) * scale);
}

static void number_place(s32 player, s32* x, s32* y) {
    player_edge_shift(player, x, y);
    *x += 160;
    *y += 120 - (s32)(MBCameraZoomGet() * 24.0f);
}

// The row a Mushroom's rolled numbers wait in and slide together along, before their sum comes up over the player.
void dice_row_place(s32 player) {
    static const s16 row[3][2] = { { 110, 64 }, { 210, 64 }, { 160, 64 } }; // the game's D_80100D94
    s32 x;
    s32 y;
    s32 i;

    player_edge_shift(player, &x, &y);
    for (i = 0; i < 3; i++) {
        D_80100D94_shared_board[i][0] = row[i][0] + x;
        D_80100D94_shared_board[i][1] = row[i][1] + y;
    }
}

// An item's sprite, the game's (160, y), over the player (-1: whose turn it is).
void item_over_player(s32 group, s32 player, s32 y) {
    s32 dx;
    s32 dy;

    player_edge_shift(player < 0 ? GwSystem.current_player_index : player, &dx, &dy);
    func_80054904_main(group, 0, 160 + dx, y + dy);
}

static s32 on_screen(f32 pos2d[2]) {
    return pos2d[0] >= 0.0f && pos2d[0] <= 320.0f && pos2d[1] >= 0.0f && pos2d[1] <= 240.0f;
}

RECOMP_PATCH void func_800DAF1C_shared_board_000EEB3C(omObjData* arg0) {
    UnkDiceRelated* entry = &D_800CDBD0_main[arg0->work[3]];
    s32 roll = arg0->work[1];
    s16 group = entry->sprites[roll];
    Vec pos;
    f32 pos2d[2];
    s32 x;
    s32 y;

    if ((arg0->work[0] == 0) && (HmfPauseF == 0)) {
        arg0->scale.x = (sindf(arg0->rot.x) * arg0->scale.z) + 1.0f;
        arg0->rot.x += 20.0f;
        arg0->scale.z -= 0.15;
        if (arg0->rot.x >= 360.0f) {
            arg0->rot.x -= 360.0f;
        }
        if (arg0->scale.z <= 0.0f) {
            arg0->scale.x = 1.0f;
            arg0->work[0] = 1;
        }
    }

    HuSprScaleSet(group, 0, arg0->scale.x / 2.0f, arg0->scale.x / 2.0f);
    HuSprScaleSet(group, 1, arg0->scale.x / 2.0f, arg0->scale.x / 2.0f);
    func_80055140_main(group, 0, entry->rollValue[roll] % 10, 0);
    func_800550F4_main(group, 0, 1);
    func_80055140_main(group, 1, entry->rollValue[roll] / 10, 0);
    func_800550F4_main(group, 1, 1);

    pos.x = GwPlayer[arg0->work[3]].player_obj->coords.x;
    pos.y = GwPlayer[arg0->work[3]].player_obj->coords.y + D_80105708_shared_board + arg0->trans.y;
    pos.z = GwPlayer[arg0->work[3]].player_obj->coords.z;
    MBCamera3Dto2D(&pos, pos2d);
    func_80054904_main(group, 0, pos2d[0], pos2d[1] - 8.0f);

    if (on_screen(pos2d)) {
        // @recomp Over the player at the map's edges too, for (160, 120 - zoom * 24).
        number_place(arg0->work[3], &x, &y);
        func_800DE9B8_shared_board_000F25D8(arg0->work[3], roll, x, y);
    }
}

RECOMP_PATCH void func_800DB884_shared_board(s32 arg0) {
    UnkDiceRelated* entry = &D_800CDBD0_main[arg0];
    omObjData* obj;
    Vec pos;
    f32 pos2d[2];
    s32 x;
    s32 y;
    s8 roll;

    if (entry->rollValue[entry->rollValueIdx] == 0 || (entry->dice != NULL && entry->dice->work[0] != 2)) {
        return;
    }

    pos.x = GwPlayer[arg0].player_obj->coords.x;
    pos.y = GwPlayer[arg0].player_obj->coords.y + D_80105708_shared_board;
    pos.z = GwPlayer[arg0].player_obj->coords.z;
    MBCamera3Dto2D(&pos, pos2d);

    if (entry->sprites[entry->rollValueIdx] == -1) {
        func_800DB6A8_shared_board(arg0);
        entry->unk_0B = 0;
    } else {
        roll = entry->rollValueIdx;
        func_80055140_main(entry->sprites[roll], 0, entry->rollValue[roll], 0);
        HuSprPriSet(entry->sprites[roll], 0, 0x4000);
        func_800550F4_main(entry->sprites[roll], 0, 1);
    }

    if ((func_800F8858_shared_board() == 0) && (D_8010570F_shared_board == 0)) {
        func_800DE9B8_shared_board_000F25D8(arg0, entry->rollValueIdx, pos2d[0], pos2d[1] - 8.0f);
    } else {
        func_80054904_main(entry->sprites[entry->rollValueIdx], 0, pos2d[0], pos2d[1]);
    }

    if (on_screen(pos2d)) {
        // @recomp Over the player at the map's edges too, for (160, 120 - zoom * 24).
        number_place(arg0, &x, &y);
        func_80054904_main(entry->sprites[entry->rollValueIdx], 0, x, y);
    }

    HuSprAttrReset(entry->sprites[entry->rollValueIdx], 0, 0x8000);

    if (entry->omObj == NULL) {
        if ((func_800F8858_shared_board() == 0) && (D_8010570F_shared_board == 0)) {
            obj = omAddObj(-0x8000, 0, 0, -1, func_800DAF1C_shared_board_000EEB3C);
            entry->omObj = obj;
            obj->scale.z = 3.0f;
            obj->work[1] = entry->rollValueIdx;
        } else {
            obj = omAddObj(-0x8000, 0, 0, -1, func_800DB318_shared_board_000EEF38);
            entry->omObj = obj;
            obj->scale.z = 1.0f;
        }
        obj->work[0] = 0;
        obj->work[3] = arg0;
        obj->scale.x = 0.0f;
        obj->rot.x = 270.0f;
        obj->trans.y = 0.0f;
    }
}
