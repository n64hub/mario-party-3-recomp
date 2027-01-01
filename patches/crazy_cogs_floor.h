// The wide floor of Crazy Cogs (patches/crazy_cogs.c says what it is), worked out of the game's own picture a pixel at
// a time. Apart from the patch so it can be built and looked at without the game.
//
// The picture, 320 by 240, is a plank texture seen in perspective under a light. Two things undo that:
// - Across, the texture repeats: what is at x on a row is again at x + its period, and the period grows evenly down the
//   screen with the perspective (FLOOR_PERIOD, FLOOR_PERIOD_ROW; measured from the picture's own joints and grain). So
//   the planks, their joints and the broken holes go on past the picture's sides as the texture would, wrapped.
// - The light is a smooth shape over the screen, dark to the sides and the corners (light_terms, a polynomial fitted to
//   the planks' brightness). Each pixel is divided by the light where it was and lit by the light where it goes, and
//   that light is the picture's own, spread to the window's width. So the planks that the picture leaves in the dark at
//   its sides are lit as the rest, and the dark corners are the window's.
//
// The plate that is part of the picture (the cog panel's foot, pink and blue, from x 26 to 114 and y 33 to 95) is not the
// texture's: it stays where it is, found on each row by its colour, and no wrapped pixel is taken from it. Where the
// planks wrap, the two places they come from are faded into each other over a few pixels.
#ifndef CRAZY_COGS_FLOOR_H
#define CRAZY_COGS_FLOOR_H

#define FLOOR_W 320
#define FLOOR_H 240
#define FLOOR_PERIOD 157.8f
#define FLOOR_PERIOD_ROW 0.432f

// Where the plate is looked for.
#define PLATE_LEFT 20
#define PLATE_RIGHT 120
#define PLATE_TOP 32
#define PLATE_BOTTOM 97
// The most green of lit wood for its red, and the least blue for its green.
#define FLOOR_WOOD_GREEN 0.8f
#define FLOOR_WOOD_BLUE 0.2f
// Wood lit more than e to this brighter than the picture has it is evened over this many pixels to each side.
#define FLOOR_GRAIN_FROM 0.6f
#define FLOOR_GRAIN 2

// A tile of the wide floor and how many there are, the picture's left edge at tile FLOOR_LEFT: from x -320 to 640, past
// a 32:9 window's sides (-267 to 587).
#define FLOOR_TILE_W 64
#define FLOOR_LEFT 5
#define FLOOR_TILES 15
// The light is worked out at every FLOOR_CELL pixels, and is even between.
#define FLOOR_CELL 8
#define FLOOR_CELLS_ACROSS (FLOOR_W / FLOOR_CELL + 2)
#define FLOOR_CELLS_DOWN (FLOOR_H / FLOOR_CELL + 1)
// The gains from one light to another: FLOOR_GAINS of them, from e to the -FLOOR_GAIN_MOST to e to the FLOOR_GAIN_MOST.
#define FLOOR_GAINS 1024
#define FLOOR_GAIN_MOST 2.5f
// How many pixels the planks are faded over where they wrap, at most.
#define FLOOR_FADE 20.0f

typedef struct {
    u8 across;
    u8 down;
    f32 by;
} LightTerm;

// The light's logarithm: by * across^.. * down^.., summed, with across and down from -1 to 1 over the picture.
static const LightTerm light_terms[] = {
    { 0, 1, -0.0906f }, { 0, 2, 1.6725f },  { 0, 3, 0.1683f },  { 0, 4, -1.581f },  { 1, 0, -0.0933f },
    { 1, 1, 0.3736f },  { 1, 2, 0.0666f },  { 1, 3, -0.6754f }, { 1, 4, -0.2112f }, { 2, 0, 1.2775f },
    { 2, 1, -1.0313f }, { 2, 2, -5.5698f }, { 2, 3, 0.6161f },  { 2, 4, 1.6029f },  { 3, 0, -0.1314f },
    { 3, 1, 0.0921f },  { 3, 2, 0.2328f },  { 3, 3, 0.3128f },  { 4, 0, -4.1026f }, { 4, 1, 0.4537f },
    { 4, 2, 4.2525f },  { 5, 0, 0.1809f },  { 5, 1, -0.2682f }, { 6, 0, 1.281f },
};

