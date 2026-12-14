// The checkered backdrop of a game's last screen, its Results (overlay 0x55, the decomp's boardresult2: each player's
// stars, coins and minigame coins, ranked under the board's picture, and Toad's word on each), out to a wide window's
// sides.
//
// The screen's process (func_80108E1C_boardresult2) makes the backdrop as a sprite group of 6 (func_800F4528(6, 0),
// kept at D_801099A0), each member the same 128x128 tile of the pattern (file 0x13002F), placed by its middle in three
// columns and two rows from the screen's top-left corner: 384 by 256, from 4:3's left edge to past its right. The game
// draws nothing left of the screen, so a window wider than 4:3 was black there, and one wider than about 1.9:1 (a
// 4096x2160 one) in a strip at its right edge too. A hook in us.toml has the group made with GROUP members instead,
// and another, after the game has placed its 6, calls mp_results_backdrop_sides with the group and the tile, which
// places the rest: the same tile in LEFT columns left of the screen and RIGHT right of the game's, from x -384 to 640,
// as wide as a 32:9 window. Placed by their middles a tile apart, as the game places its own, they carry its pattern on
// at its own size. A tile wholly outside the window is not drawn (func_800579E4_main's cull of a sprite off the screen,
// us.toml), so a 4:3 window draws what the game does. The group is still the game's, freed with every tile at the
// screen's end.

#include "patches.h"
#include "game/sprite.h"

#define TILE 128
#define GAME_TILES 6
#define GAME_COLUMNS 3
#define ROWS 2
#define LEFT 3
#define RIGHT 2
// us.toml's hook at 0x80108E6C makes the group with this many members.
#define GROUP (GAME_TILES + (LEFT + RIGHT) * ROWS)

// The game's own tiles' priority and attribute (func_80108E1C_boardresult2's HuSprPriSet and HuSprAttrSet).
#define TILE_PRIORITY 0xC8
#define TILE_ATTR 0x4000

void mp_results_backdrop_sides(s16 group, s16 tile) {
    s16 member = GAME_TILES;
    s32 column;
    s32 row;

    for (column = -LEFT; column < GAME_COLUMNS + RIGHT; column++) {
        if ((column >= 0) && (column < GAME_COLUMNS)) {
            continue;
        }
        for (row = 0; row < ROWS; row++) {
            func_80055024_main(group, member, tile, 0);
            HuSprPriSet(group, member, TILE_PRIORITY);
            HuSprAttrSet(group, member, TILE_ATTR);
            func_80054904_main(group, member, column * TILE + TILE / 2, row * TILE + TILE / 2);
            member++;
        }
    }
}
