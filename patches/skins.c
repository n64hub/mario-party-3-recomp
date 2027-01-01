// Outfits, colours and skins on the character select (src/game/character_mods.cpp holds them; us.toml hooks this in while
// there are any).
//
// What there is to choose for the character under a cursor shows around its portrait, for each cursor by itself:
// - with outfits, the game's own yellow arrows beside it, with L and R in them, and the name of the one it wears under
//   it. R gives it the next one and L the one before. Only the selects of a party and of the Mini-Game Room have them, and
//   not while everybody wears the party's outfit.
// - with colours or skins, the Z button in its upper left corner. Z gives it the next one, and its two portraits change.
//   Not while the whole party wears an outfit either. The extra characters' squares (patches/extra_squares.c) that can be
//   more than one of them do the same, outfit or not.
// - with an extra character that isn't well tested yet, "Experimental" under it, where another has its outfit's name.
// On a party's select the guide's window has the game's own words for the character, and for a skin or an extra
// character its name and who it is; on any other it keeps what the game has in it. A character another player has
// already taken stays as it was taken, but for the party's outfit: another one has all the game's portraits read again,
// in what they wear now.
//
// Start opens and closes the bar over the panel (patches/select_bar.c). L, R and Z are its while it is open: the arrows
// and the Z button around the portraits go, and the stick and A are the cursor's as ever. B closes it too, and only then
// is the cursor's again, which takes a pick back or leaves the screen.
//
// - skins_select_start: the screen opens, with every character without a skin.
// - skins_buttons: a cursor's pressed buttons, each frame it takes them. What the game goes on with.
// - skins_hide: the screen closes.
// - skins_close: the screen's sprites are gone.

#include "patches.h"
#include "extra_squares.h"

s32 mp3_looks(s32 chr, s32 colors);
s32 mp3_outfit_step(s32 chr, s32 step);
s32 mp3_color_step(s32 chr);
s32 mp3_label(s32 kind, s32 chr);
void mp3_skins_reset(void);
s32 mp3_skin_name(s32 chr, char* name, char* description);
s32 mp3_extra_name(s32 square, char* name, char* description);
s32 mp3_extra_step(s32 square);

#undef A_BUTTON
#undef START_BUTTON
#define A_BUTTON 0x8000
#define L_BUTTON 0x0020
#define R_BUTTON 0x0010
#define Z_BUTTON 0x2000
#define START_BUTTON 0x1000
#define UP 0x0800
#define B_PRESSED 0x4000
#define UNDER_CURSOR 0x10
#define SOUND_MOVE 1
#define SOUND_PRESS 2
#define SOUND_NO 4
#define SOUND_BACK 4 // the game's own for B on this screen
#define HIDDEN 0x8000
#define PICTURE 0x140012 // the game's file that a label (mp3_label) is read in place of

// The labels of a cursor, in the order of mp3_label's kinds.
#define LEFT 0
#define RIGHT 1
#define COLOR 2
#define OUTFIT 3
#define LABELS_EACH 4
#define OUTFIT_SHORT 4 // the kind of an outfit's name alone, where two would meet
// EXPERIMENTAL (extra_squares.h) is another kind that goes in OUTFIT's place.
#define ARROW_AWAY 20 // from the portrait's middle
#define NAME_AWAY 21.5f // down from it
#define COLOR_AWAY 12 // left and up from it: in the portrait's corner, clear of the hand and of the row over it
#define ARROW_SCALE 0.2f
#define COLOR_SCALE 0.72f
#define OUTFIT_SCALE 0.75f
#define PANEL_LEFT 69.0f // what the labels keep within, inside the panel's edge
#define PANEL_RIGHT 252.0f
#define LABEL_GAP 1.0f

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

typedef struct {
    s16 picture; // its sprite's, -1 before it has one
    s16 width; // in its own pixels
    s16 full; // an outfit's with "Outfit:" too
    s8 kind; // what the picture is, -1 for one to read again
    u8 on;
    f32 x, y;
} Label;

static s8 shown[4]; // the tile each pad's labels are at, -1 for none
static u8 stale[4]; // they are to show again, as the bar opened or closed or the party's outfit is another
static Label labels[4][LABELS_EACH];
static u8 label_chr[4]; // the character they are for, or the extra one's square
static u8 experimental[4]; // it is an extra one that the label says that of
static s16 portraits[TILES][2]; // the pictures of skins there, -1 for the game's own
#define REPLACED 64 // more than three times what the party's next outfit takes away, all the portraits and its name
static s16 replaced[REPLACED]; // the last pictures taken away, which a frame may still be drawn with
static s32 replaced_at;
static u8 guide_text[160];

