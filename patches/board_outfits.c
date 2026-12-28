// The party's outfit on the character select: a box over the panel with the one outfit that everybody wears, for those that
// are the whole party's (src/game/character_mods.cpp's mp3_board_outfit: Mario Party Trinity's, themed on a board).
//
// With none on there is only the Start button, in the middle over the panel. Start puts the first on: the button goes to
// the left as a box in the frame of the guide's opens around it, "Board Outfits:" and the outfit's name between arrows.
// Start gives the next one, and after the last none: the same the other way. The box is as wide as the longest of the
// names needs, whichever it shows. Any player who is still choosing can press it, and only a party's select has it.
//
// - board_outfits_make: the screen's sprites are made. Whether there is a box to show.
// - board_outfits_press: Start.
// - board_outfits_step: each frame, from each cursor.
// - board_outfits_fade: with the portraits, 0 to 0x100.
// - board_outfits_close: the screen's sprites are gone.

#include "patches.h"
#include "extra_squares.h"

s32 mp3_board_outfit(s32 step);
s32 mp3_label(s32 kind, s32 chr);

#define PICTURE 0x140012 // the game's file that a label (mp3_label) is read in place of
#define HIDDEN 0x8000

// The box's sprites, in the order of mp3_label's kinds from BOX_KINDS on.
enum { SIDE_LEFT, MIDDLE, SIDE_RIGHT, BUTTON, TITLE, ARROW_LEFT, ARROW_RIGHT, NAME, PIECES };
#define BOX_KINDS 5

#define CENTER_X 160
#define CENTER_Y 13
#define ALONE_UP 3 // how much higher the button is without the box, clear of the hands on the panel's top row
#define SCALE 0.75f // of the frame and the words, as the labels around a portrait
#define SIDE 12 // a side's width at that
#define MIDDLE_WIDTH 8.0f // the middle's own, the same all along
#define BUTTON_SCALE 0.9f
#define BUTTON_WIDTH 9.0f
#define ARROWS_SCALE 0.2f
#define ARROW_WIDTH 6.0f
#define EDGE 9.0f // from the box's side to what is in it
#define GAP 3.0f // between the words
#define NAME_GAP 2.0f // between the name and its arrows
#define FRAME_ALPHA 0xE0 // the guide's window's
#define STEPS 20 // frames it takes to open

static s16 pictures[PIECES];
static s16 widths[PIECES];
static s16 group;
static s8 there; // the box is
static f32 up; // what is put is this much higher
static s8 step; // 0 closed, STEPS open
static u8 seen; // the players whose cursors had this frame
static s16 fade;
static f32 width; // the open box's

static f32 eased(f32 t) {
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

static void read(s32 piece) {
    widths[piece] = mp3_label(BOX_KINDS + piece, 0);
    picture_change(group, BANNER + piece, &pictures[piece], PICTURE);
    mp3_label(-1, 0);
}

static void put(s32 piece, f32 x, f32 across, f32 tall, f32 alpha) {
    s16 member = BANNER + piece;
    s16 shown = (s16)(alpha * fade);

    if (shown <= 0) {
        HuSprAttrSet(group, member, HIDDEN);
        return;
    }
    HuSprScaleSet(group, member, across, tall);
    func_80054904_main(group, member, (s16)(x + 0.5f), (s16)(CENTER_Y - up + 0.5f));
    func_80055458_main(group, member, shown);
    HuSprAttrReset(group, member, HIDDEN);
}

static void draw(void) {
    f32 at = (f32)step / STEPS;
    f32 big = eased(at / 0.4f); // the frame, out of the button
    f32 open = eased((at - 0.1f) / 0.7f); // to the sides
    f32 words = eased((at - 0.75f) / 0.25f); // once the button is off their place
    f32 frame = big * FRAME_ALPHA / 256.0f;
    f32 side = SIDE * big;
    s32 half = (s32)(side + (width / 2.0f - SIDE) * open + 0.5f);
    f32 left = CENTER_X - width / 2.0f + EDGE;
    f32 x;

    put(SIDE_LEFT, CENTER_X - half + side / 2.0f, SCALE * big, SCALE * big, frame);
    put(SIDE_RIGHT, CENTER_X + half - side / 2.0f, SCALE * big, SCALE * big, frame);
    // While the frame grows its sides are no whole pixels wide: the middle goes a little under them.
    x = 2.0f * (half - side) + (big < 1.0f ? 1.0f : 0.0f);
    put(MIDDLE, CENTER_X, x / MIDDLE_WIDTH, SCALE * big, half > side ? frame : 0.0f);

    x = left + BUTTON_WIDTH / 2.0f;
    up = ALONE_UP * (1.0f - big);
    put(BUTTON, CENTER_X + (x - CENTER_X) * open, BUTTON_SCALE, BUTTON_SCALE, 1.0f);
    up = 0.0f;
    x = left + BUTTON_WIDTH + GAP;
    put(TITLE, x + widths[TITLE] * SCALE / 2.0f, SCALE, SCALE, words);
    x += widths[TITLE] * SCALE + GAP;
    put(ARROW_LEFT, x + ARROW_WIDTH / 2.0f, ARROWS_SCALE, ARROWS_SCALE, words);
    x += ARROW_WIDTH + NAME_GAP;
    put(NAME, x + widths[NAME] * SCALE / 2.0f, SCALE, SCALE, words);
    x += widths[NAME] * SCALE + NAME_GAP;
    put(ARROW_RIGHT, x + ARROW_WIDTH / 2.0f, ARROWS_SCALE, ARROWS_SCALE, words);
}

s32 board_outfits_make(s16 made) {
    s32 worn = mp3_board_outfit(0);
    s32 i;

    there = squares_party() && worn > -2;
    if (!there) {
        return 0;
    }
    group = made;
    step = worn >= 0 ? STEPS : 0;
    seen = 0;
    fade = 0;
    for (i = 0; i < PIECES; i++) {
        s16 member = BANNER + i;

        pictures[i] = -1;
        read(i);
        HuSprPriSet(group, member, i < BUTTON ? 506 : 504);
        HuSprAttrReset(group, member, 0xFFFF);
        HuSprAttrSet(group, member, 0x1000 | HIDDEN);
        func_800550F4_main(group, member, 0);
    }
    width = 2.0f * EDGE + BUTTON_WIDTH + 2.0f * GAP + 2.0f * NAME_GAP + 2.0f * ARROW_WIDTH +
            (widths[TITLE] + widths[NAME]) * SCALE;
    width = 2.0f * (s32)(width / 2.0f + 0.99f);
    return 1;
}

s32 board_outfits_worn(void) {
    return there && mp3_board_outfit(0) >= 0;
}

s32 board_outfits_press(void) {
    if (!there) {
        return 0;
    }
    if (mp3_board_outfit(1) >= 0) { // with none on, the last name goes with the box
        read(NAME);
    }
    return 1;
}

void board_outfits_step(s32 player) {
    s32 bit = 1 << (player & 7);

    if (!there) {
        return;
    }
    if (seen & bit) { // the next frame's first
        s32 before = step;

        seen = 0;
        if (mp3_board_outfit(0) >= 0) {
            step += step < STEPS;
        } else {
            step -= step > 0;
        }
        if (step != before) {
            draw();
        }
    }
    seen |= bit;
}

void board_outfits_fade(s32 alpha) {
    if (there) {
        fade = alpha;
        draw();
    }
}

void board_outfits_close(void) {
    s32 i;

    for (i = 0; there && i < PIECES; i++) {
        HuSprKill(pictures[i]);
    }
    there = 0;
}
