// Slot Synch (overlay 0x14): what stands past its picture's sides in a window wider than the picture is zoomed to
// (widescreen.c's sided_scenes, mario-party-trinity-recomp#1038, #1107).
//
// Its stage is a picture of the screen's size in four sheets, which func_8010A2C4 loads one after the other: the sky
// over the stands (0x350007, lines 0 to 83), the stands (0x350008, 84 to 137), the house (0x350009), and the stage's
// wall and floor (0x35000A, 138 to 239). Zoomed until it filled a 16:9 window it lost the house's roof and the
// players' feet. Zoomed less, its sides need more of the same stage: its sky and flags, the stands and the crowd in
// them, the bricks and the floor go on past them.
//
// The stage is made here from the picture's own outer SIDE_COLUMNS columns on each side, mirrored at its edge and again
// at each SIDE_COLUMNS past it, so that every joint has the same column on both sides of it. The stage bends away from
// its middle, its lines up to 6 lower at a column SIDE_COLUMNS in than at the edge: each column is moved up by as much
// and, next to the picture, by what the line still climbs there, less and less until it is level (sides_make), so that
// no line breaks or turns at the edge. Above the stands is the sky of the picture's middle, which has no cloud, next to
// the picture the ends of the two clouds its edges cut through (cloud_tops), and a flag a piece, one of the picture's.
//
// The crowd is the game's own: each of its 24 that cheer has copies CROWD_PITCH further out, which do as it does.
//
// src/game/scene_sides.cpp draws the stage, in any window; it and the crowd are made in every window, so that the
// game's memory doesn't depend on its shape.

#include "patches.h"
#include "game/data.h"
#include "game/sprite.h"
#include "slot_synch.h"

// The shape the game plays by, the same on every copy in a match.
f32 mp_play_aspect_ratio(void);

// A sheet, as the game's files have it: where its colours (RGBA 5551) start, its size, its bits a pixel, its pixels.
#define SHEET_COLORS 0x0C
#define SHEET_WIDTH 0x14
#define SHEET_HEIGHT 0x16
#define SHEET_BITS 0x19
#define SHEET_PIXELS 0x2C

#define PICTURE_W 320
#define SKY_ROWS 81
// A column of the sky with no cloud in it.
#define SKY_COLUMN 150
#define CLOUD_COLUMNS 20
#define OPAQUE 1
// The picture's outermost columns, which a TV doesn't show: their colours are off, a line down the stage at its edge.
#define EDGE_COLUMNS 2

// The pieces of a side from the picture outward: the one next to it, the ones past it.
#define PIECE_NEAR 0
#define PIECE_FAR 1
#define PIECE_FARTHER 2

u16 slot_synch_sides[2][SIDE_PIECES][SIDES_ROWS][SIDES_W] __attribute__((aligned(16)));

// The line each cloud's end starts at, a column at a time from the picture's edge outward, 0 past its end.
static const u8 cloud_tops[2][CLOUD_COLUMNS] = {
    { 62, 63, 64, 66, 67, 69, 70, 71, 71, 72, 72, 73, 74, 75, 77, 79 },
    { 50, 53, 55, 57, 58, 58, 59, 59, 60, 61, 62, 63, 65, 67, 69, 72, 75, 78 },
};

// The picture's yellow and red flags that stand before the blue sky: the column each starts at, FLAG_COLUMNS wide. On
// the sides they stand FLAG_RISE lines higher, as the picture's outer ones do, their poles (the first POLE_COLUMNS) as
// much longer, and by turns, as the picture's do.
#define FLAG_COLUMNS 28
#define FLAG_TOP 58
#define FLAG_BOTTOM 82
#define FLAG_RISE 6
#define POLE_COLUMNS 7
static const s16 flag_columns[2] = { 65, 219 };
// The column of a piece each side's flags start at: the whole flag within the piece.
static const u8 flag_places[2] = { 14, 6 };

// How much lower the stage's line at a row is SIDE_COLUMNS in from the edge than at it, in hundredths of a line;
// between two rows as far between, and in between the edge and there as far as the column is.
typedef struct {
    u8 row;
    s16 lower;
} Bend;

static const Bend side_bend[] = {
    { 81, 220 }, { 82, 220 }, { 97, 0 },    { 104, 100 },  { 112, 70 },   { 120, 0 },
    { 128, -50 }, { 134, -50 }, { 138, 0 }, { 146, -125 }, { 195, -620 }, { 239, 0 },
};
// Above this row is the stands' wall, level from the picture's edge on.
#define WALL_BOTTOM 97

// The column of a piece's texture that is out columns from its inner edge.
static s32 piece_column(s32 side, s32 out) {
    return (side == 0) ? (SIDE_COLUMNS - out) : (1 + out);
}

