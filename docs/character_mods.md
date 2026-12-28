# Character mods

Characters made by other people for Mario Party 3 as patches of the ROM (WolfGC64's Character Modpack, on GameBanana)
play in this recompilation without a patched ROM: `tools/mods/character_pack.py` turns one into a folder of what it
changes, and the game reads that folder (`src/game/character_mods.cpp`, `patches/character_mods.c`). None of it is in
this repository: `tools/mods/get_mods.py` downloads the pack for each player and checks it against GameBanana's listing.

## Installing

It takes Python 3 and your own ROM of the USA release (`.z64`). Download this repository's source (Code, Download ZIP),
unzip it, and in that folder run:

```sh
python -I tools/mods/get_mods.py --rom path/to/MarioParty3.z64 --out path/to/character_mods
```

It downloads 16 MB and takes a few minutes. `character_mods` is a folder beside the game's `saves`:
`%LOCALAPPDATA%\MarioParty3Recompiled\character_mods` on Windows, `~/.config/MarioParty3Recompiled/character_mods` on
Linux, or beside the program where there is a `portable.txt`. Then turn on Party Extras (General tab) and the
characters (Additional Mods tab), and start the game again.

## What a pack is

- A **base patch** (VCDIFF) of the ROM: the main file system and the text stored uncompressed, laid out anew, and the
  characters' names moved into a table of fixed width (12 ASCII bytes a character in main's rodata, ROM 0xA7840, with
  the Japanese-text names after it), which main's and the overlays' name lists are pointed at. Its other changes are to
  code (the new places of the file system, the text and the sound), which the recompiled code never reads.
- For each character and each character it can stand in for, a **patch of the base ROM**: the name in that table, the
  computer players' item choices in the boards' overlays, the character's text, and its voice in the sound bank
  (audio_sbf0, which the base ROM stores unchanged at another place).
- A **mainfs folder** of replacement files, DIR/FILE as the game numbers them (PartyPlanner64's file dump): models,
  motions, pictures. One file each (7/172, 3/172) is past the game's own and is not read.
- **hires_texture** pictures for an emulator's texture packs, named by the checksum of the game's own picture: the
  faces of the sheets all characters share, which the mainfs folder leaves as they are.

## What the installer writes

`character_pack.py` applies both patches with `tools/mods/vcdiff.py` (RFC 3284, checked byte for byte against
xdelta3) and compares: `base.bin` (original → base, the code's sections), `rom.bin` (base → character, the code's
sections and the sound bank, by the original ROM's offsets), `files/` (the mainfs folder and the one file the patch
changes, 61/7), `text/LANGUAGE/GROUP` with the strings it changes, `faces/` (the hires_texture faces of the minigame
results 24/8, the battle 28/2, 31/4 and 77/16, at the game's size and colours) and `character.json`. The portraits
the pack drew closer than the game's (`PORTRAITS`: 18, 19, 20 and 21) are made from its own round picture of the whole
character (64), without the ring and scaled down to the size of the game's own. The red Koopa Kid's patch
calls it "B Bowser R"; the installer writes Koopa Kid there instead (`NAMED`), the name its skin has.

## How the game reads it

With Party Extras On (the General tab, Off by default), every skin that is on in the Additional Mods tab is read at the
game's boot (`mp3_mods_boot`) and ready from its second frame (`frame`), and none is worn. On the character select
(`patches/skins.c`) Z and L change the skin of the character under the cursor, and `wear` in `character_mods.cpp` puts
back the bytes the last ones changed and writes the new ones' `rom.bin`s into the runtime's copy of the ROM and, where
they fall in main (ROM 0x1060 to 0xA96F0), into memory. The sound bank is read from there as each voice plays, so a voice
changes at once. Files, text groups and face sheets get places past the ROM's 32 MiB, which DataInfoRead and
func_80036448_main report as uncompressed, and DecodeData copies from there. A text group that two skins change is put
together string by string, and a sheet face by face, in the palette places the faces they replace leave free.

The skins worn are kept in `character_skins.txt`, for a saved match, and a new match's select screen clears them. With
Party Extras Off nothing is read and nothing of the game's changes, from the next start.

## Online

An online match has the game's own characters, whatever each player has installed. A skin's files have sizes of their
own, which move what the game loads after them, and every copy's memory has to be the same, so a skin can't be on one
PC alone. The first frame's flush connects a match, which is why the skins wait for the second frame. Playing a match
with them needs the engine to compare the players' packs first.
