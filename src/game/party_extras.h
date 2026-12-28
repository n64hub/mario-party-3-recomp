// Party Extras, the General tab's switch over what this program adds to the party (src/game/party_extras.cpp).
#pragma once

#include <string>

#include "recompui/config.h"

namespace mp3_party_extras {
    void add(recomp::config::Config& general);
    bool on();
    bool characters(); // the extra characters and the skins, which the page has not
    // Calls changed with what it is set to, each time that changes and as the settings load.
    void on_change(recomp::config::Config& general, void (*changed)(bool on));
    void disable_when_off(recomp::config::Config& general, const std::string& key); // an option of what it adds
}
