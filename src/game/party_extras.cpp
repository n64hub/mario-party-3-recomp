// Party Extras, on the General tab and Off by default: one switch over what this program adds to the party. Off, the
// game plays as it does without any of it. What it covers asks on(), and has options of its own, which show while this
// is On: the skips (src/game/skips.cpp) and the party items (src/game/party_items.cpp).
#include "party_extras.h"

namespace {
    enum class PartyExtras : uint32_t { Off, On, OptionCount };
    const std::string option = "party_extras";
}

void mp3_party_extras::add(recomp::config::Config& general) {
    general.add_enum_option(option, "Party Extras",
                            "What this program adds to the party, in one switch.<br/>"
                            "<b>On:</b> the skips below, and the items on the Items tab, can be turned on. An online match goes by its host's. "
                            "<b>Off:</b> the party as on the console.",
                            std::vector<recomp::config::ConfigOptionEnumOption>{
                                {PartyExtras::Off, "Off", "Off"},
                                {PartyExtras::On, "On", "On"},
                            },
                            PartyExtras::Off);
}

bool mp3_party_extras::on() {
    auto value = recompui::config::get_general_config().get_option_value(option);
    return static_cast<PartyExtras>(std::get<uint32_t>(value)) == PartyExtras::On;
}

void mp3_party_extras::hide_when_off(recomp::config::Config& general, const std::string& key) {
    general.add_option_hidden_dependency(key, option, PartyExtras::Off);
}

void mp3_party_extras::on_change(recomp::config::Config& general, void (*changed)(bool on)) {
    general.add_option_change_callback(option, [changed](recomp::config::ConfigValueVariant value,
                                                         recomp::config::ConfigValueVariant,
                                                         recomp::config::OptionChangeContext) {
        changed(static_cast<PartyExtras>(std::get<uint32_t>(value)) == PartyExtras::On);
    });
}
