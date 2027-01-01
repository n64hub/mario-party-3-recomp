#ifndef __MP3_MODELS_H__
#define __MP3_MODELS_H__

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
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

    // With all that hangs on a joint and on those below it as one mesh, of that joint, which is then not turned itself.
    std::vector<uint8_t> joined(std::span<const uint8_t> model, int joint);
    // The name of the first mesh on a joint, and the model with that one's another.
    std::string mesh_name(std::span<const uint8_t> model, int joint);
    std::vector<uint8_t> with_mesh_name(std::span<const uint8_t> model, int joint, std::string_view name);

    // As many times as big.
    std::vector<uint8_t> scaled(std::span<const uint8_t> model, float size);

    // Every colour of one of these hues (in degrees, `first` to `last`) turned to `to`, as light and as strong.
    struct Dye {
        int first = 0, last = 0, to = 0;
        explicit operator bool() const { return first != last; }
    };
    std::vector<uint8_t> dyed(std::span<const uint8_t> model, const Dye& dye);
    void dye(Picture& p, const Dye& dye);

    // The colours of one texture (its number, or OWN for those the model's faces have themselves) from one hue to another
    // and of at least `least` colour, to become one: as light to each other as they were, the palest of them as near to
    // `pale`. With `whites` the greys of the texture are its palest. `flat`: all of them are that one.
    struct Paint {
        static constexpr int OWN = -1;
        int texture = 0;
        float first = 0, last = 360;
        uint32_t colour = 0xFFFFFFFF, pale = 0xFFFFFFFF; // 0xRRGGBBAA
        bool whites = false, flat = false;
        float least = 0.2f;
    };
    // The model painted so, each colour by the first paint it fits. The textures painted get `letter` for the first of
    // their names, 0 to keep them (see dyed).
    std::vector<uint8_t> painted(std::span<const uint8_t> model, std::span<const Paint> paints, char letter);

    // What a model shows of itself in a stretch of its faces, of one mesh: the points there, as the file has them.
    struct Stretch {
        uint32_t first = 0, count = 0;
    };
    std::vector<std::array<float, 3>> points_of(std::span<const uint8_t> model, Stretch faces);
    // The model with nothing to see of them.
    std::vector<uint8_t> hidden(std::span<const uint8_t> model, Stretch faces);
    // Where their mesh is and how it is turned, in a model whose parts hang together by a skeleton (SKL1), not by joints.
    Placed mesh_at(std::span<const uint8_t> model, Stretch faces);

    // A part of another model: these joints of it, as they are placed, and where it goes: a point p there is
    // (p - from) * size + to, in the space that has the mesh it goes on at `mesh`.
    struct Graft {
        std::span<const uint8_t> model;
        std::vector<Placed> joints;
        std::vector<bool> shown;
        std::array<float, 3> from{}, to{};
        float size = 1;
        Placed mesh{{}, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    };
    // The model with that in the place of some of its faces, with its colours and textures.
    std::vector<uint8_t> grafted(std::span<const uint8_t> model, Stretch faces, const Graft& graft);

    // The model from the front and a little to the side, on nothing, as big as it can be in a picture of this size: its
    // joints as given (from read_joints), and of those only `top` and what hangs on it, or all for -1.
    Picture draw_model(std::span<const uint8_t> model, const std::vector<Joint>& joints, int top, int w, int h);
}

#endif
