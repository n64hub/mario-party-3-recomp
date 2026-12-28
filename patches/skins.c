// Skins on the character select (src/game/character_mods.cpp holds them; us.toml hooks this in while there are any).
//
// A character with skins has the game's own yellow arrows beside its portrait while a cursor is on it. Z gives it the
// next skin and L the one before: its two portraits change, and the guide's window tells its name and who it is. For a
// character without any the guide keeps to the game's own words as a computer player is chosen. A
// character another player has already taken keeps the skin it was taken with.
//
// - skins_select_start: the screen opens, with every character as the game has it.
// - skins_buttons: a cursor's pressed buttons, each frame it takes them.

#include "patches.h"
#include "extra_squares.h"

s32 mp3_skin_step(s32 chr, s32 step);
void mp3_skins_reset(void);
s32 mp3_skin_name(s32 chr, char* name, char* description);
void mp3_extra_name(s32 extra, char* name, char* description);

#undef A_BUTTON
#define A_BUTTON 0x8000
#define Z_BUTTON 0x2000
#define L_BUTTON 0x0020
#define UNDER_CURSOR 0x10
#define ARROW_LEFT 0x140012
#define ARROW_RIGHT 0x140013
#define ARROW_AWAY 25 // from the portrait's middle
#define HIDDEN 0x8000

// The game's text codes: an empty window, and the letters' colours.
#define TEXT_CLEAR "\x0B"
#define TEXT_RED "\x03\x0F"
#define TEXT_YELLOW "\x07\x0F"
#define TEXT_PLAIN "\x16\x19"

typedef struct {
    SkinTile* tiles;
    char unk_04[4];
    s16 (*places)[2];
    s16 cursor;
    s16 state;
    s16 unk_10;
    s16 pad;
    s16 player;
} SkinCursor;

extern s16 D_8011A890_msetup;
extern u8 D_80119C68_msetup[TILES]; // the character of each tile
extern s32 D_80119C70_msetup[TILES]; // its dim portrait's file
extern s32 D_80119CC0_msetup[TILES]; // what the guide tells of it
extern s32 D_80119D88_msetup[TILES]; // its portrait's file

void func_8010B82C_msetup(s32 message); // the guide tells one of the game's texts

static const char* const names[] = {
    "Mario", "Luigi", "Peach", "Yoshi", "Wario", "Donkey Kong", "Waluigi", "Daisy",
};

static s8 shown[4]; // the tile each pad's arrows are at, -1 for none
static u8 made[4];
static u8 guide_text[160];

void skins_select_start(void) {
    s32 i;

    mp3_skins_reset();
    for (i = 0; i < 4; i++) {
        shown[i] = -1;
        made[i] = 0;
    }
}

static void arrows_hide(s16 group, s32 pad) {
    if (made[pad]) {
        HuSprAttrSet(group, ARROWS + 2 * pad, HIDDEN);
        HuSprAttrSet(group, ARROWS + 2 * pad + 1, HIDDEN);
    }
}

static void arrows_show(SkinCursor* cursor, s32 pad) {
    s16 group = cursor->tiles[cursor->cursor].group;
    s32 i;

    for (i = 0; i < 2; i++) {
        s16 member = ARROWS + 2 * pad + i;

        if (!made[pad]) {
            func_80055024_main(group, member, func_8000B838_main(i == 0 ? ARROW_LEFT : ARROW_RIGHT), 0);
            HuSprScaleSet(group, member, 0.6f, 0.6f);
            HuSprPriSet(group, member, 500);
            HuSprAttrSet(group, member, 0x1000);
            func_80055458_main(group, member, 0x100);
        }
        func_80054904_main(group, member, cursor->places[cursor->cursor][0] - 6 + (i == 0 ? -ARROW_AWAY : ARROW_AWAY),
                           cursor->places[cursor->cursor][1] + 2);
        HuSprAttrReset(group, member, HIDDEN);
    }
    made[pad] = 1;
}

static u8* text_put(u8* to, const char* text) {
    while (*text != 0) {
        *to++ = *text++;
    }
    *to = 0;
    return to;
}

// The text with the marks the game's letters have places of their own for.
static u8* words_put(u8* to, const char* text) {
    for (; *text != 0; text++) {
        *to++ = *text == ',' ? 0x82 : *text == '.' ? 0x85 : *text == '\'' ? 0x5C : *text == '!' ? 0xC2 : (u8)*text;
    }
    *to = 0;
    return to;
}

static void guide_tell(s32 at) {
    s32 chr = D_80119C68_msetup[at];
    char name[24];
    char description[80];
    u8* to = text_put(guide_text, TEXT_CLEAR TEXT_YELLOW);

    if (mp3_skin_name(chr, name, description) == 0) {
        func_8010B82C_msetup(D_80119CC0_msetup[at]); // no skins: the game's own words
        return;
    }
    if (name[0] == 0) {
        words_put(text_put(text_put(to, names[chr]), TEXT_PLAIN "\n"), "Z or L for another look");
    } else {
        words_put(text_put(text_put(to, name), TEXT_PLAIN "\n"), description);
    }
    func_8005B43C_main(D_8011A890_msetup, (s32)guide_text, -1, -1);
}

static void guide_tell_extra(s32 extra) {
    char name[24];
    char description[80];

    mp3_extra_name(extra, name, description);
    // As the game tells of its own.
    words_put(text_put(text_put(text_put(guide_text, TEXT_CLEAR TEXT_RED), name), " == " TEXT_PLAIN), description);
    func_8005B43C_main(D_8011A890_msetup, (s32)guide_text, -1, -1);
}

static void portraits_change(SkinTile* tile, s32 at) {
    func_80055024_main(tile->group, tile->portrait, func_8000B838_main(D_80119D88_msetup[at]), 0);
    func_80055024_main(tile->group, tile->portrait_dim, func_8000B838_main(D_80119C70_msetup[at]), 0);
}

void skins_buttons(SkinCursor* cursor, u32 buttons) {
    s32 pad = cursor->pad;
    s32 at = cursor->cursor;
    SkinTile* tile;
    s32 chr;

    if (pad < 0 || pad >= 4 || at < 0 || at >= squares_count()) {
        return;
    }
    tile = &cursor->tiles[at];
    if (at >= TILES) {
        if (shown[pad] != at) {
            shown[pad] = at;
            arrows_hide(tile->group, pad);
            guide_tell_extra(at - TILES);
        }
        if (buttons & A_BUTTON) {
            shown[pad] = -1;
        }
        return;
    }
    chr = D_80119C68_msetup[at];
    if (buttons & A_BUTTON) {
        arrows_hide(tile->group, pad);
        shown[pad] = -1;
        return;
    }
    if ((buttons & (Z_BUTTON | L_BUTTON)) && (tile->taken == 0 || tile->taken == UNDER_CURSOR) &&
        mp3_skin_step(chr, (buttons & L_BUTTON) ? -1 : 1)) {
        portraits_change(tile, at);
        guide_tell(at);
    }
    if (shown[pad] != at) {
        shown[pad] = at;
        if (mp3_skin_name(chr, 0, 0) != 0) {
            arrows_show(cursor, pad);
        } else {
            arrows_hide(tile->group, pad);
            if (cursor->player != pad) {
                return; // a computer player's: the game tells of the character itself
            }
        }
        guide_tell(at);
    }
}
