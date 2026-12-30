#ifndef __MP3_EXTRA_CHARACTERS_H__
#define __MP3_EXTRA_CHARACTERS_H__

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// Characters the game has but lets nobody be, as players. The game has files for eight (0 Mario to 7 Daisy), and an extra
// one plays as one of those that nobody in the party is: the files that show that one are made over, in the program,
// from the extra one's own in the player's ROM. No part of them comes with this program.
namespace mp3_extra {
    // Kept by their numbers in character_skins.txt: a new one goes last.
    enum Extra { ToadBlue, BattleT, BabyBowserPurple, BabyBowserRed, BabyBowserBlue, Belltop, ToadYellow, Count };

    // The character select's squares, each with the characters it can be, the first of them until a player changes it.
    const std::vector<std::vector<int>>& squares();

    const char* name(int extra);
    const char* description(int extra); // the character select's, after its name: 30 letters with it, and
                                       // a line more for one with no other look
    bool experimental(int extra); // whether the character select says that of it

    // The characters an extra one can play as, the first that nobody in the party is: those whose build its movements can
    // be made from (extra_characters.cpp's BUILD).
    constexpr int PLAYS_AS[] = {0, 1, 6, 4};

    // Whether `file` of `dir` of the game's main file system shows character `chr`, so that an extra one in its place
    // needs another (made or not).
    bool shows(int chr, uint32_t dir, uint32_t file);
    using Plays = std::array<int, 8>; // the extra character in each one's place, -1 for none
    // That file with the extra characters. Empty for the game's own.
    std::vector<uint8_t> make(std::span<const uint8_t> rom, const Plays& plays, uint32_t dir, uint32_t file);
    // A group of the game's text, uncompressed, with the extra characters' names. Empty when it has none to change.
    std::vector<uint8_t> with_names(std::span<const uint8_t> group, const Plays& plays);
    // A text of the program's own in wide letters, with the extra character's name where it begins with the name of the one
    // they play as. Empty when it doesn't.
    std::string with_wide_name(const std::string& text, const Plays& plays);

    // The sound effect to play for the game's sound effect `id`, and how much higher, in hundredths of a semitone: the
    // extra character's own voice where `id` is a line said by the one it plays as, else `id` itself.
    struct Voice {
        int id, pitch;
    };
    Voice voice(const Plays& plays, int id);
    constexpr int LAUGH = 0x2B4; // the line said as a character is picked: silence, then the eight's
}

#endif
