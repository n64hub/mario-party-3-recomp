// Party Extras, on the General tab and Off by default: one switch over what this program adds to the party. Off, the
// game plays as it does without any of it. What it covers asks on(), and has options of its own, greyed out while this
// is Off: the skips (src/game/skips.cpp) and the party items (src/game/party_items.cpp). More characters
// (src/game/extra_characters.cpp and character_mods.cpp) come with the switch itself, from the game's next start; not on
// the page, which has no folder to install any to.
#include "party_extras.h"

namespace {
    enum class PartyExtras : uint32_t { Off, On, OptionCount };
    const std::string option = "party_extras";
}

void mp3_party_extras::add(recomp::config::Config& general) {
    general.add_enum_option(option, "Party Extras",
                            "What this program adds to the party, in one switch.<br/>"
#ifdef __EMSCRIPTEN__
                            "<b>On:</b> the skips below, and the items on the Items tab, can be turned on. An online match goes by its host's. "
#else
                            "<b>On:</b> more characters to pick for a party, from the game's next start, and the skips "
                            "below and the items on the Items tab can be turned on. An online match has the game's own characters, and its "
                            "host's skips and items. "
#endif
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

bool mp3_party_extras::characters() {
#ifdef __EMSCRIPTEN__
    return false;
#else
    return on();
#endif
}

void mp3_party_extras::disable_when_off(recomp::config::Config& general, const std::string& key) {
    general.add_option_disable_dependency(key, option, PartyExtras::Off);
}

void mp3_party_extras::on_change(recomp::config::Config& general, void (*changed)(bool on)) {
    general.add_option_change_callback(option, [changed](recomp::config::ConfigValueVariant value,
                                                         recomp::config::ConfigValueVariant,
                                                         recomp::config::OptionChangeContext) {
        changed(static_cast<PartyExtras>(std::get<uint32_t>(value)) == PartyExtras::On);
    });
}
