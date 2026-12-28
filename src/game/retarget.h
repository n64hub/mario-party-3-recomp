#ifndef __MP3_RETARGET_H__
#define __MP3_RETARGET_H__

#include <array>
#include <cstdint>
#include <span>
#include <vector>

// A movement of one of the game's models, made over for another model with another build. The game has every movement for
// the eight characters it lets a player be; one it only shows on a board or in the story has a few of its own. Both are in
// the player's ROM, and so is all that is made here: nothing of the game is in this code but where a model's joints are.
namespace mp3 {
    // Which joints of a model (its groups, in the file's order) are what. A limb goes from the body outwards; the last one
    // in it is the hand or the foot. `hook` holds what the character carries.
    struct Build {
        int body = 0;
        int head = -1;
        std::vector<int> right_arm, left_arm, right_leg, left_leg;
        int hook = -1;
        // Where a hand of this model points when it is not turned: down along y for one that hangs from an arm, out to the
        // side for one that floats beside the body.
        bool hands_out = false;
    };

    struct Joint {
        int parent = -1;
        std::array<float, 3> move{}, turn{}, scale{ 1, 1, 1 };
        std::vector<std::array<float, 3>> points; // of the meshes that hang on it
    };

    // A model file's joints as it stands still. Empty when the file is not one.
    std::vector<Joint> read_joints(std::span<const uint8_t> model);

    // `motion`, a movement file of a model with the joints `from`, for a model with the joints `to`. Empty when it is not one.
    std::vector<uint8_t> retarget(std::span<const uint8_t> motion, const std::vector<Joint>& from, const Build& from_build,
        const std::vector<Joint>& to, const Build& to_build);
}

#endif