// How much of the light each of red, green and blue takes: the picture is redder where it is darker.
static const f32 light_colour[3] = { 0.89f, 1.12f, 1.48f };

static f32 floor_lights[FLOOR_CELLS_DOWN][FLOOR_CELLS_ACROSS];
static f32 floor_gains[FLOOR_GAINS][3];

// e to the x, near enough for a light (patches have no math library).
static f32 floor_exp(f32 x) {
    s32 i;

    x = 1.0f + x / 1024.0f;
    for (i = 0; i < 10; i++) {
        x *= x;
    }
    return x;
}

// The light at each cell's corner, and the gains. Once, before the first tile.
static void floor_tables(void) {
    s32 row, column, c;
    u32 i;

    for (row = 0; row < FLOOR_CELLS_DOWN; row++) {
        for (column = 0; column < FLOOR_CELLS_ACROSS; column++) {
            f32 across[7];
            f32 down[5];
            f32 sum = 0.0f;

            across[0] = down[0] = 1.0f;
            for (i = 1; i < 7; i++) {
                across[i] = across[i - 1] * (f32)(column * FLOOR_CELL - FLOOR_W / 2) / (FLOOR_W / 2);
            }
            for (i = 1; i < 5; i++) {
                down[i] = down[i - 1] * (f32)(row * FLOOR_CELL - FLOOR_H / 2) / (FLOOR_H / 2);
            }
            for (i = 0; i < sizeof(light_terms) / sizeof(light_terms[0]); i++) {
                sum += light_terms[i].by * across[light_terms[i].across] * down[light_terms[i].down];
            }
            floor_lights[row][column] = sum;
        }
    }
    for (i = 0; i < FLOOR_GAINS; i++) {
        for (c = 0; c < 3; c++) {
            floor_gains[i][c] = floor_exp(((f32)i / (FLOOR_GAINS / 2) - 1.0f) * FLOOR_GAIN_MOST * light_colour[c]);
        }
    }
}

// The light's logarithm at x (held at the picture's sides) on row y.
static f32 floor_light(f32 x, s32 y) {
    s32 row = y / FLOOR_CELL;
    f32 down = (f32)(y % FLOOR_CELL) / FLOOR_CELL;
    s32 column;
    f32 across, above, below;

    x = (x < 0.0f) ? 0.0f : ((x > FLOOR_W) ? FLOOR_W : x);
    column = (s32)x / FLOOR_CELL;
    across = x / FLOOR_CELL - column;
    above = floor_lights[row][column] + (floor_lights[row][column + 1] - floor_lights[row][column]) * across;
    row++;
    below = floor_lights[row][column] + (floor_lights[row][column + 1] - floor_lights[row][column]) * across;
    return above + (below - above) * down;
}

