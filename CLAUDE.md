# CLAUDE.md

A static recompilation of the N64 *Mario Party 3* (USA) with N64Recomp, N64ModernRuntime, RecompFrontend and RT64,
from the mariopartyrd/marioparty3 symbols. Almost all of it is written by AI agents, so this file is what the next one
needs: the rules, where things are, and the facts about the game the code can't say on its own.

## What lives where

This repo is the game: its recompilation, the patches over it, the desktop build and its web page.

- `syms/`: the symbols N64Recomp reads, generated (never edited by hand) by `tools/build_decomp.sh` then
  `tools/gen_syms.sh` (`lib/mario-party-engine/tools/gen_syms.py` says how).
- `us.toml`: N64Recomp's configuration; `tools/recompile.sh` writes `RecompiledFuncs/` with it, and the audio
  microcode with `n_aspMain.us.toml`.
- `patches/` and `patches.toml`: MIPS C against `lib/marioparty3`'s headers, recompiled into PatchesLib. Its
  `ui_funcs.h`, `patch_helpers.h` and `recompui_event_structs.h` are RecompFrontend's, which includes the first from
  the game's `patches/`.
- `src/`: RecompFrontend's main (`src/main/main.cpp`, with the GameEntry), the natives the patches call
  (`src/game/recomp_api.cpp`; the process scheduler's are `lib/mario-party-engine`'s), the libultra functions the
  runtime lacks (`src/game/libultra.cpp`) and the settings.
- `lib/`: `marioparty3` (the decomp, for the symbols and the patches' headers), `mario-party-engine` (the code the
  Mario Party recomps share, below), upstream `rt64`, `N64ModernRuntime` and
  `RecompFrontend` at the commits N64Recomp-browser's web forks are built on, and `N64Recomp-browser` at a release
  tag. The web support every recomp's page shares is developed and documented there; `tools/build_n64recomp.sh` and
  `CMakeLists.txt` apply its `patches/` to the other three.
- `docs/processes.md`: what is this game's in the engine's process scheduler, whose code and how it runs on threads
  are `lib/mario-party-engine`'s. `docs/web.md`: the web page.
- `docs/minigames.md`: every minigame, how it fills a wide window, how far it has been played and a search for its
  issues. Keep it true: a change to what a minigame draws at the window's sides (`patches/widescreen.c`, its camera, its
  backdrop, a hook in `us.toml`) is played in a 32:9 window from the plan `tools/wide_plan.mjs` prints, and its row
  corrected from those frames in the same commit. `tools/ci/check_repo.py` holds the rows to `patches/widescreen.c`'s
  lists, but can't see a picture that ends early. The work that first plays a minigame moves its Played up.
- Comments beside the code, for how and why: each file's header. Read the header of the file you change and update
  it in the same commit.

## Rules

- No ROMs, ROM-derived assets or extracted game data in git, CI or PRs (`tools/ci/check_repo.py` checks). Nothing from
  the decomp's build is committed but `syms/`. The icon (`icons/icon.svg`, the launcher's thumbnail and the program's
  icon by `tools/icon.py`) is drawn for the project from plain shapes: no logo, character or picture from the game.
  The picture behind the launcher's menu (`icons/launcher_background.jpg`) was made for the project by a player, with
  nothing from the game in it.
- The decomp is built only where the ROM is, never in CI.
- The desktop releases are built where the ROM is too, by `tools/release.sh` (its header says how), and published to
  GitHub Releases with their notes in `releases/`.
- The scope is the game as it plays, plus what a web page needs (RT64 interpolation to the display's rate, resolution
  Auto), plus modern enhancements: each an option with an Original value that plays as the console does, none
  changing how the game plays. USA only. Fixes to what the player sees are in scope too, and are no option: where the
  game's own drawing shows badly in the recomp (a seam, a gap, a line that breaks up at some resolution), a patch makes
  it look right, even when that changes what the game draws (River Raiders' river pieces, M.P.I.Q.'s stalk segments).
