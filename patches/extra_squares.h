#ifndef __EXTRA_SQUARES_H__
#define __EXTRA_SQUARES_H__

#include "patches.h"

// The character select's tiles, for patches/skins.c and patches/extra_squares.c.

#define TILES 8
#define EXTRAS_MAX 4
#define EXTRA_CODE 8 // the extra characters' numbers follow the game's
// The members of the screen's sprite group: 8 portraits, their 8 dim ones, the arrows of four cursors, the extra ones,
// the cursors' other labels, and the party's outfit's (patches/board_outfits.c): 48, which us.toml has too.
#define ARROWS 16
#define PORTRAITS_EXTRA 24
#define LABELS 32
#define BANNER 40
#define EXPERIMENTAL 13 // mp3_label's kind for an extra character that isn't well tested

typedef struct {
    s16 group;
    s16 portrait;
    s16 portrait_dim;
    s16 taken; // 0 when free, UNDER_CURSOR under a cursor
} SkinTile;

s32 squares_count(void);
// Whether the select is a party's.
s32 squares_party(void);
// The extra square's portraits, as its character is now.
void squares_look(s32 extra);
// Another picture for a sprite of the group that has `*mine` (-1 for one of the game's), which is let go.
void picture_change(s16 group, s16 member, s16* mine, s32 file);
void skins_hide(s16 group);
void skins_close(void);

// The party's outfit, in a box over the panel.
s32 board_outfits_make(s16 made);
s32 board_outfits_worn(void); // whether one is on
s32 board_outfits_press(void); // 1 when it is another one now
void board_outfits_step(s32 player);
void board_outfits_fade(s32 alpha);
void board_outfits_close(void);

#endif
