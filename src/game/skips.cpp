// The skips, on the General tab: words and scenes left out, each an option of its own that is Original until it is
// turned on. None changes how fast the game runs. A new one says Experimental beside its name until it is well tested
// (`tested` in its row, set then).
//
// - Startup Logos: the boot overlay's process goes straight to its wait, and the opening starts at the title screen
//   (us.toml).
// - Mode Rules: the castle's lifts and the minigame rooms take the path of "No" to "Want to hear the rules?", and the
//   setup starts at its first question (us.toml).
// - Board Introduction, Quick Bank, Quick Shop, Quick Boo, Quick Game Guy and Quick Doors: patches/skips.c.
//
// An online match goes by its host's, for every copy (src/game/netplay.cpp hands them to the engine): `match` keeps
// them from when the players connect, so a setting changed during the match waits for its end.
#include <algorithm>
#include <iterator>

#include "recomp.h"
#include "skips.h"
#include "../../lib/mario-party-engine/src/netplay/engine_native.h"

namespace {
    enum class Choice : uint32_t { Original, Skip, OptionCount };

    struct Skip {
        const char* key;
        const char* name;
        const char* description;
        const char* on; // the choice that isn't Original
        bool tested;    // well tested in the whole game
        bool match;     // in the match being played
    };

    enum { StartupLogos, ModeRules, BoardIntro, QuickBank, QuickShop, QuickBoo, QuickGameGuy, QuickDoors };

    Skip skips[] = {
        {"startup_logos", "Startup Logos",
         "What comes before the title screen.<br/>"
         "<b>Original:</b> the logos and the opening movie, as on the console. "
         "<b>Skip:</b> the game starts at the title screen.",
         "Skip", true, false},
        {"mode_rules", "Mode Rules",
         "Whether you are asked to hear the rules on the way into a mode.<br/>"
         "<b>Original:</b> you are asked first, and the guide introduces the setup. "
         "<b>Skip:</b> Battle Royal, Duel and the Mini-Game Room start as soon as you pick them, and Random Battle and "
         "Game Guy's Room once you say you want to play. The setup opens with how many will play.",
         "Skip", true, false},
        {"board_intro", "Board Introduction",
         "What comes before the first turn of a Battle Royal board.<br/>"
         "<b>Original:</b> the board's title, the rules, the dice for the order and the star's place. "
         "<b>Skip:</b> only the star's place, then the first turn, the players in a random order with their 10 coins.",
         "Skip", false, false},
        {"quick_bank", "Quick Bank",
         "Passing a Koopa Bank.<br/>"
         "<b>Original:</b> the Koopa stops you and asks. "
         "<b>On:</b> you pay your 5 coins as you walk on. Landing on it, or holding a Koopa Kard, is as ever.",
         "On", false, false},
        {"quick_shop", "Quick Shop",
         "Reaching Toad's or Baby Bowser's shop.<br/>"
         "<b>Original:</b> you are greeted, and asked if you want to go in. "
         "<b>On:</b> its items show right away, and you walk past when you have no room, too few coins or it is the last "
         "turn.",
         "On", false, false},
        {"quick_boo", "Quick Boo",
         "Reaching Boo.<br/>"
         "<b>Original:</b> as on the console. "
         "<b>On:</b> Boo asks what to steal and from whom, and leaves out the rest of the talk. A player being robbed is "
         "still told how to chase Boo away.",
         "On", false, false},
        {"quick_game_guy", "Quick Game Guy",
         "What Game Guy says, on his space or for a Lucky Charm.<br/>"
         "<b>Original:</b> his speeches, and a welcome to his minigame. "
         "<b>On:</b> one line that all your coins are at stake, or that you have none, and the minigame's name for its "
         "welcome.",
         "On", false, false},
        {"quick_doors", "Quick Doors",
         "Reaching a locked door on a board.<br/>"
         "<b>Original:</b> you are told about it each time. "
         "<b>On:</b> without a Skeleton Key nothing is said, and with one you are only asked whether to use it.",
         "On", false, false},
    };

    bool set(const Skip& skip) {
        auto value = recompui::config::get_general_config().get_option_value(skip.key);
        return static_cast<Choice>(std::get<uint32_t>(value)) == Choice::Skip;
    }

    bool on(int which) {
        if (mp_netplay::session() != nullptr) return skips[which].match;
        return set(skips[which]);
    }
}

void mp3_skips::add(recomp::config::Config& general) {
    for (const Skip& skip : skips) {
        general.add_enum_option(skip.key, std::string(skip.name) + (skip.tested ? "" : " (Experimental)"),
                                skip.description,
                                std::vector<recomp::config::ConfigOptionEnumOption>{
                                    {Choice::Original, "Original", "Original"},
                                    {Choice::Skip, skip.on, skip.on},
                                },
                                Choice::Original);
    }
}

std::vector<mp3_skips::Value> mp3_skips::values() {
    std::vector<Value> out;
    for (Skip& skip : skips) {
        if (!mp_netplay::match_on_now()) skip.match = set(skip);
        out.push_back({skip.key, skip.name, skip.match ? "1" : "0"});
    }
    return out;
}

void mp3_skips::take(const std::vector<std::pair<std::string, std::string>>& given) {
    for (const auto& [key, value] : given) {
        auto skip = std::find_if(std::begin(skips), std::end(skips), [&](const Skip& s) { return key == s.key; });
        if (skip != std::end(skips) && (value == "0" || value == "1")) skip->match = value == "1";
    }
}

// For us.toml's hooks.
extern "C" int mp3_skip_logos(void) {
    return on(StartupLogos);
}

extern "C" int mp3_mode_rules_skipped(void) {
    return on(ModeRules);
}

// u32 mp3_skips_on(void), for patches/skips.c: a bit for each of its own, in its order.
extern "C" void mp3_skips_on(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = (on(BoardIntro) ? 1 : 0) | (on(QuickBank) ? 2 : 0) | (on(QuickShop) ? 4 : 0) | (on(QuickBoo) ? 8 : 0) |
              (on(QuickGameGuy) ? 16 : 0) | (on(QuickDoors) ? 32 : 0);
}