static u8* sheet_pixel(u8* sheet, s32 x, s32 y) {
    s32 width = *(const u16*)(sheet + SHEET_WIDTH);

    return sheet + SHEET_PIXELS + ((sheet[SHEET_BITS] == 8) ? (y * width + x) : (y * (width / 2) + x / 2));
}

static s32 sheet_index(u8* sheet, s32 x, s32 y) {
    s32 index = *sheet_pixel(sheet, x, y);

    if (sheet[SHEET_BITS] == 8) {
        return index;
    }
    return (x & 1) ? (index & 0xF) : (index >> 4);
}

static void sheet_index_set(u8* sheet, s32 x, s32 y, s32 index) {
    u8* pixel = sheet_pixel(sheet, x, y);

    if (sheet[SHEET_BITS] == 8) {
        *pixel = index;
    } else if (x & 1) {
        *pixel = (*pixel & 0xF0) | index;
    } else {
        *pixel = (*pixel & 0x0F) | (index << 4);
    }
}

static u16 sheet_color(u8* sheet, s32 x, s32 y) {
    const u16* colors = (const u16*)(sheet + *(const u32*)(sheet + SHEET_COLORS));

    return colors[sheet_index(sheet, x, y)] | OPAQUE;
}

// The picture's outer columns under the sky, in a sheet whose first line is at top, from the edge inward, into the
// first piece's places from its inner edge outward. In a wide window the picture's own outermost columns become the
// ones next to them too.
static void sides_take(u8* sheet, s32 top) {
    s32 height = *(const u16*)(sheet + SHEET_HEIGHT);
    s32 wide = mp_play_aspect_ratio() > 4.0f / 3.0f + 0.01f;
    s32 side, in, y;

    for (side = 0; side < 2; side++) {
        for (y = (top < SKY_ROWS) ? (SKY_ROWS - top) : 0; (y < height) && (top + y < SIDES_ROWS); y++) {
            for (in = SIDE_COLUMNS - 1; in >= 0; in--) {
                s32 from = (in < EDGE_COLUMNS) ? EDGE_COLUMNS : in;
                s32 x = (side == 0) ? in : (PICTURE_W - 1 - in);

                from = (side == 0) ? from : (PICTURE_W - 1 - from);
                slot_synch_sides[side][PIECE_NEAR][top + y][piece_column(side, in)] = sheet_color(sheet, from, y);
                if (wide && (x != from)) {
                    sheet_index_set(sheet, x, y, sheet_index(sheet, from, y));
                }
            }
        }
    }
}

// The flag at column from of the sky's sheet into a piece's sky, its pixels that are not the sky's.
static void flag_put(u16 (*texture)[SIDES_W], s32 place, u8* sheet, s32 from) {
    s32 x, y;

    for (y = FLAG_TOP - FLAG_RISE; y < SKY_ROWS; y++) {
        s32 row = y + FLAG_RISE;
        s32 columns = FLAG_COLUMNS;

        if (row >= FLAG_BOTTOM) {
            row = FLAG_BOTTOM;
            columns = POLE_COLUMNS;
        }
        for (x = 0; x < columns; x++) {
            u16 color = sheet_color(sheet, from + x, row);

            // The sky and its clouds are the only things there with this much blue.
            if (((color >> 1) & 0x1F) < 25) {
                texture[y][place + x] = color;
            }
        }
    }
}

// The pieces' sky, from its sheet.
static void sides_sky(u8* sheet) {
    u16 white = sheet_color(sheet, 10, 70);
    // The clouds' edge, two lines over their white, as the left one has it at the picture's edge.
    u16 rim[2];
    s32 side, piece, x, y;

    rim[0] = sheet_color(sheet, 0, cloud_tops[0][0] - 1);
    rim[1] = sheet_color(sheet, 0, cloud_tops[0][0] - 2);
    for (side = 0; side < 2; side++) {
        for (piece = 0; piece < SIDE_PIECES; piece++) {
            u16(*texture)[SIDES_W] = slot_synch_sides[side][piece];

            for (y = 0; y < SKY_ROWS; y++) {
                u16 sky = sheet_color(sheet, SKY_COLUMN, y);

                for (x = 1; x <= SIDE_COLUMNS; x++) {
                    texture[y][x] = sky;
                }
            }
            for (x = 0; (piece == PIECE_NEAR) && (x < CLOUD_COLUMNS); x++) {
                s32 column = piece_column(side, x);
                s32 top = cloud_tops[side][x];

                if (top == 0) {
                    continue;
                }
                texture[top - 2][column] = rim[1];
                texture[top - 1][column] = rim[0];
                for (y = top; y < SKY_ROWS; y++) {
                    texture[y][column] = white;
                }
            }
            flag_put(texture, flag_places[side], sheet, flag_columns[piece & 1]);
        }
    }
}

