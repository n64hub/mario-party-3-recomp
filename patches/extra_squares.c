// The extra characters' squares on the character select (func_80111650_msetup) of a party and of the Mini-Game Room, in a
// third row under the game's two.
// src/game/extra_characters.cpp holds the characters. The bar over the panel (patches/select_bar.c) turns them on and off
// while the select is up: the panel grows by the row and the portraits come in, or the other way.
//
// The screen keeps its eight tiles and their places in its own frame, and its loops count to eight. squares_make copies them
// here and adds the extra ones, and us.toml's hooks in the screen, in a cursor's process (func_80110954_msetup) and in the
// panel's opening (func_8010E52C_msetup) ask here instead. Where there can be no extra ones each gives back what the game
// had; while they are only off the arrays are these, and everything that counts tiles counts the game's eight. A tile's number is its place in the arrays: 0 to 7 the game's, then the extra characters in their order.
//
// What the screen gives for an extra character is EXTRA_CODE and its number, until squares_done: a player who picked one
// gets the number of a character that nobody in the party is (mp3_extras_play), and its files show the extra one.

#include "patches.h"
#include "extra_squares.h"
#include "game/camera.h"

s32 mp3_looks(s32 chr, s32 colors);
s32 mp3_extras(void);
s32 mp3_new_characters(s32 set);
s32 mp3_label(s32 kind, s32 chr);
s32 mp3_extra_portrait(s32 square, s32 dim);
s32 mp3_extra_pick(s32 square);
void mp3_extras_play(u8* characters, s32 cancelled, s32 kept);

#define UP 0x0800
#define DOWN 0x0400
#define HIDDEN 0x8000
#define UNDER_CURSOR 0x10
#define PARTY 0
#define ROOM 5 // the Mini-Game Room from Party Mode; from Story Mode it is 6, where player 1 is the story's character
#define PANEL_Z -280.0f
#define PANEL_Y 300.0f
#define PANEL_STRETCH 0.48f // of its height, that the panel grows with a third row
#define LABEL_ROOM 10 // that it grows for the labels under the last row (patches/skins.c)
#define BOX_ROOM 6 // down that all of it goes for the bar over it (patches/select_bar.c)
#define PANEL_SCALE 1.2f // the game's own
#define ROW_STEPS 12 // frames that the row takes to come and go
// Where the panel stands in place of PANEL_Z. The star's tip reaches up behind the third row, at a z of -254 to about -120
// there, in front of the game's panel, and the guide beside it stands at 197, over the panel's corner.
#define PANEL_NEAR_Z -20.0f
#define PANEL_WIDE 1.04f // its width with outfits to pick, for the arrows beside the portraits at its sides

extern s16 D_8011A938_msetup; // what the characters are for

static SkinTile tiles[TILES + EXTRAS_MAX];
static s16 places[TILES + EXTRAS_MAX][2];
static s16 pictures[EXTRAS_MAX][2]; // the extra portraits' sprites
static u8 taken[TILES + EXTRAS_MAX];
static s32 made; // extra squares there can be, 0 with the select closed
static s32 extras; // that there are now: as many, or 0 while they are off
static u8 loaded; // their portraits are
static u8 closing; // the screen is
static s8 row; // 0 off, ROW_STEPS there
static s16 row_height; // of the game's two, in pixels
static s16 row_room; // under the extra ones' for their labels
static s16 fade; // the screen's portraits', 0 to 0x100
static s16 panel; // its model
static s16 screen_group;
static f32 panel_grows; // of its height, 0 for the game's own panel
static f32 panel_wide; // 1 for the game's own
static f32 panel_y;
static f32 panel_z;
static f32 panel_near = 1.0f; // of its distance from the camera and of its size, 1 for the game's own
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

s32 squares_choices(void) {
    return squares_party() || D_8011A938_msetup == ROOM;
}

// The panel for as much of the row as there is. It keeps its top where it was, but for panel_down: its middle goes down by
// half of what it grows. It comes nearer along the camera's own lines, as much smaller as it is nearer: the picture of it
// stays the same, and what stands between the two places is behind it.
static void panel_measure(void) {
    Vec* eye = &gCameraList[0].pos;
    Vec at = { 0.0f, PANEL_Y, PANEL_Z };
    Vec2f high, low;
    f32 grows = panel_wide > 1.0f ? LABEL_ROOM : 0.0f;

    grows += (row_height + row_room - grows) * eased((f32)row / ROW_STEPS);
    Hu3DCam3DToScreen(0, &at, &high);
    at.y = PANEL_Y - 100.0f;
    Hu3DCam3DToScreen(0, &at, &low);
    panel_y = PANEL_Y - (panel_down + grows / 2.0f) * 100.0f / (low.y - high.y);
    panel_grows = PANEL_STRETCH * grows / row_height;
    panel_z = PANEL_Z;
    panel_near = 1.0f;
    if (squares_choices() && eye->z > PANEL_NEAR_Z) {
        panel_near = (eye->z - PANEL_NEAR_Z) / (eye->z - PANEL_Z);
        panel_y = eye->y + (panel_y - eye->y) * panel_near;
        panel_z = PANEL_NEAR_Z;
    }
}

