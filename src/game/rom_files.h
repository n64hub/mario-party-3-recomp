#ifndef __MP3_ROM_FILES_H__
#define __MP3_ROM_FILES_H__

#include <cstdint>
#include <span>
#include <vector>

// A file of the game's main file system (DataInit's), read from the player's ROM and uncompressed the way the game's
// DecodeData does. Empty when there is none.
namespace mp3 {
    std::vector<uint8_t> read_file(std::span<const uint8_t> rom, uint32_t dir, uint32_t file);
}

#endif
