// The extra characters' squares on the character select (func_80111650_msetup), in a third row under the game's two, while
// Party Extras is On and the select is a party's. src/game/extra_characters.cpp holds the characters.
//
// The screen keeps its eight tiles and their places in its own frame, and its loops count to eight. squares_make copies them
// here and adds the extra ones, and us.toml's hooks in the screen, in a cursor's process (func_80110954_msetup) and in the
// panel's opening (func_8010E52C_msetup) ask here instead. With the squares closed each of these gives back what the game
// had. A tile's number is its place in the arrays: 0 to 7 the game's, then the extra characters in their order.
//
// What the screen gives for an extra character is EXTRA_CODE and its number, until squares_done: a player who picked one
// gets the number of a character that nobody in the party is (mp3_extras_play), and its files show the extra one.

#include "patches.h"
#include "extra_squares.h"

s32 mp3_looks(s32 chr, s32 colors);
s32 mp3_extras(void);
s32 mp3_label(s32 kind, s32 chr);
s32 mp3_extra_portrait(s32 square, s32 dim);
s32 mp3_extra_pick(s32 square);
void mp3_extras_play(u8* characters, s32 cancelled);

#define UP 0x0800
#define DOWN 0x0400
#define HIDDEN 0x8000
#define PARTY 0
#define PANEL_Z -280.0f
#define PANEL_Y 300.0f
#define PANEL_STRETCH 0.48f // of its height, that the panel grows with a third row
#define LABEL_ROOM 10 // that it grows for the labels under the last row (patches/skins.c)
#define BOX_ROOM 6 // down that all of it goes for the party's outfit's box over it (patches/board_outfits.c)
#define PANEL_WIDE 1.04f // its width with outfits to pick, for the arrows beside the portraits at its sides

extern s16 D_8011A938_msetup; // what the characters are for

static SkinTile tiles[TILES + EXTRAS_MAX];
static s16 places[TILES + EXTRAS_MAX][2];
static s16 pictures[EXTRAS_MAX][2]; // the extra portraits' sprites
static u8 taken[TILES + EXTRAS_MAX];
static s32 extras; // squares there are now, 0 with the select closed
static s16 screen_group;
static f32 panel_grows; // of its height, 0 for the game's own panel
static f32 panel_wide; // 1 for the game's own
static f32 panel_y;
static s32 panel_down; // pixels

typedef union {
    u32 bits;
    f32 value;
} Bits;

// The first extra tile's portrait is the group's member at PORTRAITS_EXTRA, then its dim one.
static s16 member(s32 extra, s32 dim) {
    return PORTRAITS_EXTRA + 2 * extra + dim;
}

s32 squares_party(void) {
    return D_8011A938_msetup == PARTY;
}

// The panel keeps its top where it was, but for panel_down: its middle goes down by half of what it grows, `y`, of which
// `row` is a row.
static void panel_grow(s32 y, s32 row) {
    Vec at = { 0.0f, PANEL_Y, PANEL_Z };
    Vec2f high, low;

    Hu3DCam3DToScreen(0, &at, &high);
    at.y = PANEL_Y - 100.0f;
    Hu3DCam3DToScreen(0, &at, &low);
    panel_y = PANEL_Y - (panel_down + y / 2.0f) * 100.0f / (low.y - high.y);
    panel_grows = PANEL_STRETCH * y / row;
}

void squares_make(SkinTile* own, s16 (*own_places)[2], s32 group) {
    s32 count = squares_party() ? mp3_extras() : 0;
    s32 i, dim, middle, x, y, room = 0;

    extras = 0;
    screen_group = group;
    panel_grows = 0.0f;
    panel_wide = 1.0f;
    panel_down = 0;
    y = own_places[TILES - 1][1] - own_places[0][1];
    for (i = 0; squares_party() && i < TILES; i++) {
        if (mp3_looks(i, 0) > 0) {
            panel_wide = PANEL_WIDE;
            break;
        }
    }
    if (board_outfits_make(group)) {
        panel_down = BOX_ROOM;
        for (i = 0; i < TILES; i++) {
            own_places[i][1] += BOX_ROOM;
            for (dim = 0; dim < 2; dim++) {
                func_80054904_main(group, dim ? own[i].portrait_dim : own[i].portrait, own_places[i][0] - 6,
                    own_places[i][1] + 2);
            }
        }
    }
    if (count <= 0) {
        if (panel_wide > 1.0f || panel_down) {
            panel_grow(panel_wide > 1.0f ? LABEL_ROOM : 0, y);
        }
        return;
    }
    if (count > EXTRAS_MAX) {
        count = EXTRAS_MAX;
    }
    middle = 0;
    for (i = 0; i < TILES; i++) {
        tiles[i] = own[i];
        places[i][0] = own_places[i][0];
        places[i][1] = own_places[i][1];
        middle += own_places[i][0];
    }
    middle /= TILES;
    x = own_places[1][0] - own_places[0][0];
    for (i = 0; i < count; i++) {
        SkinTile* tile = &tiles[TILES + i];

        if (mp3_label(EXPERIMENTAL, i) > 0) {
            room = LABEL_ROOM;
        }
        mp3_label(-1, 0);
        tile->group = group;
        tile->portrait = member(i, 0);
        tile->portrait_dim = member(i, 1);
        tile->taken = 0;
        places[TILES + i][0] = middle + (2 * i - (count - 1)) * x / 2;
        places[TILES + i][1] = own_places[TILES - 1][1] + y;
        for (dim = 0; dim < 2; dim++) {
            s16 m = member(i, dim);

            // The file is the game's own character's; what is read is the extra one's until the native is told -1.
            pictures[i][dim] = func_8000B838_main(mp3_extra_portrait(i, dim));
            mp3_extra_portrait(-1, 0);
            func_80055458_main(group, m, 0x100);
            HuSprAttrReset(group, m, 0xFFFF);
            HuSprAttrSet(group, m, 0x9000);
            HuSprScaleSet(group, m, 1.0f, 1.0f);
            func_800550F4_main(group, m, 0);
            func_80055024_main(group, m, pictures[i][dim], 0);
            HuSprPriSet(group, m, 0x258);
            func_80054904_main(group, m, places[TILES + i][0] - 6, places[TILES + i][1] + 2);
        }
    }
    panel_grow(y + room, y);
    extras = count;
}

