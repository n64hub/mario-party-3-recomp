#ifndef SLOT_SYNCH_H
#define SLOT_SYNCH_H

// Slot Synch's picture past its sides (slot_synch.c), a texture a side, the left's first, RGBA 5551. A row has the
// repeat's SIDE_COLUMNS columns from column 1, the column before them and the one after them beside them, and from
// SIDES_CLOUD on the columns next to the picture in the sky's rows. src/game/scene_sides.cpp knows this too.
#define SIDE_COLUMNS 42
#define SIDES_W 64
#define SIDES_ROWS 240
#define SIDES_CLOUD 44

extern u16 slot_synch_sides[2][SIDES_ROWS][SIDES_W];

#endif
