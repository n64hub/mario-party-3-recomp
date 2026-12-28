#ifndef __MP3_EXTRA_PARTS_H__
#define __MP3_EXTRA_PARTS_H__

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "extra_characters.h"
#include "pictures.h"
#include "retarget.h"

// What an extra character is made of, for a program that makes files of its own of them: the game's own are made from the
// same (extra_characters.cpp).
namespace mp3_extra {
    struct Body {
        std::vector<uint8_t> model; // as a player's: with the joint that holds what it carries, and a head of one mesh
        mp3::Build build;
    };
    Body body(std::span<const uint8_t> rom, int extra);
    // The game's build of a character with arms, legs and a head like Mario's, by its joints there.
    const mp3::Build& mario_build();

    // The pictures of its face the game puts on its model: open and shut eyes, or for `talks` as it speaks.
    std::vector<uint8_t> face(std::span<const uint8_t> rom, int extra, bool talks);
    // Its head, or all of it as it stands waiting, on nothing.
    mp3::Picture portrait(std::span<const uint8_t> rom, int extra, bool head);
    // Words, in capitals, in the letters the game writes START with, as big as fits in the middle of the box.
    void write(std::span<const uint8_t> rom, mp3::Picture& p, mp3::Box box, const std::string& words);
}

#endif