void squares_look(s32 extra) {
    s32 dim;

    for (dim = 0; dim < 2; dim++) {
        picture_change(tiles[TILES + extra].group, member(extra, dim), &pictures[extra][dim],
            mp3_extra_portrait(extra, dim));
        mp3_extra_portrait(-1, 0);
    }
}

s32 squares_count(void) {
    return extras ? TILES + extras : TILES;
}

SkinTile* squares_tiles(SkinTile* given) {
    return extras ? tiles : given;
}

void* squares_places(void* given) {
    return extras ? places : given;
}

// `given`, whether a loop goes on for the tile numbered `at`.
s32 squares_more(s32 at, s32 given) {
    return extras ? (s16)at < TILES + extras : given;
}

// `given`, the character of the tile.
s32 squares_code(s32 at, s32 given) {
    at = (s16)at;
    return extras && at >= TILES ? EXTRA_CODE + at - TILES : given;
}

// `given`, the laugh of the tile's character as it is picked.
s32 squares_sound(s32 at, s32 given) {
    at = (s16)at;
    return extras && at >= TILES ? mp3_extra_pick(at - TILES) : given;
}

u32 squares_panel_y(u32 given) {
    Bits y;

    y.value = panel_y;
    return panel_grows > 0.0f || panel_down ? y.bits : given;
}

// The panel's scale up and down, `given` the one across.
u32 squares_panel_scale(u32 given) {
    Bits scale;

    scale.bits = given;
    scale.value *= 1.0f + panel_grows;
    return scale.bits;
}

// And across.
u32 squares_panel_width(u32 given) {
    Bits scale;

    scale.bits = given;
    scale.value *= panel_wide;
    return scale.bits;
}

// Which tiles a cursor can't go to, for the game's search of the next one.
u8* squares_taken(u8* given) {
    s32 i;

    if (!extras) {
        return given;
    }
    for (i = 0; i < TILES + extras; i++) {
        taken[i] = tiles[i].taken;
    }
    return taken;
}

// `given`, the tile the game's search found from tile `from`, -1 for none. It looks straight up and down only, and a row of
// few squares is not under every square of the others: the nearest free one of the next row that has any.
s32 squares_next(s32 given, s32 from, s32 buttons) {
    s32 best = -1, best_away = 0, i;

    if (!extras || (s16)given >= 0 || !(buttons & (UP | DOWN))) {
        return given;
    }
    for (i = 0; i < TILES + extras; i++) {
        s32 x = places[i][0] - places[from][0];
        s32 y = (buttons & UP) ? places[from][1] - places[i][1] : places[i][1] - places[from][1];
        s32 away = 8 * y + (x < 0 ? -x : x);

        if (y > 8 && tiles[i].taken == 0 && (best < 0 || away < best_away)) {
            best = i;
            best_away = away;
        }
    }
    return best;
}

void squares_fade(s32 alpha, s32 dims) {
    s32 i;

    for (i = 0; i < extras; i++) {
        func_80055458_main(tiles[TILES + i].group, member(i, 0), alpha);
        if (dims) {
            func_80055458_main(tiles[TILES + i].group, member(i, 1), alpha);
        }
    }
    board_outfits_fade(alpha);
    if (dims) {
        skins_hide(screen_group);
    }
}

void squares_show(void) {
    s32 i;

    for (i = 0; i < extras; i++) {
        HuSprAttrReset(tiles[TILES + i].group, member(i, 0), HIDDEN);
    }
}

void squares_hide(void) {
    s32 i;

    for (i = 0; i < extras; i++) {
        HuSprAttrSet(tiles[TILES + i].group, member(i, 0), HIDDEN);
        HuSprAttrSet(tiles[TILES + i].group, member(i, 1), HIDDEN);
    }
    board_outfits_fade(0);
    skins_hide(screen_group);
}

// The players' characters are known, or the player went back.
void squares_done(u8* characters, s32 cancelled) {
    if (extras) {
        mp3_extras_play(characters, cancelled);
    }
}

// The screen's sprite group is gone.
void squares_close(void) {
    s32 i;

    for (i = 0; i < extras; i++) {
        HuSprKill(pictures[i][0]);
        HuSprKill(pictures[i][1]);
    }
    extras = 0;
    board_outfits_close();
    skins_close();
}