// The colour part / 1024 of the way from a to b.
static u16 color_between(u16 a, u16 b, s32 part) {
    s32 color = OPAQUE;
    s32 shift;

    for (shift = 1; shift <= 11; shift += 5) {
        s32 from = (a >> shift) & 0x1F;
        s32 to = (b >> shift) & 0x1F;

        color |= ((from * 1024 + (to - from) * part + 512) >> 10) << shift;
    }
    return color;
}

// The colour of a column of the picture's at a row in 1024ths.
static u16 column_color(const u16* column, s32 row) {
    s32 y;

    if (row >= (SIDES_ROWS - 1) * 1024) {
        return column[SIDES_ROWS - 1];
    }
    y = row >> 10;
    return color_between(column[y], column[y + 1], row & 1023);
}

// The pieces under the sky, from the picture's columns sides_take put in the first ones.
static void sides_make(void) {
    u16 column[SIDES_ROWS];
    s32 side, piece, in, y;

    for (side = 0; side < 2; side++) {
        u16(*pieces)[SIDES_ROWS][SIDES_W] = slot_synch_sides[side];

        for (in = 0; in < SIDE_COLUMNS; in++) {
            const Bend* bend = side_bend;
            s32 place = piece_column(side, in);

            for (y = 0; y < SIDES_ROWS; y++) {
                column[y] = pieces[PIECE_NEAR][y][place];
            }
            for (y = SKY_ROWS; y < SIDES_ROWS; y++) {
                s32 lower, near, far;
                u16 color;

                while (y > bend[1].row) {
                    bend++;
                }
                lower = bend[0].lower * 1024 / 100 +
                        (bend[1].lower - bend[0].lower) * 1024 / 100 * (y - bend[0].row) / (bend[1].row - bend[0].row);
                // Mirrored and made level, a column is in / SIDE_COLUMNS of lower up. The line's own climb at the edge
                // goes on past it, slower by as much a column until it has stopped at the piece's end, half of lower up.
                near = 2 * SIDE_COLUMNS * in;
                far = near;
                if (y >= WALL_BOTTOM) {
                    near += 2 * SIDE_COLUMNS * in - in * in;
                    far += SIDE_COLUMNS * SIDE_COLUMNS;
                }
                near = y * 1024 + lower * near / (2 * SIDE_COLUMNS * SIDE_COLUMNS);
                far = y * 1024 + lower * far / (2 * SIDE_COLUMNS * SIDE_COLUMNS);
                pieces[PIECE_NEAR][y][place] = column_color(column, near);
                color = column_color(column, far);
                pieces[PIECE_FAR][y][piece_column(side, SIDE_COLUMNS - 1 - in)] = color;
                pieces[PIECE_FARTHER][y][place] = color;
            }
        }
        // The columns beside each piece's, its neighbours' nearest ones, for its edges to be filtered with.
        for (piece = 0; piece < SIDE_PIECES; piece++) {
            s32 before = (piece == PIECE_FAR) ? PIECE_FARTHER : PIECE_FAR;
            s32 after = (piece == PIECE_FAR) ? PIECE_FARTHER : PIECE_FAR;

            for (y = 0; y < SIDES_ROWS; y++) {
                pieces[piece][y][piece_column(side, -1)] =
                    (piece == PIECE_NEAR) ? pieces[piece][y][piece_column(side, 0)]
                                          : pieces[before][y][piece_column(side, SIDE_COLUMNS - 1)];
                pieces[piece][y][piece_column(side, SIDE_COLUMNS)] = pieces[after][y][piece_column(side, 0)];
            }
        }
    }
}

// The game's loader of one of its sheets or sprites, as it is but for the sides.
RECOMP_PATCH s32 func_8010A2C4_slot_synch(s32 file) {
    void* data = DataRead(file);
    s32 sprite;

    if (file == 0x350007) {
        sides_take(data, 0);
        sides_sky(data);
    } else if (file == 0x350008) {
        sides_take(data, 84);
    } else if (file == 0x35000A) {
        sides_take(data, 138);
        sides_make();
    }
    sprite = func_80055810_main(data);
    DataClose(data);
    return sprite & 0xFFFF;
}

