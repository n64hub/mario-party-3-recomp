#ifndef __MP3_SELECT_LABELS_H__
#define __MP3_SELECT_LABELS_H__

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// The pictures the character select shows around a portrait (patches/skins.c), put together from the arrows and the
// dialogue's letters and buttons in the player's ROM: files of the game's, for its sprites.
namespace mp3 {
    struct Label {
        std::vector<uint8_t> file;
        int width = 0; // of the picture, in its own pixels
    };

    constexpr int ARROW_W = 32, ARROW_H = 56; // the arrows' pictures, shown at a quarter of that

    Label arrow_label(std::span<const uint8_t> rom, bool right); // the select's arrow with L or R in it
    Label button_label(std::span<const uint8_t> rom); // the Z button
    // `title` in green and `name` in yellow, in the dialogue's letters.
    Label words_label(std::span<const uint8_t> rom, const std::string& title, const std::string& name);
}

#endif
