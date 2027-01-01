# Mario Party 3: Recompiled

> **Made with AI.** Almost all of the code, documentation and tests in this repo were written by AI agents
> (Claude), directed and play-tested by a person. None of it is offered to the upstream projects it builds on, which
> don't take AI-written code.

A native PC port of the N64 *Mario Party 3* (USA), made by static recompilation
([N64Recomp](https://github.com/N64Recomp/N64Recomp) + [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) +
[RT64](https://github.com/rt64/rt64), with [RecompFrontend](https://github.com/N64Recomp/RecompFrontend)'s launcher
and menus): the game's own MIPS code translated to C and run natively, with RT64 drawing it. The symbols come from the
[mariopartyrd/marioparty3](https://github.com/mariopartyrd/marioparty3) decompilation. It is not an emulator.

The repo holds no ROM, no asset from the game and no data extracted from it: you supply your own ROM, and nothing in
git or CI is made from one except the symbol names and addresses in `syms/`.

**Status:** plays its menus, its six boards and its minigames, on the desktop and in a browser, interpolated to the
display's rate and drawn at the window's size and shape (RT64's Framerate Display, Resolution Auto and Aspect Ratio
Expand, a board's camera and background widened to the window's edges and the players' panels at its corners). The game's process scheduler, which switches
between dozens of small processes with its own setjmp and longjmp, runs each process on a thread of its own, one at a
time, on the desktop and in a browser alike ([docs/processes.md](docs/processes.md)), from the code the Mario Party
recomps share ([mario-party-engine](https://github.com/n64hub/mario-party-engine)). This repo started from
[Mario Party: Recompiled](https://github.com/n64hub/mario-party-recomp). The browser's page is built from your ROM
([docs/web.md](docs/web.md)).

## The ROM

*Mario Party 3* (USA), as a big-endian `.z64` of 32 MiB with SHA-1 `6beb80ff822b96bcf85dcdb512e8b2b7969d8259`. Other
regions are not supported.

## Getting it

Releases for Windows (a zip: unzip it and run `MarioParty3Recompiled.exe` from that folder) and Linux on x86-64 (a
`.tar.gz`: extract it and run `MarioParty3Recompiled` in that folder) are on the
[Releases page](https://github.com/n64hub/mario-party-3-recomp/releases), without the ROM: pick yours with Load ROM.
The Linux build needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12 or later), a Vulkan driver, and GTK 3 and FreeType,
which desktop distributions have; it brings its own SDL2. Or build it as below.

## Building

You need that ROM at `roms/marioparty3.us.z64`. On Windows: LLVM's clang-cl, CMake 3.31 and Ninja, and a clang with a
MIPS backend plus ld.lld for `patches/`. On Linux: `clang lld libsdl2-dev libgtk-3-dev libfreetype-dev`, CMake 3.31
and Ninja.

From the repo's root in a bash shell:

```sh
git -c core.longpaths=true submodule update --init --recursive   # paths past Windows' 260 characters
bash tools/recompile.sh -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl   # the game's code as C
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl \
      -DPATCHES_C_COMPILER=<MIPS clang> -DPATCHES_LD=<ld.lld>
ninja -C build MarioParty3Recompiled
```

With [ccache](https://ccache.dev) on `PATH` every compile goes through it, so a new build dir or another checkout
of the same code compiles only what changed since the last build on that computer (CMakeLists.txt says how).

`tools/recompile.sh` builds N64Recomp from the submodule the first time, then translates the game. Run
`build/MarioParty3Recompiled.exe` from the repo's root, pick the ROM with Load ROM, then Start Game.

The symbols in `syms/` are made from the decomp's own build of the game (`tools/build_decomp.sh`, which needs the ROM
and Docker, then `tools/gen_syms.sh`). They only change when `lib/marioparty3` moves.

A release is built by `tools/release.sh`: `windows` (Git Bash) and `linux` (Linux with Docker) build and pack its two
archives into `out/` from the same commit of `main`, `boot windows` and `boot linux` boot each from a new folder, as a
player first runs it, and `publish` publishes them as the GitHub release `v<version_string>` (`src/main/main.cpp`)
with `releases/v<version>.md` as its notes, `--prerelease` marking it a prerelease (the script's header says more).

The save is checked by machine on the Linux build, with N64Recomp-browser's `tools/remote_frame_dump.sh <build>
MarioParty3Recompiled marioparty3.n64.us.1.0 <rom> tools/save_plan.txt <out> --saves tools/load_plan.txt`:
`tools/save_plan.txt` makes File 2 and chooses it, which the game saves as the last file used, then the program is
restarted in the same folder with `saves/` and its file behind symlinks, and `tools/load_plan.txt` finds File 2 read
back as the last file at boot, the file untouched until file select, and File 1 made and saved through the links.

## Controls

A gamepad, or the keyboard. The defaults, each of which can be changed in the menu (Esc, or Back on a pad), on Controls:

| N64           | Gamepad (Xbox names)               | Keyboard     |
|---------------|------------------------------------|--------------|
| Control Stick | Left stick                         | W A S D      |
| A             | A                                  | Space        |
| B             | B                                  | Left Shift   |
| Z             | Left trigger                       | Q            |
| L             | Left bumper                        | E            |
| R             | Right trigger                      | R            |
| Start         | Start                              | Enter        |
| C Up          | Right stick up, or its click       | Up arrow     |
| C Down        | Right stick down                   | Down arrow   |
| C Left        | Right stick left, or Y             | Left arrow   |
| C Right       | Right stick right, or X            | Right arrow  |
| D-pad         | D-pad                              | I J K L      |
| Fast-Forward  | Right bumper                       | Tab          |
| Rewind        | Left stick, pressed                | Backspace    |
| Save State    | none                               | F5           |
| Load State    | none                               | F7           |

Fast-Forward, no button of the N64's, plays the game three times as fast for as long as it is held, its music and sounds
at their normal speed: for the computer players' turns, or an event seen many times. Any player can hold it. It does
nothing in online play. Three options on the General tab change it: Fast-Forward Speed, 2x to 5x, Fast-Forward Volume,
how loud it is meanwhile (0% is silent), and Fast-Forward Button, whose Toggle turns it on at one press and off at the
next.

Rewind, Save State and Load State work once Rewind and Save States is turned on (General tab; off by default, and it
takes effect the next time the game starts). Hold Rewind to go back through the last minutes. Save State keeps one
moment, which Load State returns to until the game closes. The game's save file goes back with them. Online play has
none of this, nor has the browser version.

A settings file saved before Fast-Forward came keeps its bindings, where B is the pad's X and C Right its B: Reset to
defaults, on Controls, changes them to these.

Up to four people play four players, each with a pad of their own or the keyboard: each pad plays a player of its own
with no setup, in the order the pads were plugged in, and the keyboard plays player 1 beside the first pad. To choose
who plays which, open the menu (Esc), and on Controls press Assign players, then a button on each player's pad (or a
key) in the players' order, and Confirm; after, the keyboard stays player 1's unless a player was given it. As on a
console, a player without a pad is the computer's, and who else the computer plays is the game's own setting.

## Online play (experimental)

Two to four people play together over the internet, each on their own computer. It is new and has been played by few
people so far: when something goes wrong in it, please open an
[issue](https://github.com/n64hub/mario-party-3-recomp/issues).

- Choose **Online Play** on the start menu or, in Party Mode, the red grid in the ground.
- One player hosts with a room code and sends it to the others, who join with it. The match starts from the room when
  everyone is ready. Most home routers need no setup. Two strict ones may not reach each other: the game then says so,
  and the host can forward a port on theirs and be joined by address.
- Everyone needs the same version of the game and the same mods; the room says what differs. Windows and Linux players
  can play together. Settings may differ. The few that change the game itself (Board Movement, Map Scrolling,
  Character Models, Message Box Text and the skips on the General tab) are the host's for everyone while the match
  lasts, and your own again after it. Window, graphics, frame rate and sound are each player's own.
- A press takes effect once it has reached everyone, so the delay grows with the distance between you. The game keeps
  it as short as the connection allows. A wired connection helps.
- Everyone plays on a copy of the host's save. No one's own save changes.
- The players' computers connect straight to each other, so the others in your room can see your internet address: your
  home's (IPv4) and, where your provider has it, your computer's own (IPv6). Play with people you trust, and give the
  code only to them.

## Options

The menu (Esc) holds the settings, and its General tab ends with two for the boards, the same in each of the Mario
Party recomps. Each is Original by default, which plays as the console does:

- **Board Movement**, Fast: the players walk from space to space in half the time, as Mario Party 3's own Fast walking
  speed does, whatever the walking speed in a game's pause menu says.
- **Map Scrolling**, Fast: the view moves twice as fast when you look around a board's map.

Eight more there leave out words and scenes, each Original until you turn it on: **Startup Logos**, **Mode
Rules**, **Board Introduction**, **Quick Bank**, **Quick Shop**, **Quick Boo**, **Quick Game Guy** and **Quick
Doors**. A new one says Experimental beside its name until it is well tested. An online match goes by its host's.

The character select of a party, and of the Mini-Game Room in Party Mode, can have a third row with **new characters**:
Toad, Baby Bowser and Belltop, made from what your own copy of the game has of them. Press Start there to open the bar
at the top, then Z to turn New Characters on or off (they are off at first, and your choice is kept), and Start again to
close it. With the bar closed, Z changes Toad's blue to yellow or to Battle T, and Baby Bowser's blue to red or purple
(the red Toad runs the item shop and shows the way to the Star, and the green Baby Bowser has a shop of his own, so no
player is either). Each says Experimental under it there until it is well tested in the whole game. An extra character
takes the place of one that nobody plays, and speaks with its own voice: the few calls and laughs the game has of it
(none of Belltop, who has Game Guy's). Characters that other people made can be added by hand, as skins picked with Z
([docs/character_mods.md](docs/character_mods.md)); none comes with this program. An online match has the game's own
characters.

Its Graphics tab ends with **Texture Filtering**, Nearest by default: every texture drawn sharp, its pixels square,
3D models' too. Original draws each as the console does: most sprites and backgrounds sharp, but some of them, and
most 3D models, smoothed.

## Mods

The desktop build loads N64Recomp mods (`.nrm`) made for it (`game_id = "marioparty3"`): in the launcher, before Start
Game, open Mods and press Install Mods, or drop the file onto the window, or put it in the `mods` folder
(`%LOCALAPPDATA%\MarioParty3Recompiled\mods` on Windows, `~/.config/MarioParty3Recompiled/mods` on Linux;
started by RecompLauncher or Quiver Launcher, `recompdata/mods` in the game's own folder), and turn it on
in the Mods list. The page in a browser loads no mods. How to make one, and what a mod can change:
[mario-party-engine's docs/mods.md](https://github.com/n64hub/mario-party-engine/blob/main/docs/mods.md).

## Thanks

Thanks to [jajdp](https://github.com/jajdp), [91-cell](https://github.com/91-cell) and
[clintosfan](https://github.com/clintosfan) for testing it and reporting what they found, from minigames and boards
squeezed or stretched in a wide window to sprites and wipes drawn wrong and a crash after the players are chosen.
clintosfan also sent fixes for several of them.

Online play is built from [drwienerful](https://github.com/drwienerful)'s netplay for Mario Party 3.
[emmabyte](https://github.com/emmabyte) proposed online play for Mario Party, built its first version and wrote parts
of the engine it runs on.

## License

GPL-3.0 (`LICENSE`), as the recompilations it follows. The decomp in `lib/marioparty3` is its own project.

Rainchus's [MarioParty3-Recomp](https://github.com/Rainchus/MarioParty3-Recomp) (GPL-3.0), the first recompilation
of the game, showed where its audio microcode lies and which of its overlay loaders to hook.
