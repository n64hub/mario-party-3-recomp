#ifndef __SKINS_H__
#define __SKINS_H__

#include "patches.h"

// The character select's tiles and cursors, for patches/skins.c and for a program this one is part of (Mario Party
// Trinity), which can have more on that screen: it has its own of the weak functions below.

#define TILES 8
#define TILES_MOST 12 // with a program's own after the game's
// The members of the screen's sprite group that are not the game's 16 (8 portraits and their 8 dim ones): the arrows of
// four cursors, and the cursors' other labels. The rest of the group's 52, which us.toml has too, are a program's own.
#define ARROWS 16
#define LABELS 32

#define UNDER_CURSOR 0x10

typedef struct {
    s16 group;
    s16 portrait;
    s16 portrait_dim;
    s16 taken; // 0 when free, UNDER_CURSOR under a cursor
} SkinTile;

typedef struct {
    SkinTile* tiles;
    char unk_04[4];
    s16 (*places)[2];
    s16 cursor; // the tile it is on
    s16 state;
    s16 unk_10;
    s16 pad;
    s16 player;
} SkinCursor;

// The game's text codes: an empty window, and the letters' colours.
#define TEXT_CLEAR "\x0B"
#define TEXT_RED "\x03\x0F"
#define TEXT_YELLOW "\x07\x0F"
#define TEXT_PLAIN "\x16\x19"

// Whether the select is a party's.
s32 squares_party(void);
// Another picture for a sprite of the group that has `*mine` (-1 for one of the game's), which is let go.
void picture_change(s16 group, s16 member, s16* mine, s32 file);
// The two portraits of one of the game's tiles read again.
void portraits_change(SkinTile* tile, s32 at);
// Every cursor's labels are to show again.
void labels_stale(void);
// The guide's window says a name in `colour`, `between` and a description.
void guide_say(const char* colour, const char* name, const char* between, const char* description);

// A program's own, none of it here.
s32 squares_choices(void); // whether this select has the characters' outfits to choose
s32 skins_plain(void); // whether nobody has an outfit or a colour of their own to choose now
s32 skins_bar(SkinCursor* cursor, u32* buttons); // a cursor's buttons first; whether L, R and Z are taken
s32 squares_closed(s32 at); // whether the tile isn't there any more, so that the cursor leaves it
// For a tile after the game's eight:
s32 square_colors(s32 at); // how many it can change to
s32 square_step(s32 at); // changes it; 0 when it can't
s32 square_label(s32 at); // words under it, as mp3_label: their width, and the next picture read is theirs
void square_tell(s32 at); // the guide's words
void squares_fade(s32 alpha, s32 dims); // its sprites with the portraits, 0 to 0x100, `dims` as the screen closes
void squares_hide(void);
void squares_close(void); // the screen's sprites are gone

#endif
