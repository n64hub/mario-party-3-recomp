// Party Extras, on the General tab and Off by default: one switch over what this program adds to the party. Off, the
// game plays as it does without any of it. What it covers asks on(): more characters (src/game/extra_characters.cpp and
// character_mods.cpp), from the game's next start. The page has no folder to install any to, so it has no switch either.
#include "party_extras.h"

namespace {
    enum class PartyExtras : uint32_t { Off, On, OptionCount };
    const std::string option = "party_extras";
}

void mp3_party_extras::add(recomp::config::Config& general) {
#ifdef __EMSCRIPTEN__
    (void)general;
#else
    general.add_enum_option(option, "Party Extras",
                            "What this program adds to the party, in one switch.<br/>"
                            "<b>On:</b> more characters to pick for a party, from the game's next start, each marked "
                            "Experimental there until it is well tested. An online match has the game's own characters. "
                            "<b>Off:</b> the party as on the console.",
                            std::vector<recomp::config::ConfigOptionEnumOption>{
                                {PartyExtras::Off, "Off", "Off"},
                                {PartyExtras::On, "On", "On"},
                            },
                            PartyExtras::Off);
#endif
}

bool mp3_party_extras::on() {
#ifdef __EMSCRIPTEN__
    return false;
#else
    auto value = recompui::config::get_general_config().get_option_value(option);
    return static_cast<PartyExtras>(std::get<uint32_t>(value)) == PartyExtras::On;
#endif
}
