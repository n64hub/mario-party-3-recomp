#ifndef SLOT_SYNCH_H
#define SLOT_SYNCH_H

// Slot Synch's picture past its sides (slot_synch.c): SIDE_PIECES textures a side, the left's first, RGBA 5551, each
// SIDE_COLUMNS columns of the screen's from column 1, as the screen has them from left to right, with a column of the
// piece before it and of the one after it beside them. The first stands next to the picture, the second past it, the
// third past that, then the second and the third by turns. src/game/scene_sides.cpp knows this too.
#define SIDE_COLUMNS 42
#define SIDE_PIECES 3
#define SIDES_W (SIDE_COLUMNS + 2)
#define SIDES_ROWS 240

extern u16 slot_synch_sides[2][SIDE_PIECES][SIDES_ROWS][SIDES_W];

#endif