static s16 label_member(s32 pad, s32 kind) {
    return kind < COLOR ? ARROWS + 2 * pad + kind : LABELS + 2 * pad + kind - COLOR;
}

void skins_select_start(void) {
    s32 i, kind;

    mp3_skins_reset();
    for (i = 0; i < 4; i++) {
        shown[i] = -1;
        stale[i] = 0;
        for (kind = 0; kind < LABELS_EACH; kind++) {
            labels[i][kind].picture = -1;
            labels[i][kind].kind = -1;
            labels[i][kind].on = 0;
        }
    }
    for (i = 0; i < REPLACED; i++) {
        replaced[i] = -1;
    }
    for (i = 0; i < TILES; i++) {
        portraits[i][0] = -1;
        portraits[i][1] = -1;
    }
}

static void picture_free(s16* picture) {
    if (*picture >= 0) {
        HuSprKill(*picture);
        *picture = -1;
    }
}

void picture_change(s16 group, s16 member, s16* mine, s32 file) {
    s16 before = *mine;

    *mine = func_8000B838_main(file);
    func_80055024_main(group, member, *mine, 0);
    picture_free(&replaced[replaced_at]);
    replaced[replaced_at] = before;
    replaced_at = (replaced_at + 1) % REPLACED;
}

void skins_close(void) {
    s32 i, kind;

    for (i = 0; i < REPLACED; i++) {
        picture_free(&replaced[i]);
    }
    for (i = 0; i < 4; i++) {
        for (kind = 0; kind < LABELS_EACH; kind++) {
            picture_free(&labels[i][kind].picture);
            labels[i][kind].on = 0;
        }
    }
    for (i = 0; i < TILES; i++) {
        picture_free(&portraits[i][0]);
        picture_free(&portraits[i][1]);
    }
}

// Has the label's sprite show what it says now.
static void label_read(s16 group, s32 pad, s32 at, s32 kind) {
    Label* label = &labels[pad][at];
    s16 member = label_member(pad, at);
    s32 first = label->picture < 0;

    label->width = mp3_label(kind, label_chr[pad]);
    label->kind = kind;
    picture_change(group, member, &label->picture, PICTURE);
    mp3_label(-1, 0);
    if (first) {
        HuSprPriSet(group, member, 500);
        HuSprAttrSet(group, member, 0x1000);
        func_80055458_main(group, member, 0x100);
    }
}

// The names under a row of portraits, moved apart where they would meet, and narrower where there is no room for them all.
static void names_lay_out(s16 group, Label** gap, s32* members, s32 count) {
    f32 half[4];
    f32 all = LABEL_GAP * (count - 1);
    f32 narrow = 1.0f, edge;
    s32 i, k;

    for (i = 1; i < count; i++) { // by their places, from the left
        Label* label = gap[i];
        s32 member = members[i];

        for (k = i; k > 0 && gap[k - 1]->x > label->x; k--) {
            gap[k] = gap[k - 1];
            members[k] = members[k - 1];
        }
        gap[k] = label;
        members[k] = member;
    }
    for (i = 0; i < count; i++) {
        half[i] = gap[i]->width * OUTFIT_SCALE / 2;
        all += 2 * half[i];
    }
    if (all > PANEL_RIGHT - PANEL_LEFT) {
        narrow = (PANEL_RIGHT - PANEL_LEFT) / all;
    }
    edge = PANEL_LEFT;
    for (i = 0; i < count; i++) {
        half[i] *= narrow;
        if (gap[i]->x < edge + half[i]) {
            gap[i]->x = edge + half[i];
        }
        edge = gap[i]->x + half[i] + LABEL_GAP * narrow;
    }
    edge = PANEL_RIGHT;
    for (i = count - 1; i >= 0; i--) {
        if (gap[i]->x > edge - half[i]) {
            gap[i]->x = edge - half[i];
        }
        edge = gap[i]->x - half[i] - LABEL_GAP * narrow;
        HuSprScaleSet(group, members[i], OUTFIT_SCALE * narrow, OUTFIT_SCALE);
        func_80054904_main(group, members[i], (s16)(gap[i]->x + 0.5f), (s16)gap[i]->y);
    }
}

