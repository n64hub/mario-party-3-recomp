#ifndef __EXTRA_SQUARES_H__
#define __EXTRA_SQUARES_H__

#include "patches.h"

// The character select's tiles, for patches/skins.c and patches/extra_squares.c.

#define TILES 8
#define EXTRAS_MAX 4
#define EXTRA_CODE 8 // the extra characters' numbers follow the game's
// The members of the screen's sprite group: 8 portraits, their 8 dim ones, the arrows of four cursors, the extra ones,
// the cursors' other labels, and the bar's twelve (patches/select_bar.c): 52, which us.toml has too.
#define ARROWS 16
#define PORTRAITS_EXTRA 24
#define LABELS 32
#define BANNER 40
#define EXPERIMENTAL 5 // mp3_label's kind for an extra character that isn't well tested

typedef struct {
    s16 group;
    s16 portrait;
    s16 portrait_dim;
    s16 taken; // 0 when free, UNDER_CURSOR under a cursor
} SkinTile;

// How many there are now: more than TILES while the new characters show.
s32 squares_count(void);
// Whether it is a new character's that doesn't show now.
s32 squares_closed(s32 at);
// The new characters show, or don't any more. 0 when somebody has picked one.
s32 squares_turn(void);
// Each frame.
void squares_step(void);
// Whether the select is a party's.
s32 squares_party(void);
// Whether it has outfits, the new characters and the bar for them: a party's, and the Mini-Game Room's in Party Mode.
s32 squares_choices(void);
// The extra square's portraits, as its character is now.
void squares_look(s32 extra);
// Another picture for a sprite of the group that has `*mine` (-1 for one of the game's), which is let go.
void picture_change(s16 group, s16 member, s16* mine, s32 file);
void skins_hide(s16 group);
void skins_close(void);

// The bar over the panel, with what is the whole party's.
s32 bar_make(s16 made);
s32 bar_worn(void); // whether the party wears an outfit
s32 bar_open(void);
s32 bar_press(void); // opens or closes it; 0 when there is none
s32 bar_outfit(s32 way); // the next (1) or the one before (-1); 0 when there are none
s32 bar_characters(void); // the new characters on or off; 0 when that can't be
void bar_step(s32 player);
void bar_fade(s32 alpha);
void bar_close(void);
f32 eased(f32 t); // 0 to 1, slow at both ends

#endif
