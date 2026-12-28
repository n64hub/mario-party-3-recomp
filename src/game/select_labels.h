#ifndef __MP3_SELECT_LABELS_H__
#define __MP3_SELECT_LABELS_H__

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// The pictures the character select shows around a portrait (patches/skins.c) and over its panel (patches/board_outfits.c),
// put together from the arrows, the guide's window and the dialogue's letters and buttons in the player's ROM: files of the
// game's, for its sprites.
namespace mp3 {
    struct Label {
        std::vector<uint8_t> file;
        int width = 0; // of the picture, in its own pixels
    };

    constexpr int ARROW_W = 32, ARROW_H = 56; // the arrows' pictures, shown at a fifth of that

    enum class Button : uint8_t { Z = 0x27, Start = 0x2B }; // the dialogue's codes
    enum class Part { Left, Middle, Right };

    Label arrow_label(std::span<const uint8_t> rom, bool right, bool sign); // the select's arrow, with L or R in it for `sign`
    Label button_label(std::span<const uint8_t> rom, Button button);
    // `title` in green and `name` in yellow, in the dialogue's letters. In the middle of a picture as wide as the widest of
    // `room` needs.
    Label words_label(std::span<const uint8_t> rom, const std::string& title, const std::string& name,
        const std::vector<std::string>& room = {});
    // The frame of the guide's window on the select, as high as one line of words needs: a side, or 8 pixels between them.
    Label frame_label(std::span<const uint8_t> rom, Part part);
}

#endif