static s32 names_meet(s32 a, s32 b) {
    Label* one = &labels[a][OUTFIT];
    Label* other = &labels[b][OUTFIT];
    f32 x = one->x - other->x;

    return a != b && one->on && other->on && one->y == other->y &&
           (x < 0 ? -x : x) < (one->full + other->full) * OUTFIT_SCALE / 2 + LABEL_GAP;
}

// Every cursor's labels where they go: those of one move for another's.
static void labels_place(s16 group, s16 (*places)[2]) {
    Label* row[4];
    s32 members[4];
    u8 done[4];
    s32 pad, i, kind, count;

    for (pad = 0; pad < 4; pad++) {
        for (kind = 0; kind < LABELS_EACH; kind++) {
            Label* label = &labels[pad][kind];

            if (!label->on) {
                if (label->picture >= 0) {
                    HuSprAttrSet(group, label_member(pad, kind), HIDDEN);
                }
                continue;
            }
            label->x = places[shown[pad]][0] - 6;
            label->y = places[shown[pad]][1] + 2;
            if (kind == OUTFIT) {
                label->y += NAME_AWAY;
            } else {
                f32 scale = kind == COLOR ? COLOR_SCALE : ARROW_SCALE;

                label->x += kind == LEFT ? -ARROW_AWAY : kind == RIGHT ? ARROW_AWAY : -COLOR_AWAY;
                label->y -= kind == COLOR ? COLOR_AWAY : 0;
                HuSprScaleSet(group, label_member(pad, kind), scale, scale);
                func_80054904_main(group, label_member(pad, kind), (s16)label->x, (s16)label->y);
            }
            HuSprAttrReset(group, label_member(pad, kind), HIDDEN);
        }
    }
    for (pad = 0; pad < 4; pad++) {
        done[pad] = !labels[pad][OUTFIT].on;
        kind = experimental[pad] ? EXPERIMENTAL : OUTFIT;
        for (i = 0; i < 4; i++) {
            if (!experimental[pad] && names_meet(pad, i)) {
                kind = OUTFIT_SHORT;
            }
        }
        if (labels[pad][OUTFIT].on && labels[pad][OUTFIT].kind != kind) {
            label_read(group, pad, OUTFIT, kind);
        }
    }
    for (i = 0; i < 4; i++) {
        count = 0;
        for (pad = i; !done[i] && pad < 4; pad++) {
            Label* label = &labels[pad][OUTFIT];

            if (!done[pad] && label->y == labels[i][OUTFIT].y) {
                row[count] = label;
                members[count++] = label_member(pad, OUTFIT);
                done[pad] = pad != i;
            }
        }
        if (count > 0) {
            done[i] = 1;
            names_lay_out(group, row, members, count);
        }
    }
}

static void labels_hide(s16 group, s32 pad, s16 (*places)[2]) {
    s32 kind, any = 0;

    for (kind = 0; kind < LABELS_EACH; kind++) {
        any |= labels[pad][kind].on;
        labels[pad][kind].on = 0;
    }
    if (any) {
        labels_place(group, places);
    }
}

void skins_hide(s16 group) {
    s32 pad, kind;

    for (pad = 0; pad < 4; pad++) {
        for (kind = 0; kind < LABELS_EACH; kind++) {
            if (labels[pad][kind].picture >= 0) {
                HuSprAttrSet(group, label_member(pad, kind), HIDDEN);
            }
        }
    }
}

// The labels of the pad's cursor, at the tile it is on.
static void labels_show(SkinCursor* cursor, s32 pad) {
    s32 at = cursor->cursor;
    s16 group = cursor->tiles[at].group;
    s32 outfits = 0, colors, kind;

    experimental[pad] = 0;
    if (at >= TILES) {
        label_chr[pad] = at - TILES;
        experimental[pad] = mp3_label(EXPERIMENTAL, label_chr[pad]) > 0;
        mp3_label(-1, 0);
        colors = bar_open() ? 0 : mp3_extra_name(at - TILES, 0, 0) - 1;
    } else {
        label_chr[pad] = D_80119C68_msetup[at];
        colors = bar_open() || bar_worn() ? 0 : mp3_looks(label_chr[pad], 1);
        outfits = squares_choices() && !bar_open() && !bar_worn() ? mp3_looks(label_chr[pad], 0) : 0;
    }
    for (kind = 0; kind < LABELS_EACH; kind++) {
        Label* label = &labels[pad][kind];

        label->on = (kind == COLOR ? colors : outfits) > 0 || (kind == OUTFIT && experimental[pad]);
        if (label->on && kind == OUTFIT) {
            label->full = mp3_label(experimental[pad] ? EXPERIMENTAL : OUTFIT, label_chr[pad]);
            mp3_label(-1, 0);
            label->kind = -1; // labels_place reads it
        } else if (label->on && label->picture < 0) {
            label_read(group, pad, kind, kind);
        }
    }
    labels_place(group, cursor->places);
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
        func_8010B82C_msetup(D_80119CC0_msetup[at]); // no skin: the game's own words
        return;
    }
    words_put(text_put(text_put(to, name), TEXT_PLAIN "\n"), description);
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

