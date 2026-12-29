#ifndef __MP3_ROM_FILES_H__
#define __MP3_ROM_FILES_H__

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

// A file of the game's main file system (DataInit's), read from the player's ROM and uncompressed the way the game's
// DecodeData does. Empty when there is none.
namespace mp3 {
    std::vector<uint8_t> read_file(std::span<const uint8_t> rom, uint32_t dir, uint32_t file);
    // The same for a group of the game's text, by its language's place in the ROM.
    std::vector<uint8_t> read_text(std::span<const uint8_t> rom, uint32_t strings, uint32_t group);
    // A group of text with some of its strings changed. change is asked about each string, by its number and its letters
    // without the 0 that ends them, and returns the new letters, or nothing to leave the string as it is. Empty when it
    // changes none, or when the data isn't a group.
    std::vector<uint8_t> change_text(std::span<const uint8_t> group,
        const std::function<std::optional<std::vector<uint8_t>>(uint32_t, const std::vector<uint8_t>&)>& change);
}

#endif
