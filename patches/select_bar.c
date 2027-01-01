// The bar over the panel on the character select of a party and of the Mini-Game Room, for what is the whole party's: the
// one outfit that everybody wears (src/game/character_mods.cpp's mp3_board_outfit: Mario Party Trinity's, themed on a
// board), and whether the new characters show (mp3_new_characters; patches/extra_squares.c has their squares).
//
// It is closed as the select opens, with only the Start button in the middle over the panel. Start opens it, and Start
// or B closes it: the button goes to the left as a box in the frame of the guide's opens around it, with a line for
// each that there is, "Board Outfits:" with the outfit's name between the arrows with L and R in them, and "New
// Characters" with the Z button and ON or OFF. While it is open L and R change the outfit and Z the new characters
// (patches/skins.c), and the stick and A do what they always do. It is as wide as the longest of the outfits' names
// needs, whichever it shows. Any player who is still choosing can press them. Story Mode's and Duel mode's selects have
// none.
//
// - bar_make: the screen's sprites are made. Whether there is a bar.
// - bar_press: Start, and B while it is open.
// - bar_outfit, bar_characters: L and R, and Z, while it is open.
// - bar_step: each frame, from each cursor.
// - bar_fade: with the portraits, 0 to 0x100.
// - bar_close: the screen's sprites are gone.

#include "patches.h"
#include "extra_squares.h"

s32 mp3_board_outfit(s32 step);
s32 mp3_new_characters(s32 set);
s32 mp3_label(s32 kind, s32 chr);

#define PICTURE 0x140012 // the game's file that a label (mp3_label) is read in place of
#define HIDDEN 0x8000

enum {
    SIDE_LEFT, MIDDLE, SIDE_RIGHT, START, // both lines'
    TITLE, ARROW_LEFT, NAME, ARROW_RIGHT, // the outfit's
    BUTTON_Z, NEW_TITLE, NEW_WORD, STATE, // the new characters'
    PIECES
};
static const s8 kinds[PIECES] = { 6, 7, 8, 9, 10, 0, 11, 1, 2, 12, 13, 14 }; // mp3_label's

#define CENTER_X 160
#define CLOSED_Y 10 // the button's alone, clear of the hands on the panel's top row
#define ONE_LINE_Y 13 // the box's middle
#define TWO_LINES_Y 18
#define LINE_AWAY 6 // each of two from it
#define SCALE 0.75f // of the frame and the words, as the labels around a portrait
#define SIDE 12 // a side's width at that
#define MIDDLE_WIDTH 8.0f // the middle's own, the same all along
#define BUTTON_SCALE 0.9f
#define BUTTON_WIDTH 9.0f
#define ARROWS_SCALE 0.2f
#define ARROW_WIDTH 6.0f
#define WORD_SCALE 0.55f // of "Experimental"
#define EDGE 9.0f // from the box's side to what is in it
#define GAP 3.0f // between the words
#define NAME_GAP 2.0f // between the name and its arrows
#define FRAME_ALPHA 0xF0
#define STEPS 16 // frames it takes to open

static s16 pictures[PIECES];
static s16 widths[PIECES];
static s16 group;
static s8 there; // the bar is
static s8 outfits, characters; // the lines it has
static s8 open; // or opening
static s8 step; // 0 closed, STEPS open
static u8 seen; // the players whose cursors had this frame
static s16 fade;
static f32 width; // the open box's

