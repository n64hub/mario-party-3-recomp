#ifndef __MP3_MODELS_H__
#define __MP3_MODELS_H__

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "pictures.h"
#include "retarget.h"

// Changes to a model file of the game's (model_file.h), and a picture of one.
namespace mp3 {
    // With the joint the game hangs what a character carries on, which only those a player can be have: `item_hook`, on
    // joint `hand` at `at`. It is the first joint after those that hang on the hand, so the others' numbers may change.
    std::vector<uint8_t> with_hook(std::span<const uint8_t> model, int hand, const std::array<float, 3>& at);
    // With nothing to see of what hangs on a joint itself.
    std::vector<uint8_t> without(std::span<const uint8_t> model, int joint);

    // As many times as big.
    std::vector<uint8_t> scaled(std::span<const uint8_t> model, float size);

    // Every colour of one of these hues (in degrees, `first` to `last`) turned to `to`, as light and as strong.
    struct Dye {
        int first = 0, last = 0, to = 0;
        explicit operator bool() const { return first != last; }
    };
    std::vector<uint8_t> dyed(std::span<const uint8_t> model, const Dye& dye);
    void dye(Picture& p, const Dye& dye);

    // The model from the front and a little to the side, on nothing, as big as it can be in a picture of this size: its
    // joints as given (from read_joints), and of those only `top` and what hangs on it, or all for -1.
    Picture draw_model(std::span<const uint8_t> model, const std::vector<Joint>& joints, int top, int w, int h);
}

#endif