- The code the Mario Party recomps share is `lib/mario-party-engine` (n64hub/mario-party-engine): the process
  scheduler's patches and natives, a camera's view, a board's background and its HUD past 4:3 and `gen_syms.py`,
  written once against this game's names in `patches/engine_names.h` (the HUD's against the addresses its `us.toml`
  hooks pass). A change to it is a commit there that each game's submodule
  moves onto, and code this game would copy from another Mario Party recomp goes there instead.
- Write for a stranger, in the present tense: nothing about a contributor's machine, servers, paths or accounts, and
  nothing about where anyone keeps ROMs.
- GPL-3.0, as the recompilations it follows.

## How it fits together

- **The code.** `main` is stored raw in the ROM after the boot code, and the runtime maps what lies in ROM 0x1000
  plus 1 MB at start. Every other code section is one of the 131 overlays, which the game loads in two ways
  (src/util.c): `OvlLoad` copies one of `_ovltbl`'s 128 (the minigames, menus and the boards' screens) whole, and
  `func_8000B1A0_main` copies the sections asked for of one of `_modeovltbl`'s 3 (the board_code segments).
  `patches/overlays.c` patches both to tell the runtime.
- **The process scheduler.** Most of the game runs as the engine's processes, which switch with its own setjmp and
  longjmp; here each runs on a thread of its own, one at a time (`docs/processes.md`). The game has no other setjmp
  or longjmp, and `src/game/libultra.cpp`'s setjmp aborts.
- **The game's threads.** The main thread (id 3) runs the scheduler once a frame; graphics (0x10), the controllers
  (0x14) and audio (0x64, 0x65, started by each overlay that plays its own) have threads of their own.
- **Real time.** What the game asks those threads, the CPU's clock and the screen's refresh count, it asks once a game
  frame, from `patches/frame_facts.c` (its header says what), and a board's tile loader takes back every tile it sent
  each frame (`patches/background.c`, `patches/duel_background.c`), so what the game does doesn't hang on how fast a
  PC ran it: what online play stands on. Online play's own changes are marked `ONLINE PLAY` where they go.
- **Online on the mode select.** Where the engine's online play is, the red grid in the mode select's ground is the
  way to it: `patches/online_grid.c` lets the glove stop there without a saved party, writes its message, asks which
  one where the game's cannon has come up through it for a saved party, and sets a NEW badge (`src/game/select_labels.cpp`)
  over it; `us.toml`'s hooks call it. It opens online play's screen over the game, which is the engine's
  (`src/netplay/online_screen.h`, the same in every Mario Party), with this game's sounds. Start there starts every
  player's program again into the match (the engine's `restart_into_match`).
- **No 64DD.** libleo's boot of a disk game is linked in and reached only with a 64DD attached; `us.toml` stubs it
  (its code is stored scrambled, and `tools/gen_syms.sh` sizes it so that it can be), and `src/game/libultra.cpp`
  has the libultra functions N64Recomp leaves out that only a 64DD or a Controller Pak reaches.
- **The C library's names.** The game links its own libm (`atan2`, `exp`, `log` and their float forms), which
  `us.toml` renames, since a recompiled function by those names would clash with the C library's.
- **Microcodes.** Graphics go to RT64. Audio: n_aspMain, recompiled by RSPRecomp from `n_aspMain.us.toml` (its
  header says how its layout was found).
