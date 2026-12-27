// Character mods (src/game/character_mods.cpp).
#pragma once

#include <cstdint>

namespace mp3_character_mods {
    void add_tab(); // the settings' Additional Mods tab
    void frame(uint8_t* rdram); // once a game frame, before the engine's flush (src/game/netplay.cpp)
}