static void portraits_fade(s32 dims) {
    s16 alpha = (s16)(fade * eased((f32)row / ROW_STEPS));
    s32 i;

    for (i = 0; loaded && i < made; i++) {
        func_80055458_main(screen_group, member(i, 0), alpha);
        if (dims) {
            func_80055458_main(screen_group, member(i, 1), alpha);
        }
    }
}

// The extra squares' sprites, all hidden.
static void portraits_load(void) {
    s32 i, dim;

    if (loaded) {
        return;
    }
    loaded = 1;
    for (i = 0; i < made; i++) {
        for (dim = 0; dim < 2; dim++) {
            s16 m = member(i, dim);

            // The file is the game's own character's; what is read is the extra one's until the native is told -1.
            pictures[i][dim] = func_8000B838_main(mp3_extra_portrait(i, dim));
            mp3_extra_portrait(-1, 0);
            func_80055458_main(screen_group, m, 0x100);
            HuSprAttrReset(screen_group, m, 0xFFFF);
            HuSprAttrSet(screen_group, m, 0x9000);
            HuSprScaleSet(screen_group, m, 1.0f, 1.0f);
            func_800550F4_main(screen_group, m, 0);
            func_80055024_main(screen_group, m, pictures[i][dim], 0);
            HuSprPriSet(screen_group, m, 0x258);
            func_80054904_main(screen_group, m, places[TILES + i][0] - 6, places[TILES + i][1] + 2);
        }
    }
}

// Each square's portrait, the dim one under a cursor as the game has it, or neither.
static void portraits_show(s32 show) {
    s32 i, dim;

    for (i = 0; loaded && i < made; i++) {
        for (dim = 0; dim < 2; dim++) {
            if (show && dim == (tiles[TILES + i].taken != 0)) {
                HuSprAttrReset(screen_group, member(i, dim), HIDDEN);
            } else {
                HuSprAttrSet(screen_group, member(i, dim), HIDDEN);
            }
        }
    }
}

void squares_make(SkinTile* own, s16 (*own_places)[2], s32 group) {
    s32 count = squares_choices() ? mp3_extras() : 0;
    s32 i, dim, middle, x;

    made = 0;
    extras = 0;
    loaded = 0;
    closing = 0;
    row = 0;
    row_room = 0;
    fade = 0;
    panel = -1;
    screen_group = group;
    panel_wide = 1.0f;
    panel_down = 0;
    row_height = own_places[TILES - 1][1] - own_places[0][1];
    for (i = 0; squares_choices() && i < TILES; i++) {
        if (mp3_looks(i, 0) > 0) {
            panel_wide = PANEL_WIDE;
            break;
        }
    }
    if (bar_make(group)) {
        panel_down = BOX_ROOM;
        for (i = 0; i < TILES; i++) {
            own_places[i][1] += BOX_ROOM;
            for (dim = 0; dim < 2; dim++) {
                func_80054904_main(group, dim ? own[i].portrait_dim : own[i].portrait, own_places[i][0] - 6,
                    own_places[i][1] + 2);
            }
        }
    }
    if (count > 0) {
        made = count > EXTRAS_MAX ? EXTRAS_MAX : count;
        middle = 0;
        for (i = 0; i < TILES; i++) {
            tiles[i] = own[i];
            places[i][0] = own_places[i][0];
            places[i][1] = own_places[i][1];
            middle += own_places[i][0];
        }
        middle /= TILES;
        x = own_places[1][0] - own_places[0][0];
        for (i = 0; i < made; i++) {
            SkinTile* tile = &tiles[TILES + i];

            if (mp3_label(EXPERIMENTAL, i) > 0) {
                row_room = LABEL_ROOM;
            }
            mp3_label(-1, 0);
            tile->group = group;
            tile->portrait = member(i, 0);
            tile->portrait_dim = member(i, 1);
            tile->taken = 0;
            places[TILES + i][0] = middle + (2 * i - (made - 1)) * x / 2;
            places[TILES + i][1] = own_places[TILES - 1][1] + row_height;
        }
        if (mp3_new_characters(-1) > 0) {
            extras = made;
            row = ROW_STEPS;
            portraits_load();
        }
    }
    panel_measure();
}

s32 squares_turn(void) {
    s32 i;

    if (made == 0 || closing) {
        return 0;
    }
    for (i = 0; extras && i < made; i++) {
        s16 by = tiles[TILES + i].taken;

        if (by != 0 && by != UNDER_CURSOR) {
            return 0;
        }
    }
    mp3_new_characters(extras == 0);
    extras = extras ? 0 : made;
    if (extras) {
        portraits_load();
        portraits_fade(1);
        portraits_show(1);
    }
    return 1;
}

