// The party items' options (src/game/party_items.cpp).
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace mp3_party_items {
    // Makes the Items tab, once Party Extras is in the General tab. A reference to another tab's options ends here.
    void add_tab();

    // For an online match, which goes by its host's: each item's key, name and whether it is found, and the host's taken
    // up.
    struct Value {
        std::string key, name, value;
    };
    std::vector<Value> values();
    void take(const std::vector<std::pair<std::string, std::string>>& given);
}
