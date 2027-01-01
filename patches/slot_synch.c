// Slot Synch (overlay 0x14): what stands past its picture's sides in a window wider than the picture is zoomed to
// (widescreen.c's sided_scenes, mario-party-trinity-recomp#1038).
//
// Its stage is a picture of the screen's size in four sheets, which func_8010A2C4 loads one after the other: the sky
// over the stands (0x350007, lines 0 to 83), the stands (0x350008, 84 to 137), the house (0x350009), and the stage's
// wall and floor (0x35000A, 138 to 239). Zoomed until it filled a 16:9 window it lost the house's roof and the
// players' feet. Zoomed less, its sides need more of the same stage: its sky, the stands' wall, the bricks and the floor
// go on past them, with nobody in the stands and no flags.
//
// They are made here from the picture's own outer SIDE_COLUMNS columns on each side, which have neither in them, as
// wide as the bricks' pattern, so each repeated is the picture's own pattern going on. The stage bends away from its
// middle, its lines up to 6 lower at a column SIDE_COLUMNS in than at the edge: each column is moved back up by as much
// (side_bend), so that the lines go on level from where the edge has them. Above the stands is the sky of the picture's
// middle, which has no cloud, and next to the picture the ends of the two clouds its edges cut through (cloud_tops).
//
// src/game/scene_sides.cpp draws them, in any window; they are made in every window, so that the game's memory doesn't
// depend on its shape.

#include "patches.h"
#include "game/data.h"
#include "game/sprite.h"
#include "slot_synch.h"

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

// A side's texture, SIDES_W texels a row: a texel of the repeat on, the SIDE_COLUMNS of the repeat, one of the next, and
// the cloud's end, from the picture outward on the right side and toward it on the left (slot_synch.h).
u16 slot_synch_sides[2][SIDES_ROWS][SIDES_W] __attribute__((aligned(16)));

// The line each cloud's end starts at, a column at a time from the picture's edge outward, 0 past its end.
static const u8 cloud_tops[2][CLOUD_COLUMNS] = {
    { 62, 63, 64, 66, 67, 69, 70, 71, 71, 72, 72, 73, 74, 75, 77, 79 },
    { 50, 53, 55, 57, 58, 58, 59, 59, 60, 61, 62, 63, 65, 67, 69, 72, 75, 78 },
};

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

static u16 sheet_color(const u8* sheet, s32 x, s32 y) {
    s32 width = *(const u16*)(sheet + SHEET_WIDTH);
    const u16* colors = (const u16*)(sheet + *(const u32*)(sheet + SHEET_COLORS));
    s32 index;

    if (sheet[SHEET_BITS] == 8) {
        index = sheet[SHEET_PIXELS + y * width + x];
    } else {
        index = sheet[SHEET_PIXELS + y * (width / 2) + x / 2];
        index = (x & 1) ? (index & 0xF) : (index >> 4);
    }
    return colors[index] | OPAQUE;
}

// The picture's outer columns in a sheet whose first line is at top, into their places in the sides' textures, and over
// the stands the sky's.
static void sides_take(const u8* sheet, s32 top) {
    s32 height = *(const u16*)(sheet + SHEET_HEIGHT);
    s32 x, y;

    for (y = 0; (y < height) && (top + y < SIDES_ROWS); y++) {
        for (x = 0; x < SIDE_COLUMNS; x++) {
            slot_synch_sides[0][top + y][1 + x] = sheet_color(sheet, x, y);
            slot_synch_sides[1][top + y][1 + x] = sheet_color(sheet, PICTURE_W - SIDE_COLUMNS + x, y);
        }
        if (top + y < SKY_ROWS) {
            for (x = 0; x < CLOUD_COLUMNS; x++) {
                slot_synch_sides[0][y][SIDES_CLOUD + x] = sheet_color(sheet, SKY_COLUMN, y);
                slot_synch_sides[1][y][SIDES_CLOUD + x] = sheet_color(sheet, SKY_COLUMN, y);
            }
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

// The sides' textures from the picture's columns sides_take put in them.
static void sides_make(void) {
    u16 column[SIDES_ROWS];
    u16 white = slot_synch_sides[0][70][1 + 10];
    u16 rim[2];
    s32 side, x, y;

    // The clouds' edge, two lines over their white, as the left one has it at the picture's edge.
    rim[0] = slot_synch_sides[0][cloud_tops[0][0] - 1][1];
    rim[1] = slot_synch_sides[0][cloud_tops[0][0] - 2][1];
    for (side = 0; side < 2; side++) {
        u16(*texture)[SIDES_W] = slot_synch_sides[side];

        for (x = 0; x < SIDE_COLUMNS; x++) {
            s32 in = (side == 0) ? x : (SIDE_COLUMNS - 1 - x);
            const Bend* bend = side_bend;

            for (y = 0; y < SIDES_ROWS; y++) {
                column[y] = texture[y][1 + x];
            }
            for (y = 0; y < SKY_ROWS; y++) {
                texture[y][1 + x] = texture[y][SIDES_CLOUD];
            }
            for (y = SKY_ROWS; y < SIDES_ROWS; y++) {
                s32 lower, from;

                while (y > bend[1].row) {
                    bend++;
                }
                lower = bend[0].lower * 1024 / 100 +
                        (bend[1].lower - bend[0].lower) * 1024 / 100 * (y - bend[0].row) / (bend[1].row - bend[0].row);
                from = y * 1024 + lower * in / SIDE_COLUMNS;
                if (from > (SIDES_ROWS - 1) * 1024) {
                    from = (SIDES_ROWS - 1) * 1024;
                }
                texture[y][1 + x] = color_between(column[from >> 10],
                                                  column[(from < (SIDES_ROWS - 1) * 1024) ? (from >> 10) + 1 : SIDES_ROWS - 1],
                                                  from & 1023);
            }
        }
        for (x = 0; x < CLOUD_COLUMNS; x++) {
            s32 top = cloud_tops[side][(side == 0) ? (CLOUD_COLUMNS - 1 - x) : x];

            if (top == 0) {
                continue;
            }
            texture[top - 2][SIDES_CLOUD + x] = rim[1];
            texture[top - 1][SIDES_CLOUD + x] = rim[0];
            for (y = top; y < SKY_ROWS; y++) {
                texture[y][SIDES_CLOUD + x] = white;
            }
        }
        for (y = 0; y < SIDES_ROWS; y++) {
            texture[y][0] = texture[y][SIDE_COLUMNS];
            texture[y][SIDE_COLUMNS + 1] = texture[y][1];
        }
    }
}

// The game's loader of one of its sheets or sprites, as it is but for the sides.
RECOMP_PATCH s32 func_8010A2C4_slot_synch(s32 file) {
    void* data = DataRead(file);
    s32 sprite;

    if (file == 0x350007) {
        sides_take(data, 0);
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
