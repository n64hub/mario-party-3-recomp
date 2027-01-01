// New Characters, Off by default: whether the character select of a party and of the Mini-Game Room shows the characters
// this program adds (src/game/extra_characters.cpp and character_mods.cpp). Z changes it there, in the bar that Start opens
// (patches/select_bar.c), and it is kept with the General tab's options, hidden there: its name is that of the Party
// Extras switch it once was, so that who had that On has them shown. The page has no folder to install any to and no new
// characters, so it has not the choice either.
#include "party_extras.h"

namespace {
    enum class PartyExtras : uint32_t { Off, On, OptionCount };
    const std::string option = "party_extras";
}

void mp3_party_extras::add(recomp::config::Config& general) {
#ifdef __EMSCRIPTEN__
    (void)general;
#else
    general.add_enum_option(option, "New Characters", "",
                            std::vector<recomp::config::ConfigOptionEnumOption>{
                                {PartyExtras::Off, "Off", "Off"},
                                {PartyExtras::On, "On", "On"},
                            },
                            PartyExtras::Off, true);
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

void mp3_party_extras::set(bool on) {
#ifdef __EMSCRIPTEN__
    (void)on;
#else
    recomp::config::Config& general = recompui::config::get_general_config();
    general.set_option_value(option, static_cast<uint32_t>(on ? PartyExtras::On : PartyExtras::Off));
    general.save_config();
#endif
}
