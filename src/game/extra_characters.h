#ifndef __MP3_EXTRA_CHARACTERS_H__
#define __MP3_EXTRA_CHARACTERS_H__

#include <array>
#include <cstdint>
#include <span>
#include <vector>

// Characters the game has but lets nobody be, as players. The game has files for eight (0 Mario to 7 Daisy), and an extra
// one plays as one of those that nobody in the party is: the files that show that one are made over, in the program,
// from the extra one's own in the player's ROM. No part of them comes with this program.
namespace mp3_extra {
    enum Extra { Toad, Count };

    const char* name(int extra);

    // Whether `file` of `dir` of the game's main file system shows character `chr`, so that an extra one in its place
    // needs another (made or not).
    bool shows(int chr, uint32_t dir, uint32_t file);
    using Plays = std::array<int, 8>; // the extra character in each one's place, -1 for none
    // That file with the extra characters. Empty for the game's own.
    std::vector<uint8_t> make(std::span<const uint8_t> rom, const Plays& plays, uint32_t dir, uint32_t file);
}

#endif