s32 squares_closed(s32 at) {
    return !extras && at >= TILES && at < TILES + made;
}

void squares_step(void) {
    s32 to = extras ? ROW_STEPS : 0;

    if (made == 0 || closing) {
        return;
    }
    if (row != to) {
        row += row < to ? 1 : -1;
        panel_measure();
        if (panel >= 0) {
            f32 scale = PANEL_SCALE * panel_near;

            Hu3DModelPosSet(panel, 0.0f, panel_y, panel_z);
            Hu3DModelScaleSet(panel, scale * panel_wide, scale * (1.0f + panel_grows), scale);
        }
        portraits_fade(1);
    }
    if (row == 0) {
        portraits_show(0); // the game shows one again as the last cursor leaves it
    }
}

void squares_look(s32 extra) {
    s32 dim;

    for (dim = 0; loaded && dim < 2; dim++) {
        picture_change(tiles[TILES + extra].group, member(extra, dim), &pictures[extra][dim],
            mp3_extra_portrait(extra, dim));
        mp3_extra_portrait(-1, 0);
    }
}

s32 squares_count(void) {
    return extras ? TILES + extras : TILES;
}

SkinTile* squares_tiles(SkinTile* given) {
    return made ? tiles : given;
}

void* squares_places(void* given) {
    return made ? places : given;
}

// `given`, whether a loop goes on for the tile numbered `at`.
s32 squares_more(s32 at, s32 given) {
    return extras ? (s16)at < TILES + extras : given;
}

// `given`, the character of the tile.
s32 squares_code(s32 at, s32 given) {
    at = (s16)at;
    return made && at >= TILES ? EXTRA_CODE + at - TILES : given;
}

// `given`, the laugh of the tile's character as it is picked.
s32 squares_sound(s32 at, s32 given) {
    at = (s16)at;
    return made && at >= TILES ? mp3_extra_pick(at - TILES) : given;
}

u32 squares_panel_y(u32 given, s32 model) {
    Bits y;

    panel = model;
    y.value = panel_y;
    return panel_grows > 0.0f || panel_down || panel_near < 1.0f ? y.bits : given;
}

u32 squares_panel_z(u32 given) {
    Bits z;

    z.value = panel_z;
    return panel_near < 1.0f ? z.bits : given;
}

// The panel's scale up and down, `given` the game's, which is the same all three ways.
u32 squares_panel_scale(u32 given) {
    Bits scale;

    scale.bits = given;
    scale.value *= panel_near * (1.0f + panel_grows);
    return scale.bits;
}

// And across.
u32 squares_panel_width(u32 given) {
    Bits scale;

    scale.bits = given;
    scale.value *= panel_near * panel_wide;
    return scale.bits;
}

// And front to back.
u32 squares_panel_depth(u32 given) {
    Bits scale;

    scale.bits = given;
    scale.value *= panel_near;
    return scale.bits;
}

// Which tiles a cursor can't go to, for the game's search of the next one.
u8* squares_taken(u8* given) {
    s32 i;

    if (!made) {
        return given;
    }
    for (i = 0; i < TILES + made; i++) {
        taken[i] = tiles[i].taken;
    }
    return taken;
}

// `given`, the tile the game's search found from tile `from`, -1 for none. It looks straight up and down only, and a row of
// few squares is not under every square of the others: the nearest free one of the next row that has any. From a square that
// is off too.
s32 squares_next(s32 given, s32 from, s32 buttons) {
    s32 best = -1, best_away = 0, i;

    if (!made || (s16)given >= 0 || !(buttons & (UP | DOWN))) {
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
    fade = alpha;
    if (dims) { // the screen closes: a row on its way is there or not
        closing = 1;
        row = extras ? ROW_STEPS : 0;
    }
    portraits_fade(dims);
    bar_fade(alpha);
    if (dims) {
        skins_hide(screen_group);
    }
}

void squares_show(void) {
    if (extras) {
        portraits_show(1);
    }
}

void squares_hide(void) {
    portraits_show(0);
    bar_fade(0);
    skins_hide(screen_group);
}

// The players' characters are known, or the player went back. Only a party is saved and gone on with, its new characters
// with it.
void squares_done(u8* characters, s32 cancelled) {
    if (made) {
        mp3_extras_play(characters, cancelled, squares_party());
    }
}

// The screen's sprite group is gone.
void squares_close(void) {
    s32 i;

    for (i = 0; loaded && i < made; i++) {
        HuSprKill(pictures[i][0]);
        HuSprKill(pictures[i][1]);
    }
    made = 0;
    extras = 0;
    loaded = 0;
    // The setup's later panels (the computers' levels) open through the same function, at the game's own size.
    panel = -1;
    panel_grows = 0.0f;
    panel_wide = 1.0f;
    panel_near = 1.0f;
    panel_down = 0;
    bar_close();
    skins_close();
}
