// Character mods (src/game/character_mods.cpp).
#pragma once

#include <cstdint>

#include "extra_characters.h"

namespace mp3_character_mods {
    // The extra characters in the party that is playing, by the character each plays as.
    mp3_extra::Plays extras();
    void frame(uint8_t* rdram); // once a game frame, before the engine's flush (src/game/netplay.cpp)
}