// Adds to sum the picture's colour at x on a row, as much as share, lit by light in place of its own. Wood that the
// picture leaves dark has few of the palette's 32 steps left to it: lit, it is evened along its grain, over
// FLOOR_GRAIN pixels to each side, and kept to the colours of the wood the picture shows lit.
static void floor_add(f32* sum, const u8* row, const u16* palette, f32 x, s32 y, f32 light, f32 share, s32 wood) {
    s32 texel = (s32)(x + 0.5f);
    f32 brighter = light - floor_light(x, y);
    s32 gain = (s32)((brighter / FLOOR_GAIN_MOST + 1.0f) * (FLOOR_GAINS / 2));
    s32 reach = (wood && (brighter > FLOOR_GRAIN_FROM)) ? FLOOR_GRAIN : 0;
    f32 red = 0.0f, green = 0.0f, blue = 0.0f;
    s32 i;

    gain = (gain < 0) ? 0 : ((gain > FLOOR_GAINS - 1) ? FLOOR_GAINS - 1 : gain);
    for (i = texel - reach; i <= texel + reach; i++) {
        u16 colour = palette[row[(i < 0) ? 0 : ((i > FLOOR_W - 1) ? FLOOR_W - 1 : i)]];

        red += (colour >> 11) & 31;
        green += (colour >> 6) & 31;
        blue += (colour >> 1) & 31;
    }
    red *= floor_gains[gain][0] / (2 * reach + 1);
    green *= floor_gains[gain][1] / (2 * reach + 1);
    blue *= floor_gains[gain][2] / (2 * reach + 1);
    if (wood) {
        green = (green > red * FLOOR_WOOD_GREEN) ? red * FLOOR_WOOD_GREEN : green;
        blue = (blue < green * FLOOR_WOOD_BLUE) ? green * FLOOR_WOOD_BLUE : blue;
    }
    sum[0] += red * share;
    sum[1] += green * share;
    sum[2] += blue * share;
}

// A tile of the wide floor, FLOOR_TILE_W by FLOOR_H of RGBA8888, its left edge at x, from the picture's texels (a byte
// each) and its palette, for a window half wide (pixels of the 240 line screen from its middle to its side).
static void floor_tile(u32* to, s32 left, const u8* texels, const u16* palette, f32 half) {
    f32 spread = (FLOOR_W / 2) / half;
    s32 x, y, c;

    for (y = 0; y < FLOOR_H; y++) {
        const u8* row = &texels[y * FLOOR_W];
        f32 period = FLOOR_PERIOD + FLOOR_PERIOD_ROW * y;
        f32 from = (FLOOR_W - period - FLOOR_FADE) / 2;
        f32 fade = FLOOR_FADE;
        s32 plate_left = FLOOR_W;
        s32 plate_right = -1;

        if ((y >= PLATE_TOP) && (y < PLATE_BOTTOM)) {
            for (x = PLATE_LEFT; x < PLATE_RIGHT; x++) {
                u16 colour = palette[row[x]];

                // No wood is as blue as it is green.
                if (((colour >> 1) & 31) >= ((colour >> 6) & 31) && (((colour >> 11) & 31) > 3)) {
                    plate_left = (x < plate_left) ? x : plate_left;
                    plate_right = x;
                }
            }
            plate_left--;
            plate_right++;
            if (from < plate_right + 2) {
                from = plate_right + 2;
            }
        }
        if (from + period + fade > FLOOR_W - 1) {
            fade = FLOOR_W - 1 - from - period;
        }
        for (x = 0; x < FLOOR_TILE_W; x++) {
            f32 at = left + x;
            f32 light = floor_light((at - FLOOR_W / 2) * spread + FLOOR_W / 2, y);
            f32 sum[3] = { 0.0f, 0.0f, 0.0f };
            u32 out = 0;

            if ((left + x >= plate_left) && (left + x <= plate_right)) {
                floor_add(sum, row, palette, at, y, light, 1.0f, FALSE);
            } else {
                while (at < from) {
                    at += period;
                }
                while (at >= from + period) {
                    at -= period;
                }
                if (at < from + fade) {
                    f32 share = (at - from) / fade;

                    floor_add(sum, row, palette, at, y, light, share, TRUE);
                    floor_add(sum, row, palette, at + period, y, light, 1.0f - share, TRUE);
                } else {
                    floor_add(sum, row, palette, at, y, light, 1.0f, TRUE);
                }
            }
            for (c = 0; c < 3; c++) {
                s32 level = (s32)(sum[c] * (255.0f / 31.0f) + 0.5f);

                out = (out << 8) | ((level > 255) ? 255 : level);
            }
            to[y * FLOOR_TILE_W + x] = (out << 8) | 0xFF;
        }
    }
}

#endif
