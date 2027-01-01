#ifndef __MP3_SELECT_LABELS_H__
#define __MP3_SELECT_LABELS_H__

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// The pictures the character select shows around a portrait (patches/skins.c), and those a program this one is part of
// (Mario Party Trinity) has over its panel, put together from the arrows, the guide's window and the dialogue's letters
// and buttons in the player's ROM: files of the game's, for its sprites.
namespace mp3 {
    struct Label {
        std::vector<uint8_t> file;
        int width = 0; // of the picture, in its own pixels
    };

    constexpr int ARROW_W = 32, ARROW_H = 56; // the arrows' pictures, shown at a fifth of that

    enum class Button : uint8_t { Z = 0x27, Start = 0x2B }; // the dialogue's codes
    enum class Part { Left, Middle, Right };

    Label arrow_label(std::span<const uint8_t> rom, bool right); // the select's arrow, with L or R in it
    Label button_label(std::span<const uint8_t> rom, Button button);
    // `title` in green and `name` in yellow, in the dialogue's letters.
    Label words_label(std::span<const uint8_t> rom, const std::string& title, const std::string& name);
    // Words for the inside of the frame, dark. In the middle of a picture as wide as the widest of `room` needs.
    Label bar_label(std::span<const uint8_t> rom, const std::string& words, const std::vector<std::string>& room = {});
    // ON on green or OFF on grey.
    Label state_label(std::span<const uint8_t> rom, bool on);
    // The mode select's badge over online play (patches/online_grid.c): NEW! on a shiny green pill. A light sweeps over it
    // from picture 1 to 7, and picture 0 is without.
    Label new_badge(std::span<const uint8_t> rom, int picture);
    // The frame of the guide's window on the select, as high as one line of words needs, or two with a rule between them:
    // a side, or 8 pixels between them.
    Label frame_label(std::span<const uint8_t> rom, Part part, int lines);
}

#endif
