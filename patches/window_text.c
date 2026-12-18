// A message box's text, hidden while the box is opening or closing (the General tab's Message Box Text, at Hide During
// Animation; at Original the game's own).
//
// A message box (window.c's TextWindow) is a group of 22 sprites: the frame is member 0, the text member 1 (a picture
// the game draws the text into, func_8005DAA4_main, which shows it), the "next" arrow member 2. The box opens by
// growing from a line to its full height in about nine frames (func_80060C14_main) and closes by shrinking back in five
// (func_80061A5C_main), each step through func_8005BB18_main, which keeps the box's scale (TextWindow +0xEC and +0xF0)
// and sets it on all 22 sprites. The board's boxes (func_80061388_main) widen from a point and then grow from a line
// to full height in a few frames, through func_8005BBC0_main, the same but for members 4 to 11. The text is drawn on
// those frames too, squashed with the box; at a high resolution it is a smear of half-height letters for a moment,
// which some find hard on the eyes.
//
// With the option on, the text sprite stays hidden while its own height scale is under 0.99:
//  - func_8005BB18_main or func_8005BBC0_main hides a shown text sprite when it squashes the box below that (a box
//    starting to close), and marks it hidden here;
//  - HuSprAttrReset, the game showing the text of a box that is still squashed (the text drawn as the box opens),
//    leaves it hidden and marks it;
//  - either shows a marked one again once the box is at full height (and, if the option was turned off, at its next
//    scale);
//  - HuSprAttrSet, the game hiding a marked one itself, drops the mark, so the text stays hidden as the game wants.
// So the text comes on the frame the box reaches its full height and goes on the first frame it starts to close; the
// box, its arrow, portrait and sound are the game's. A box the game keeps at another width (the minigame list's
// boxes, which widen at full height) shows its text as it did: only the height counts.
//
// func_8005BB18_main and func_8005BBC0_main are not in the decomp (INCLUDE_ASM); the ones here do what the game's do
// (their recompiled code: store the scale, then HuSprScaleSet on members 0 to 21, or 0 to 3 and 12 to 21).
// HuSprAttrReset and HuSprAttrSet are sprman.c's.

#include "patches.h"
#include "game/window.h"
#include "game/sprite.h"

// The option (src/game/config.cpp): 1 at Hide During Animation.
s32 recomp_window_text_clean(void);

// sprman.c's: set when a sprite is shown or hidden.
extern s32 D_800A1EA0_main;

#define TEXT_MEMBER 1
#define WINDOW_SPRITES 0x16
#define HIDDEN 0x8000
#define FULL_HEIGHT 0.99f
#define FIRST_WINDOW 2

// Per box: its text sprite hidden here, and the sprite group it was in (a box's slot is reused by later boxes).
static u16 hidden_here;
static s16 hidden_group[WINDOWS_MAX];

static void mark(s32 win, s16 group) {
    hidden_here |= 1 << win;
    hidden_group[win] = group;
}

static s32 marked(s32 win, s16 group) {
    return (hidden_here & (1 << win)) && hidden_group[win] == group;
}

// The box whose text sprite this is, or -1. Only a box in use counts: slots 0 and 1 are the box list's two ends and
// never a box (the game makes boxes in 2 to 15, func_8005A968_main), and a box's end (func_8005F364_main) frees its
// slot (+0x5E -1) but leaves its sprite group in +0x6C. Their +0x6C is whatever that memory held (not cleared, and no
// group of theirs), so a box whose group matched one of them had its text hidden and marked on that slot, and its own
// scale never showed it again: Tumble's setup and Story Mode boxes stayed blank.
static s32 text_window(s16 group, s16 member) {
    s32 i;

    if (member != TEXT_MEMBER || D_800CC69C_main == NULL) {
        return -1;
    }
    for (i = FIRST_WINDOW; i < WINDOWS_MAX; i++) {
        if (D_800CC69C_main[i].unk5E != -1 && D_800CC69C_main[i].unk_6C == group) {
            return i;
        }
    }
    return -1;
}

// The text rule after a box's scale is set: hide a shown text sprite while the box is squashed, show a marked one at
// full height (or once the option is off).
static void after_scale(s16 winId, s16 group, f32 sy) {
    if (!(hidden_here & (1 << winId)) && !(sy < FULL_HEIGHT)) {
        return;
    }
    if (hidden_here & (1 << winId)) {
        if (hidden_group[winId] != group) {
            hidden_here &= ~(1 << winId);
        } else if (!(sy < FULL_HEIGHT) || !recomp_window_text_clean()) {
            hidden_here &= ~(1 << winId);
            HuSprAttrReset(group, TEXT_MEMBER, HIDDEN);
            return;
        }
    }
    if (sy < FULL_HEIGHT && recomp_window_text_clean() && !(HuSprGet(group, TEXT_MEMBER)->unk_5C & HIDDEN)) {
        HuSprAttrSet(group, TEXT_MEMBER, HIDDEN);
        mark(winId, group);
    }
}

RECOMP_PATCH void func_8005BB18_main(s16 winId, f32 sx, f32 sy) {
    TextWindow* win = &D_800CC69C_main[winId];
    s16 group = win->unk_6C;
    s16 i;

    *(f32*)((u8*)win + 0xEC) = sx;
    *(f32*)((u8*)win + 0xF0) = sy;
    for (i = 0; i < WINDOW_SPRITES; i++) {
        HuSprScaleSet(group, i, sx, sy);
    }
    after_scale(winId, group, sy);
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
    after_scale(winId, group, sy);
}

RECOMP_PATCH void HuSprAttrReset(s16 group, s16 member, s32 attr) {
    HuSprite* sprite_ptr = HuSprGrpData[group]->members[member];
    s32 win;

    if ((attr & HIDDEN) && (sprite_ptr->unk_5C & HIDDEN) && sprite_ptr->unk_54 < FULL_HEIGHT &&
        (win = text_window(group, member)) >= 0 && recomp_window_text_clean()) {
        attr &= ~HIDDEN;
        mark(win, group);
    }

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
    s32 win;

    if ((attr & HIDDEN) && (win = text_window(group, member)) >= 0 && marked(win, group)) {
        hidden_here &= ~(1 << win);
    }

    if (!(sprite_ptr->unk_5C & 0x8000) && (attr & 0x8000)) {
        D_800A1EA0_main = 1;
    }
    if (!(sprite_ptr->unk_5C & 0x4000) && (attr & 0x4000)) {
        D_800A1EA0_main = 1;
    }
    sprite_ptr->unk_5C |= attr;
    sprite_ptr->unk_24 = sprite_ptr->unk_5C;
}