- **Saves.** EEPROM, 16 Kbit. `main.cpp` declares `SaveType::Eep16k`; the runtime keeps it in `saves/`.
-  **Drawing.** RT64 interpolates the game's frames to the display's rate. The game's display lists have no tags of
  their own: `us.toml`'s hooks in the model walk and the draw of its queue tag each 3D model's parts with an ID of their
  own, through lib/mario-party-engine's `src/model_ids.cpp`, and RT64 pairs whatever else the game draws by itself,
  a texrect the game moves (the file select's glove) too, with RT64_INTERPOLATE_RECT_SCROLLS on as with Emscripten. A texrect that steps a texture is drawn at the quarter
  pixels the game puts it at, with RT64_SUBPIXEL_TEXRECTS on in `CMakeLists.txt` for the desktop and the page alike
  (Bobbing Bow-loons' brick wall, issue 137), and its texture steps from the rect's own first texcoords, not the
  screen's grid of native pixels, with RT64_RECT_OWN_PIXEL_GRID on: a rect slid between game frames carries its texels
  along (Parasol Plummet's sky, issue 262). A textured part
  loads its piece of a texture no further than the texture's last column and row, through `us.toml`'s hook in
  func_800260F0_main and the engine's `src/model_textures.cpp` (the RESULTS rank boxes' bevel, 1st to 4th and WON!). The
  game draws a frame in several RSP tasks, which RT64 interpolates as one game frame with RT64_GAME_FRAME_WORKLOADS, on
  with Emscripten and in `CMakeLists.txt` on the desktop too. It draws a picture wider than 4:3 with Aspect Ratio
  Expand: `patches/widescreen.c` takes a camera's view to the window's edges and `patches/background.c` a board's
  background (`patches/duel_background.c` a duel board's, which streams its tiles with code of its own), through lib/mario-party-engine's `camera_view.c` and `board_back.c` (their headers say how), and
  `us.toml`'s hooks in the sprite manager the board's HUD, the players' panels (a duel board's two too, with the items an item select shows
  big, which it draws as triangles, the hand that carries one out and an item flown to another panel), to its left and
  right edges, and a
  picture as wide as the screen stretched over the window wherever the game puts it (kept to 4:3 in a scene the game
  draws at 4:3), through lib/mario-party-engine's `src/hud.cpp`, and its hooks in the wipe module draw an iris's, the
  star's and a fade's colour to them too, through its `src/wipe.cpp`. `us.toml` also makes pfDrawFonts's scissors the
  whole screen's (its comment says why). The board's camera stops where the wider picture reaches the map's edge
  (`patches/background.c` and `patches/duel_background.c`, with the engine's `src/aspect_ratio.cpp`). The roll and the steps left
  stand over the player there too, by as much as the edge holds the camera back (`patches/dice_number.c`). A map no wider than 320 (a board's opening,
  opboard's, 5x5 tiles) keeps black at its sides, the game having nothing beside it to draw, and its 3D and the HUD keep
  inside 4:3 with it (`board_back.c`). So does a scene `patches/widescreen.c` lists as drawn at 4:3 (the boot logos, and a zoomed scene
  at 2D Backgrounds' 4:3), black drawn over the window's sides at each frame's end
  (`us.toml`, the engine's `src/wipe.cpp`), under a scissor the desktop build needs `RT64_SCISSOR_INSIDE_FRAMEBUFFER`
  for, as the page has it (`CMakeLists.txt` says why). A minigame whose 3D ends short of a wide window's edges (Locked Out's
  walls, Treadmill Grill's floor) is drawn no wider than where it ends, `patches/widescreen.c`'s second list, with black
  bars only past that. Cheep Cheep Chase shows its course's pieces, braziers and props only within a distance of the camera sized for
  4:3, which `us.toml`'s hooks stretch with the engine's `mp_picture_widening` (`src/aspect_ratio.cpp`), and its water
  in a row of four tiles that `patches/cheep_cheep_chase.c` lengthens past each end. A board hides
  each of its models (a player, a coin, a gate) while the model's middle is more than 50 past 4:3's sides, a reach
  `us.toml`'s hook in func_800D93C0_shared_board_000ECFE0 stretches the same way. Tidal Toss's knocked-out players
  slide out to a round wall around the arena and lie inside it, just past 4:3's sides, a wall `us.toml`'s hook in
  func_80106514_tidal_toss stretches the same way, so they lie past the window's own. Silly Screws shows its wall's
  pieces, pipes, screws and nuts only within a reach of each half's camera sized for a 4:3 half, which
  `patches/silly_screws.c` stretches the same way.
- **Character models.** Each character has a high, a medium and a low detail model, which a scene picks from main's
  table at 0x800A178C (a board's player pieces the low one). The General tab's Character Models (worded by
  lib/mario-party-engine's `src/character_models.cpp`) at High Detail, its default, has `us.toml`'s hooks at the start of
  DataRead, DataReadTemp and DataReadNum read the high one's file for the other two, and the high one's face animation
  for the low one's, and its hooks at the start of HmfAnimCreate and func_80032694_main (which sets a face's animation
  playing) the high one's face texture name, which the low model's would not find in it
  (`src/game/character_models.cpp`). A scene keeps the option's value from when it sets its 3D up
  (func_800222B0_main).
- **What shapes a party** is chosen where the party is set up, not on the General tab; an option that isn't about one
  party is an ordinary setting. The character select has a bar over its panel for what is the whole party's
  (`patches/select_bar.c`), which Start opens, and Start or B closes. In it Z turns New Characters on and off, Off by
  default (`src/game/party_extras.cpp`, a hidden option of the General tab), and Mario Party Trinity adds a line for
  the party's outfit, changed with L and R.
- **Extra characters.** Made from the player's own ROM and nothing else (`src/game/extra_characters.cpp`): a model the
  game has of the character, the game's movements turned to its joints (`retarget.cpp`;
  a model file has one of its own too, which a scene goes back to: a player's is it standing, so one made for a story
  scene, `stands = false`, gets that), and its head and name in the
  pictures (`pictures.cpp`). Each has a square on a party's character select (`patches/extra_squares.c`), in a
  third row that comes and goes with New Characters, and then plays as
  one of the eight that nobody picked, whose files, names and pictures become its own. What minigames have in each
  character's colour (a ball, a boat, a flag) is in the extra one's own two, the same in every party (`COLOURS`; `THINGS`,
  made from Luigi's file whoever it plays as). Its voice lines are its own too, as the game
  starts each sound effect (`patches/frame_facts.c` asks `mp3_extra::voice`): the bank has four calls of Toad's, one
  laugh of Baby Bowser's and none of Belltop's, who says Game Guy's laugh, so a loss or a hurt is theirs at another pitch.
  The select says Experimental under each new one until it is well tested (`tested` in its row, set then).
- **Character mods.** Characters from ROM-patch packs a player installs by hand with `tools/mods/character_pack.py` into
  `character_mods/` beside the saves. `src/game/character_mods.cpp` writes a worn skin's changes into the runtime's ROM
  and main's memory, `patches/character_mods.c` reads its files from past the ROM's 32 MiB, and `patches/skins.c` is the
  choice on the character select. Mario Party Trinity offers its outfits there too (`set_looks`): each character's own
  on L and R, and those for the whole party in the bar. Not `mods/`,
  the runtime's own `.nrm` mods. `docs/character_mods.md` says what a pack is. Neither these nor the extra characters
  are there in an online match.
- **Skips.** Options of the General tab, each Original by default (`src/game/skips.cpp`): Startup Logos, Mode Rules,
  Board Introduction, Quick Bank, Quick Shop, Quick Boo, Quick Game Guy and Quick Doors leave out words and scenes,
  and none changes how fast the game runs. A new one says Experimental beside its name until it is well tested
  (`tested` in its row; the launcher's label in `recomplauncher.json` goes with it). `us.toml`'s hooks leave out the
  logos, the rules and the boards' boxes, and Board Introduction, Quick Bank, Quick Shop, Quick Boo, Quick Game Guy
  and Quick Doors are `patches/skips.c`. An online match goes by its host's (the engine's `options`).
- **Input.** RecompFrontend's default bindings. Keyboard: WASD the stick, Space A, Left Shift B, Q Z, R R, E L,
  Enter Start, the arrows the C buttons.
