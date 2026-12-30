// Character mods (src/game/character_mods.cpp).
#pragma once

#include <cstdint>

#include "extra_characters.h"

namespace mp3_character_mods {
    // The extra characters in the party that is playing, by the character each plays as.
    mp3_extra::Plays extras();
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
        // Outfits that the whole party wears instead of their own, in a box over the character select's panel.
        int (*party_outfits)(); // how many there are to choose, 0 in an online match
        int (*party_outfit)(); // the one it wears, from 1, or 0 for none
        void (*party_wear)(int outfit);
        const char* (*party_outfit_name)(int outfit); // of 0 too: what the bar says while each wears their own
    };
    void set_looks(const Looks& looks); // before the game starts
}
