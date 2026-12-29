// New Characters, the character select's choice whether it shows the extra characters (src/game/party_extras.cpp).
#pragma once

#include "recompui/config.h"

namespace mp3_party_extras {
    void add(recomp::config::Config& general);
    bool on(); // never on the page, which has not the choice
    void set(bool on);
}