f32 eased(f32 t) {
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

static s32 has(s32 piece) {
    return piece <= START || (piece < BUTTON_Z ? outfits : characters);
}

static void read(s32 piece) {
    s32 what = piece < START ? outfits + characters : piece == STATE ? mp3_new_characters(-1) > 0 : 0;

    widths[piece] = mp3_label(kinds[piece], what);
    if (widths[piece] > 0) {
        picture_change(group, BANNER + piece, &pictures[piece], PICTURE);
    }
    mp3_label(-1, 0);
}

static void put(s32 piece, f32 x, f32 y, f32 across, f32 tall, f32 alpha) {
    s16 member = BANNER + piece;
    s16 shown = (s16)(alpha * fade);

    if (pictures[piece] < 0) {
        return;
    }
    if (shown <= 0) {
        HuSprAttrSet(group, member, HIDDEN);
        return;
    }
    HuSprScaleSet(group, member, across, tall);
    func_80054904_main(group, member, (s16)(x + 0.5f), (s16)(y + 0.5f));
    func_80055458_main(group, member, shown);
    HuSprAttrReset(group, member, HIDDEN);
}

// From the box's left side to the outfit's name, and to the new characters' words.
static f32 name_at(void) {
    return EDGE + BUTTON_WIDTH + GAP + widths[TITLE] * SCALE + GAP + ARROW_WIDTH + NAME_GAP;
}

static f32 new_title_at(void) {
    return EDGE + (outfits ? 0.0f : BUTTON_WIDTH + GAP) + BUTTON_WIDTH + GAP;
}

static void draw(void) {
    f32 at = (f32)step / STEPS;
    f32 big = eased(at / 0.4f); // the frame, out of the button
    f32 out = eased((at - 0.1f) / 0.7f); // to the sides
    f32 words = eased((at - 0.75f) / 0.25f); // once the button is off their place
    f32 frame = big * FRAME_ALPHA / 256.0f;
    f32 side = SIDE * big;
    s32 half = (s32)(side + (width / 2.0f - SIDE) * out + 0.5f);
    s32 two = outfits && characters;
    f32 middle = two ? TWO_LINES_Y : ONE_LINE_Y;
    f32 left = CENTER_X - width / 2.0f;
    f32 right = CENTER_X + width / 2.0f - EDGE;
    f32 y = middle - (two ? LINE_AWAY : 0);
    f32 x;

    put(SIDE_LEFT, CENTER_X - half + side / 2.0f, middle, SCALE * big, SCALE * big, frame);
    put(SIDE_RIGHT, CENTER_X + half - side / 2.0f, middle, SCALE * big, SCALE * big, frame);
    // While the frame grows its sides are no whole pixels wide: the middle goes a little under them.
    x = 2.0f * (half - side) + (big < 1.0f ? 1.0f : 0.0f);
    put(MIDDLE, CENTER_X, middle, x / MIDDLE_WIDTH, SCALE * big, half > side ? frame : 0.0f);

    x = left + EDGE + BUTTON_WIDTH / 2.0f;
    put(START, CENTER_X + (x - CENTER_X) * out, CLOSED_Y + (y - CLOSED_Y) * big, BUTTON_SCALE, BUTTON_SCALE, 1.0f);
    if (outfits) {
        x = left + EDGE + BUTTON_WIDTH + GAP;
        put(TITLE, x + widths[TITLE] * SCALE / 2.0f, y, SCALE, SCALE, words);
        x = left + name_at();
        put(ARROW_LEFT, x - NAME_GAP - ARROW_WIDTH / 2.0f, y, ARROWS_SCALE, ARROWS_SCALE, words);
        // In the middle of what there is to the other arrow, at the box's side.
        put(NAME, (x + right - ARROW_WIDTH - NAME_GAP) / 2.0f, y, SCALE, SCALE, words);
        put(ARROW_RIGHT, right - ARROW_WIDTH / 2.0f, y, ARROWS_SCALE, ARROWS_SCALE, words);
    }
    if (characters) {
        y = middle + (two ? LINE_AWAY : 0);
        x = left + new_title_at();
        put(BUTTON_Z, x - GAP - BUTTON_WIDTH / 2.0f, y, BUTTON_SCALE, BUTTON_SCALE, words);
        put(NEW_TITLE, x + widths[NEW_TITLE] * SCALE / 2.0f, y, SCALE, SCALE, words);
        x += widths[NEW_TITLE] * SCALE + GAP;
        put(NEW_WORD, x + widths[NEW_WORD] * WORD_SCALE / 2.0f, y, WORD_SCALE, WORD_SCALE, words);
        put(STATE, right - widths[STATE] * SCALE / 2.0f, y, SCALE, SCALE, words);
    }
}

s32 bar_make(s16 made) {
    f32 other;
    s32 i;

    outfits = squares_choices() && mp3_board_outfit(0) > -2;
    characters = squares_choices() && mp3_new_characters(-1) >= 0;
    there = outfits || characters;
    if (!there) {
        return 0;
    }
    group = made;
    open = 0;
    step = 0;
    seen = 0;
    fade = 0;
    for (i = 0; i < PIECES; i++) {
        s16 member = BANNER + i;

        pictures[i] = -1;
        widths[i] = 0;
        if (!has(i)) {
            continue;
        }
        read(i);
        if (pictures[i] < 0) {
            continue;
        }
        HuSprPriSet(group, member, 0); // over the hands (1), at the top row right under it; the words over the frame, made first
        HuSprAttrReset(group, member, 0xFFFF);
        HuSprAttrSet(group, member, 0x1000 | HIDDEN);
        func_800550F4_main(group, member, 0);
    }
    width = outfits ? name_at() + widths[NAME] * SCALE + NAME_GAP + ARROW_WIDTH + EDGE : 0.0f;
    if (characters) {
        other = new_title_at() + (widths[NEW_TITLE] + widths[STATE]) * SCALE + 2.0f * GAP + widths[NEW_WORD] * WORD_SCALE +
                EDGE;
        width = other > width ? other : width;
    }
    width = 2.0f * (s32)(width / 2.0f + 0.99f);
    return 1;
}

s32 bar_worn(void) {
    return there && outfits && mp3_board_outfit(0) >= 0;
}

s32 bar_open(void) {
    return there && open;
}

s32 bar_press(void) {
    if (!there) {
        return 0;
    }
    open = !open;
    return 1;
}

s32 bar_outfit(s32 way) {
    if (!outfits) {
        return 0;
    }
    mp3_board_outfit(way);
    read(NAME);
    return 1;
}

s32 bar_characters(void) {
    if (!characters || !squares_turn()) {
        return 0;
    }
    read(STATE);
    return 1;
}

void bar_step(s32 player) {
    s32 bit = 1 << (player & 7);

    if (!there) {
        return;
    }
    if (seen & bit) { // the next frame's first
        s32 before = step;

        seen = 0;
        if (open) {
            step += step < STEPS;
        } else {
            step -= step > 0;
        }
        if (step != before) {
            draw();
        }
        squares_step();
    }
    seen |= bit;
}

void bar_fade(s32 alpha) {
    if (there) {
        fade = alpha;
        draw();
    }
}

void bar_close(void) {
    s32 i;

    for (i = 0; there && i < PIECES; i++) {
        if (pictures[i] >= 0) {
            HuSprKill(pictures[i]);
        }
    }
    there = 0;
}
