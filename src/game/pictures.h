#ifndef __MP3_PICTURES_H__
#define __MP3_PICTURES_H__

#include <cstdint>
#include <map>
#include <span>
#include <string_view>
#include <vector>

// The game's picture files (sprites) and the textures in its model files, read, drawn on and put back.
namespace mp3 {
    struct Picture {
        int w = 0, h = 0;
        std::vector<uint32_t> rgba; // 0xRRGGBBAA

        Picture() = default;
        Picture(int w, int h, uint32_t fill = 0) : w(w), h(h), rgba(size_t(w) * h, fill) {}
        uint32_t at(int x, int y) const {
            return x < 0 || y < 0 || x >= w || y >= h ? 0 : rgba[size_t(y) * w + x];
        }
        void set(int x, int y, uint32_t c) {
            if (x >= 0 && y >= 0 && x < w && y < h) rgba[size_t(y) * w + x] = c;
        }
    };

    struct Box {
        int x = 0, y = 0, w = 0, h = 0;
    };

    // The box around what isn't transparent.
    Box ink(const Picture& p);
    // `from` of `p`, drawn over `to` in the box `at`, as big as fits in it with its shape kept, in its middle (at its foot
    // with `foot`).
    void draw(Picture& to, Box at, const Picture& p, Box from, bool foot = false);
    void fill(Picture& to, Box at, uint32_t colour);

    // The pictures of a picture file with a palette. Empty when it isn't one.
    std::vector<Picture> read_pictures(std::span<const uint8_t> file);
    // The file with some of its pictures changed, each of the size it had. The colours of the others stay as they are.
    std::vector<uint8_t> with_pictures(std::span<const uint8_t> file, const std::map<int, Picture>& changed);

    // The file, as many pictures shown for as long, with every one of them empty and of this size.
    std::vector<uint8_t> resized(std::span<const uint8_t> file, int w, int h);

    // A model file with its texture `number` (in the file's order) changed, of the size it had; and with the texture named
    // `name` called `to`, a name as long.
    Picture read_texture(std::span<const uint8_t> model, int number);
    std::vector<uint8_t> with_texture(std::span<const uint8_t> model, int number, const Picture& p);
    std::vector<uint8_t> with_name(std::span<const uint8_t> model, std::string_view name, std::string_view to);
    // The first name in the model that ends so, "" for none.
    std::string_view name_ending(std::span<const uint8_t> model, std::string_view ending);
}

#endif
