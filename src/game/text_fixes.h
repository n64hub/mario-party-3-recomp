#ifndef __MP3_TEXT_FIXES_H__
#define __MP3_TEXT_FIXES_H__

#include <cstdint>
#include <span>
#include <vector>

// Small slips in the game's English text, put right (text_fixes.cpp has the list).
namespace mp3_text_fixes {
    // The groups that have any, by the game's text's place in the ROM (strings) and the group's number.
    struct Group {
        uint32_t strings;
        uint32_t group;
        bool operator==(const Group&) const = default;
    };
    std::vector<Group> groups();
    // The group's data with its slips put right, empty when it has none of them.
    std::vector<uint8_t> apply(Group which, std::span<const uint8_t> data);
}

#endif
