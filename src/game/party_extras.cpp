// Party Extras, on the General tab and Off by default: one switch over what this program adds to the party. Off, the
// game plays as it does without any of it. The first of them is the character mods (src/game/character_mods.cpp); what
// is added next asks on() too, and has an option of its own. The page has none of it: it has no folder to install to.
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
                            "What this program adds to the party, in one switch, from the game's next start.<br/>"
                            "<b>On:</b> the characters installed and turned on in the Additional Mods tab can be picked "
                            "on the character select. An online match has the game's own characters. "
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
