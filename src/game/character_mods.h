// Character mods (src/game/character_mods.cpp).
#pragma once

#include <cstdint>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace mp3_character_mods {
    void frame(uint8_t* rdram); // once a game frame, before the engine's flush (src/game/netplay.cpp)

    // Outfits and colours that a program this one is part of has for the eight characters (Mario Party Trinity), for the
    // character select. This program has none of its own. Each is a number from 0, the character's usual one, and stays
    // the character's until it is changed.
    struct Looks {
        int (*outfits)(int chr); // how many there are to choose beside the usual one, 0 in an online match
        int (*outfit)(int chr); // the one it wears
        void (*wear)(int chr, int outfit);
        const char* (*outfit_name)(int chr, int outfit);
        int (*colours)(int chr); // the same for its colours, which its files are read in
        int (*colour)(int chr);
        void (*paint)(int chr, int colour);
        bool (*more)(); // whether its own part of the character select (patches/skins.h) has anything else to choose
    };
    void set_looks(const Looks& looks); // before the game starts

    // What else such a program has in place of the game's own, beside the skins. This program has none of it, and any of
    // these can be null.
    using Records = std::vector<std::pair<uint32_t, std::vector<uint8_t>>>; // offset in the game's file, bytes
    struct More {
        void (*undo)(uint8_t* rdram); // puts back what it has written (write), before the skins' changes are
        void (*reset)(); // as at a boot, and for a new match's character select
        uint32_t (*file)(uint32_t dir, uint32_t file); // the place (give) of a file, 0 for the game's own
        // The same for a group of text, `place` that of the skins', 0 for the game's own.
        uint32_t (*text)(uint32_t strings, uint32_t group, uint32_t place);
        void (*save)(std::ostream& to); // its lines of character_skins.txt
        bool (*load)(const std::string& line); // whether the line is one of them
    };
    void set_more(const More& more); // before the game starts

    bool on(); // whether the game's characters can change now: not in an online match, nor on the page
    uint32_t give(std::vector<uint8_t>&& data); // a place past the game's file's end for data, for as long as it runs
    const std::vector<uint8_t>* given(uint32_t place); // null for none
    void show(uint32_t place); // the next pictures read are that one, until this is told 0
    // Writes into the game's file and main's memory, and what was there to the end of `kept`; then puts that back.
    void write(uint8_t* rdram, const Records& records, Records& kept);
    void write_back(uint8_t* rdram, Records& kept);
    void take_off(uint8_t* rdram, uint32_t chrs); // these characters (a bit each) wear no skin
    void save(); // character_skins.txt
}
