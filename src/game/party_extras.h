// Party Extras, the General tab's switch over what this program adds to the party (src/game/party_extras.cpp).
#pragma once

#include "recompui/config.h"

namespace mp3_party_extras {
    void add(recomp::config::Config& general);
    bool on(); // never on the page, which has not the switch
}
