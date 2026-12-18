// A message box's text, hidden while the box opens and closes (the General tab's Message Box Text, at Hide During
// Animation; at Original the game's own). The rule is lib/mario-party-engine's patches/window_text.c, the same in the
// three games; here are this game's calls to it.
//
// A message box (window.c's TextWindow) is a group of 22 sprites: the frame is member 0, the text member 1 (a picture
// the game draws the text into, func_8005DAA4_main, which shows it), the "next" arrow member 2. The box opens by
// growing from a line to its full height in about nine frames (func_80060C14_main) and closes by shrinking back in five
// (func_80061A5C_main), each step through func_8005BB18_main, which keeps the box's scale (TextWindow +0xEC and +0xF0)
// and sets it on all 22 sprites. The board's boxes (func_80061388_main) widen from a point and then grow from a line
// to full height in a few frames, through func_8005BBC0_main, the same but for members 4 to 11. So those two tell the
// engine each box's height scale, and the sprite manager's show (HuSprAttrReset) and hide (HuSprAttrSet) ask it about
// the text.
//
// func_8005BB18_main and func_8005BBC0_main are not in the decomp (INCLUDE_ASM); the ones here do what the game's do
// (their recompiled code: store the scale, then HuSprScaleSet on members 0 to 21, or 0 to 3 and 12 to 21).
// HuSprAttrReset and HuSprAttrSet are sprman.c's.

#include "patches.h"
#include "engine_names.h"
#include "../lib/mario-party-engine/patches/window_text.h"

// sprman.c's: set when a sprite is shown or hidden.
extern s32 D_800A1EA0_main;

#define WINDOW_SPRITES 0x16

RECOMP_PATCH void func_8005BB18_main(s16 winId, f32 sx, f32 sy) {
    TextWindow* win = &D_800CC69C_main[winId];
    s16 group = win->unk_6C;
    s16 i;

    *(f32*)((u8*)win + 0xEC) = sx;
    *(f32*)((u8*)win + 0xF0) = sy;
    for (i = 0; i < WINDOW_SPRITES; i++) {
        HuSprScaleSet(group, i, sx, sy);
    }
    window_text_scaled(winId, group, sy);
}

// The same, leaving members 4 to 11 (the board's boxes, func_80061388_main, open through this one).
RECOMP_PATCH void func_8005BBC0_main(s16 winId, f32 sx, f32 sy) {
    TextWindow* win = &D_800CC69C_main[winId];
    s16 group = win->unk_6C;
    s16 i;

    *(f32*)((u8*)win + 0xEC) = sx;
    *(f32*)((u8*)win + 0xF0) = sy;
    for (i = 0; i < 4; i++) {
        HuSprScaleSet(group, i, sx, sy);
    }
    for (i = 12; i < WINDOW_SPRITES; i++) {
        HuSprScaleSet(group, i, sx, sy);
    }
    window_text_scaled(winId, group, sy);
}

RECOMP_PATCH void HuSprAttrReset(s16 group, s16 member, s32 attr) {
    HuSprite* sprite_ptr = HuSprGrpData[group]->members[member];

    attr = window_text_showing(group, member, attr);

    if ((sprite_ptr->unk_5C & 0x8000) && (attr & 0x8000)) {
        D_800A1EA0_main = 1;
    }
    if ((sprite_ptr->unk_5C & 0x4000) && (attr & 0x4000)) {
        D_800A1EA0_main = 1;
    }
    sprite_ptr->unk_5C &= ~attr;
    sprite_ptr->unk_24 = sprite_ptr->unk_5C;
}

RECOMP_PATCH void HuSprAttrSet(s16 group, s16 member, s32 attr) {
    HuSprite* sprite_ptr = HuSprGrpData[group]->members[member];

    window_text_hiding(group, member, attr);

    if (!(sprite_ptr->unk_5C & 0x8000) && (attr & 0x8000)) {
        D_800A1EA0_main = 1;
    }
    if (!(sprite_ptr->unk_5C & 0x4000) && (attr & 0x4000)) {
        D_800A1EA0_main = 1;
    }
    sprite_ptr->unk_5C |= attr;
    sprite_ptr->unk_24 = sprite_ptr->unk_5C;
}