// Only on a party's select: what the game says of a character is about a board's items. Anywhere else (the Mini-Game
// Room, a duel) its guide says what to choose the whole time.
static void tell(s32 at) {
    if (!squares_party()) {
        return;
    }
    if (at >= TILES) {
        guide_tell_extra(at - TILES);
    } else {
        guide_tell(at);
    }
}

static void portraits_change(SkinTile* tile, s32 at) {
    picture_change(tile->group, tile->portrait, &portraits[at][0], D_80119D88_msetup[at]);
    picture_change(tile->group, tile->portrait_dim, &portraits[at][1], D_80119C70_msetup[at]);
}

static void labels_stale(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        stale[i] = 1;
    }
}

// Start, and L, R and Z while the bar is open.
static void bar_buttons(SkinCursor* cursor, u32 buttons) {
    s32 i;

    if ((buttons & START_BUTTON) && bar_press()) {
        HuAudFXPlay(SOUND_PRESS);
        labels_stale();
        return;
    }
    if (!bar_open()) {
        return;
    }
    if ((buttons & (L_BUTTON | R_BUTTON)) && bar_outfit((buttons & L_BUTTON) ? -1 : 1)) {
        HuAudFXPlay(SOUND_MOVE);
        labels_stale();
        for (i = 0; i < TILES; i++) {
            portraits_change(&cursor->tiles[i], i);
        }
    }
    if (buttons & Z_BUTTON) {
        HuAudFXPlay(bar_characters() ? SOUND_PRESS : SOUND_NO);
    }
}

u32 skins_buttons(SkinCursor* cursor, u32 buttons) {
    s32 pad = cursor->pad;
    s32 at = cursor->cursor;
    SkinTile* tile;
    s32 bar;

    if (pad < 0 || pad >= 4 || at < 0 || at >= TILES + EXTRAS_MAX) {
        return buttons;
    }
    tile = &cursor->tiles[at];
    bar = bar_open();
    if (bar && (buttons & B_PRESSED)) { // closes it, and the game, which would go back, hears of no button
        bar_press();
        HuAudFXPlay(SOUND_BACK);
        labels_stale();
        buttons = 0;
    }
    if ((buttons & A_BUTTON) && !squares_closed(at)) {
        labels_hide(tile->group, pad, cursor->places);
        shown[pad] = -1;
        return buttons;
    }
    bar_buttons(cursor, buttons);
    if (squares_closed(at)) { // the new characters are off now: up to the game's
        labels_hide(tile->group, pad, cursor->places);
        shown[pad] = -1;
        return UP | (buttons & B_PRESSED);
    }
    if (!bar && !bar_open() && (tile->taken == 0 || tile->taken == UNDER_CURSOR)) {
        if ((buttons & (L_BUTTON | R_BUTTON)) && at < TILES && squares_choices() && !bar_worn() &&
            mp3_outfit_step(D_80119C68_msetup[at], (buttons & L_BUTTON) ? -1 : 1)) {
            shown[pad] = at;
            labels_show(cursor, pad);
        }
        if ((buttons & Z_BUTTON) && (at >= TILES ? mp3_extra_step(at - TILES)
                                                 : !bar_worn() && mp3_color_step(D_80119C68_msetup[at]))) {
            if (at >= TILES) {
                squares_look(at - TILES);
            } else {
                portraits_change(tile, at);
            }
            shown[pad] = at;
            labels_show(cursor, pad); // a skin has no outfits
            tell(at);
        }
    }
    if (stale[pad]) {
        stale[pad] = 0;
        if (shown[pad] == at) {
            labels_show(cursor, pad);
        }
    }
    if (shown[pad] != at) {
        shown[pad] = at;
        labels_show(cursor, pad);
        if (at < TILES && cursor->player != pad && !mp3_skin_name(D_80119C68_msetup[at], 0, 0)) {
            return buttons; // a computer player's: the game tells of the character itself
        }
        tell(at);
    }
    return buttons;
}
