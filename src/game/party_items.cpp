// The Items tab: the party items (patches/party_items.c), which Party Extras covers (src/game/party_extras.cpp). Party
// Items, Off by default, is the switch for all of them, and each has one of its own.
//
// An online match goes by its host's, for every copy (src/game/netplay.cpp hands them to the engine): `match` keeps them
// from when the players connect, so a setting changed during the match waits for its end.
#include <algorithm>
#include <iterator>

#include "recomp.h"
#include "party_extras.h"
#include "party_items.h"
#include "../../lib/mario-party-engine/src/netplay/engine_native.h"

namespace {
    enum class Found : uint32_t { Off, On, OptionCount };

    const std::string tab = "items";
    const std::string all = "party_items";

    struct Item {
        const char* key;
        const char* name;
        const char* description;
        bool match; // found in the match being played
    };

    // In the order of patches/party_items.h.
    Item items[] = {
        {"dash_mushroom", "Dash Mushroom",
         "Common. Adds 5 spaces to your roll this turn.", false},
        {"gold_flower", "Gold Flower",
         "Uncommon. Three numbers of 1 to 10 are drawn, and you get as many coins as they make.", false},
        {"warp_pipe", "Warp Pipe",
         "Common. Takes you to the space of another player, drawn at random.", false},
        {"super_warp_block", "Super Warp Block",
         "Rare. You trade places with a player you pick.", false},
        {"custom_dice_block", "Custom Dice Block",
         "Rare. You pick your roll, 1 to 10, before you hit the dice.", false},
    };

    // Party Extras and Party Items, as the settings page has them: Off until the settings load, as each is by default.
    bool extras_shown = false;
    bool all_shown = false;

    // Greyed out: Party Items while Party Extras is Off, and each item while either is.
    void grey_out(recomp::config::Config& config) {
        config.update_option_disabled(all, !extras_shown);
        for (const Item& item : items) config.update_option_disabled(item.key, !extras_shown || !all_shown);
    }

    bool is_on(const std::string& key) {
        auto value = recompui::config::get_config(tab).get_option_value(key);
        return static_cast<Found>(std::get<uint32_t>(value)) == Found::On;
    }

    bool set(const Item& item) {
        return mp3_party_extras::on() && is_on(all) && is_on(item.key);
    }

    bool found(const Item& item) {
        if (mp_netplay::session() != nullptr) return item.match;
        return set(item);
    }

    void add(recomp::config::Config& config, const std::string& key, const std::string& name,
             const std::string& description, Found value) {
        config.add_enum_option(key, name, description,
                               std::vector<recomp::config::ConfigOptionEnumOption>{
                                   {Found::Off, "Off", "Off"},
                                   {Found::On, "On", "On"},
                               },
                               value);
    }
}

void mp3_party_items::add_tab() {
    recomp::config::Config& config = recompui::config::create_config_tab("Items", tab, false);
    add(config, all, "Party Items",
        "Items this program adds to a Battle Royal, found where the game's own are: Toad's item spaces and his shop.<br/>"
        "<b>On:</b> the ones that are on below. <b>Off:</b> only the game's own items.<br/>"
        "They count while Party Extras, on the General tab, is On. An online match goes by its host's.",
        Found::Off);
    for (const Item& item : items) {
        add(config, item.key, item.name,
            std::string(item.description) + "<br/><b>On:</b> it can be found. <b>Off:</b> it can't.", Found::On);
    }
    grey_out(config);
    config.add_option_change_callback(all, [](recomp::config::ConfigValueVariant value, recomp::config::ConfigValueVariant,
                                              recomp::config::OptionChangeContext) {
        all_shown = static_cast<Found>(std::get<uint32_t>(value)) == Found::On;
        grey_out(recompui::config::get_config(tab));
    });
    // Party Extras is another tab's, which a dependency doesn't reach. A tab made moves the ones before it in memory, so
    // the General tab is asked for here.
    mp3_party_extras::on_change(recompui::config::get_general_config(), [](bool extras) {
        extras_shown = extras;
        grey_out(recompui::config::get_config(tab));
    });
}

std::vector<mp3_party_items::Value> mp3_party_items::values() {
    std::vector<Value> out;
    for (Item& item : items) {
        if (!mp_netplay::match_on_now()) item.match = set(item);
        out.push_back({item.key, item.name, item.match ? "1" : "0"});
    }
    return out;
}

void mp3_party_items::take(const std::vector<std::pair<std::string, std::string>>& given) {
    for (const auto& [key, value] : given) {
        auto item = std::find_if(std::begin(items), std::end(items), [&](const Item& i) { return key == i.key; });
        if (item != std::end(items) && (value == "0" || value == "1")) item->match = value == "1";
    }
}

// u32 mp3_party_items_on(void), for patches/party_items.c: a bit for each item that can be found.
extern "C" void mp3_party_items_on(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    uint32_t bits = 0;
    for (size_t i = 0; i < std::size(items); i++) bits |= uint32_t(found(items[i])) << i;
    ctx->r2 = (gpr)(int32_t)bits;
}
