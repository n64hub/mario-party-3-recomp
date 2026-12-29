// Small slips in the game's own English text, put right for everyone: they are the original game's, easy to see, and no
// option. The player's ROM stays as it is: character_mods.cpp gives the game a corrected copy of the text's group.
//
// Each line is a string by its group and number, what is wrong in it and what goes there instead. A string that doesn't
// have the wrong words, such as one a character mod has changed, is left alone. In the game's letters \ is the quotation
// mark and = the hyphen.
#include <algorithm>
#include <optional>
#include <string_view>

#include "rom_files.h"
#include "text_fixes.h"

namespace {
    constexpr uint32_t ENGLISH = 0x121CAA0; // its text's place in the ROM

    struct Fix {
        uint32_t group;
        uint32_t string;
        std::string_view wrong;
        std::string_view right;
    };

    constexpr Fix FIXES[] = {
        // Spelling: a song's name in Toad's Music Box, and what Bowser says of himself.
        {76, 32, "Diappointment", "Disappointment"},
        {91, 31, "stongest", "strongest"},
        // Places in Peach's Castle and the Mini-Game Room whose names were in quotation marks, unlike the other places'.
        {78, 3, "\\Exit to Castle Grounds\\", "Exit to Castle Grounds"},
        {78, 18, "\\Data Room Exit\\", "Data Room Exit"},
        {87, 2, "\\Free=Play Information\\", "Free=Play Information"},
        {87, 9, "\\Mini=Game Room Exit\\", "Mini=Game Room Exit"},
    };
}

std::vector<mp3_text_fixes::Group> mp3_text_fixes::groups() {
    std::vector<Group> all;
    for (const Fix& fix : FIXES) {
        const Group group{ENGLISH, fix.group};
        if (std::find(all.begin(), all.end(), group) == all.end()) all.push_back(group);
    }
    return all;
}

std::vector<uint8_t> mp3_text_fixes::apply(Group which, std::span<const uint8_t> data) {
    if (which.strings != ENGLISH) return {};
    return mp3::change_text(data, [&](uint32_t string, const std::vector<uint8_t>& text) {
        std::optional<std::vector<uint8_t>> changed;
        for (const Fix& fix : FIXES) {
            if (fix.group != which.group || fix.string != string) continue;
            const std::vector<uint8_t>& from = changed ? *changed : text;
            auto at = std::search(from.begin(), from.end(), fix.wrong.begin(), fix.wrong.end());
            if (at == from.end()) continue;
            std::vector<uint8_t> to(from.begin(), at);
            to.insert(to.end(), fix.right.begin(), fix.right.end());
            to.insert(to.end(), at + fix.wrong.size(), from.end());
            changed = std::move(to);
        }
        return changed;
    });
}