// One of the crowd, as the game has it.
typedef struct {
    /* 0x00 */ s16 member;
    /* 0x02 */ u16 priority;
    /* 0x04 */ u16 timer;
    /* 0x06 */ u8 kind;
    /* 0x07 */ u8 team;
    /* 0x08 */ u8 unk_08[0xC];
    /* 0x14 */ f32 home_x;
    /* 0x18 */ f32 home_y;
    /* 0x1C */ f32 unk_1C[2];
    /* 0x24 */ f32 x;
    /* 0x28 */ f32 y;
} Spectator; // Size 0x2C

#define crowd_group (*(s16*)0x8010DF74)
#define crowd_count (*(u16*)0x8010DF76)
#define crowd (*(Spectator**)0x8010DF78)
// The crowd's four sprites, by kind, in the scene's table of its sprites.
#define crowd_sprites (*(s16**)0x8010DF8C + 4)

void func_8010A308_slot_synch(s16 group, s16 member, f32 x, f32 y);

#define CROWD_MAX 24
// Each half of the stands has four seats a row, 24 apart: the same four go on past it.
#define CROWD_PITCH 96.0f
// As many as reach a 32:9 window's sides.
#define CROWD_COPIES 3
#define CROWD_ATTR 0x4000580C
#define ATTR_HIDDEN 0x8000
// Half a spectator's width and some, in the picture's pixels.
#define CROWD_HALF_W 16.0f
// The picture's width when zoomed (widescreen.c), in heights of it: 1.45.
#define CROWD_PICTURE_ASPECT 1.45f

NETPLAY_STATE static s16 more_crowd_group = HUSPR_NONE;
NETPLAY_STATE static u8 more_crowd_shown[CROWD_COPIES * CROWD_MAX];

// Where a copy of a spectator's stands when it is at x.
static f32 crowd_x(const Spectator* one, f32 x, s32 copy) {
    f32 out = CROWD_PITCH * (copy + 1);

    return (one->home_x < PICTURE_W / 2) ? (x - out) : (x + out);
}

// From us.toml's hook at the end of func_80107BAC_slot_synch, which makes the crowd: the copies of it past the
// picture's sides, hidden until slot_synch_crowd shows those in view.
void slot_synch_crowd_make(void) {
    s32 count = crowd_count;
    s32 i;

    more_crowd_group = HUSPR_NONE;
    if ((count == 0) || (count > CROWD_MAX)) {
        return;
    }
    more_crowd_group = HuSprGrpCreate(CROWD_COPIES * count, 0);
    if (more_crowd_group == HUSPR_NONE) {
        return;
    }
    for (i = 0; i < CROWD_COPIES * count; i++) {
        const Spectator* one = &crowd[i % count];

        HuSprScaleSet(more_crowd_group, i, 0.75f, 0.75f);
        func_80055024_main(more_crowd_group, i, crowd_sprites[one->kind], 0);
        func_8010A308_slot_synch(more_crowd_group, i, crowd_x(one, one->x, i / count), one->y);
        func_800550F4_main(more_crowd_group, i, 0);
        func_80054FF8_main(more_crowd_group, i, 0);
        HuSprAttrSet(more_crowd_group, i, CROWD_ATTR | ATTR_HIDDEN);
        HuSprPriSet(more_crowd_group, i, one->priority);
        more_crowd_shown[i] = FALSE;
    }
}

// From us.toml's hook at the end of func_80107D54_slot_synch, which moves the crowd each frame: each copy where its
// spectator is, as it is, if the window reaches it.
void slot_synch_crowd(void) {
    f32 reach = PICTURE_W / 2 * (mp_play_aspect_ratio() / CROWD_PICTURE_ASPECT) + CROWD_HALF_W;
    s32 count = crowd_count;
    s32 i;

    if (more_crowd_group == HUSPR_NONE) {
        return;
    }
    for (i = 0; i < CROWD_COPIES * count; i++) {
        const Spectator* one = &crowd[i % count];
        f32 x = crowd_x(one, one->x, i / count);
        f32 off = (x < PICTURE_W / 2) ? (PICTURE_W / 2 - x) : (x - PICTURE_W / 2);
        // A 4:3 window's sides are the picture's, and one of its seats in the copies stands on them.
        u8 shown = (off < reach) && (mp_play_aspect_ratio() > 4.0f / 3.0f + 0.01f);

        if (shown != more_crowd_shown[i]) {
            more_crowd_shown[i] = shown;
            if (shown) {
                HuSprAttrReset(more_crowd_group, i, ATTR_HIDDEN);
            } else {
                HuSprAttrSet(more_crowd_group, i, ATTR_HIDDEN);
            }
        }
        if (shown) {
            func_8010A308_slot_synch(more_crowd_group, i, x, one->y);
            func_80054FF8_main(more_crowd_group, i, HuSprGet(crowd_group, one->member)->unk_90);
        }
    }
}
