// The skips on the General tab (src/game/skips.cpp).
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "recompui/config.h"

namespace mp3_skips {
    void add(recomp::config::Config& general);

    // For an online match, which goes by its host's: each option's key, name and value now, and the host's taken up.
    struct Value {
        std::string key, name, value;
    };
    std::vector<Value> values();
    void take(const std::vector<std::pair<std::string, std::string>>& given);
}
