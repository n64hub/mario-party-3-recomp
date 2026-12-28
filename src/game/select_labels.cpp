#include <algorithm>

#include "pictures.h"
#include "rom_files.h"
#include "select_labels.h"

// The dialogue's letters are file 0x2C of directory 0: at 0x0, 0x4 and 0x8 the places of its palette (RGBA5551), of 16
// buttons and marks (codes 0x20 on, a byte a pixel) and of the letters (0x30 on, four bits a pixel: 15 the letter, 8 its
// soft corners), each 10 x 12. main has how far each code moves the next.

namespace {
    using mp3::Box;
    using mp3::Picture;

    constexpr int GLYPH_W = 10, GLYPH_H = 12, LETTER = GLYPH_W * GLYPH_H / 2;
    constexpr uint32_t WIDTHS = 0xA2D94; // in the game's file
    constexpr uint32_t OUTLINE = 0x424242FF, GREEN = 0x63FF42FF, YELLOW = 0xFFFF42FF, WHITE = 0xFFFFFFFF;
    constexpr uint32_t ARROW_FILE[2] = {0x12, 0x13}; // of directory 0x14: to the left, to the right
    constexpr uint32_t WINDOW_FILE = 0x87; // of directory 0: the guide's window, 226 x 46
    constexpr int MOST = 144; // as wide as a texture this high can be

    uint32_t be(std::span<const uint8_t> b, size_t at, int bytes) {
        uint32_t v = 0;
        for (int i = 0; i < bytes; i++) v = v << 8 | (at + i < b.size() ? b[at + i] : 0);
        return v;
    }

    uint8_t code_of(char c) {
        switch (c) {
            case ':': return 0x7B;
            case '\'': return 0x5C;
            case ',': return 0x82;
            case '.': return 0x85;
            case '-': return 0x3D;
            case '!': return 0xC2;
        }
        return uint8_t(c);
    }

    int letter(std::span<const uint8_t> font, uint8_t code, int x, int y) {
        if (code < 0x30 || x < 0 || y < 0 || x >= GLYPH_W || y >= GLYPH_H) return 0;
        const int at = y * GLYPH_W + x;
        const uint32_t b = be(font, be(font, 8, 4) + (code - 0x30) * LETTER + at / 2, 1);
        return at % 2 ? b & 15 : b >> 4;
    }

    // The letter's pixels in `colour`, `size` times as big, with a dark edge of a pixel of the picture's around them.
    void put_letter(Picture& to, std::span<const uint8_t> font, uint8_t code, int left, int top, int size, uint32_t colour) {
        for (int pass = 0; pass < 2; pass++) {
            for (int y = 0; y < GLYPH_H * size; y++) {
                for (int x = 0; x < GLYPH_W * size; x++) {
                    if (letter(font, code, x / size, y / size) < 15) continue;
                    if (pass == 1) {
                        to.set(left + x, top + y, colour);
                        continue;
                    }
                    for (int dy = -1; dy <= 1; dy++) {
                        for (int dx = -1; dx <= 1; dx++) {
                            if (to.at(left + x + dx, top + y + dy) != colour) to.set(left + x + dx, top + y + dy, OUTLINE);
                        }
                    }
                }
            }
        }
    }

    mp3::Label file_of(std::span<const uint8_t> rom, const Picture& p) {
        const std::vector<uint8_t> arrow = mp3::read_file(rom, 0x14, ARROW_FILE[0]);
        return {mp3::with_pictures(mp3::resized(arrow, p.w, p.h), {{0, p}}), p.w};
    }
}

mp3::Label mp3::arrow_label(std::span<const uint8_t> rom, bool right, bool sign) {
    const std::vector<Picture> arrow = read_pictures(read_file(rom, 0x14, ARROW_FILE[right]));
    const std::vector<uint8_t> font = read_file(rom, 0, 0x2C);
    if (arrow.empty() || font.empty()) return {};
    Picture p(ARROW_W, ARROW_H);
    draw(p, {0, 0, p.w, p.h}, arrow[0], ink(arrow[0]));
    if (!sign) return file_of(rom, p);
    // The letter near the arrow's base, in the middle of what the eye takes for the arrow.
    constexpr int SIZE = 2, BASE = 5;
    const uint8_t code = right ? 'R' : 'L';
    Picture alone(GLYPH_W * SIZE, GLYPH_H * SIZE);
    put_letter(alone, font, code, 0, 0, SIZE, WHITE);
    const Box in = ink(alone), all = ink(p);
    put_letter(p, font, code, (right ? all.x + BASE : all.x + all.w - in.w - BASE) - in.x, (p.h - in.h) / 2 - in.y, SIZE, WHITE);
    return file_of(rom, p);
}

mp3::Label mp3::button_label(std::span<const uint8_t> rom, Button button) {
    const std::vector<uint8_t> font = read_file(rom, 0, 0x2C);
    if (font.empty()) return {};
    const uint32_t palette = be(font, 0, 4), icon = be(font, 4, 4) + (uint8_t(button) - 0x20) * GLYPH_W * GLYPH_H;
    Picture p(16, GLYPH_H);
    for (int y = 0; y < GLYPH_H; y++) {
        for (int x = 0; x < GLYPH_W; x++) {
            const uint32_t c = be(font, palette + 2 * be(font, icon + y * GLYPH_W + x, 1), 2);
            auto five = [&](int shift) { const uint32_t v = c >> shift & 31; return v << 3 | v >> 2; };
            if (c & 1) p.set(x + 3, y, five(11) << 24 | five(6) << 16 | five(1) << 8 | 255);
        }
    }
    return file_of(rom, p);
}

mp3::Label mp3::words_label(std::span<const uint8_t> rom, const std::string& title, const std::string& name,
    const std::vector<std::string>& room) {
    const std::vector<uint8_t> font = read_file(rom, 0, 0x2C);
    if (font.empty()) return {};
    Picture p(MOST, GLYPH_H + 2);
    int x = 1;
    auto width_of = [&](char c) { return int(be(rom, WIDTHS + code_of(c), 1)); };
    auto put = [&](const std::string& words, uint32_t colour) {
        for (char c : words) {
            const int width = width_of(c);
            if (x + width + 1 > p.w) return;
            put_letter(p, font, code_of(c), x, 1, 1, colour);
            x += width;
        }
    };
    put(title, GREEN);
    put(name, YELLOW);
    // Its words in the middle of a width a texture can have.
    const Box in = ink(p);
    int least = std::max(8, in.w);
    for (const std::string& words : room) {
        int width = 2; // the letters' edges
        for (char c : words) width += width_of(c);
        least = std::max(least, std::min(width, MOST));
    }
    Picture out((least + 7) & ~7, p.h);
    draw(out, {(out.w - in.w) / 2, in.y, in.w, in.h}, p, in);
    return file_of(rom, out);
}

mp3::Label mp3::frame_label(std::span<const uint8_t> rom, Part part) {
    const std::vector<Picture> window = read_pictures(read_file(rom, 0, WINDOW_FILE));
    if (window.empty()) return {};
    // Its corners end within these of its edges; between them each row and column is like the next.
    constexpr int TOP = 1, HALF = 14, FOOT = 30, LEFT = 1, SIDE = 16, INSIDE = 100;
    Picture p(part == Part::Middle ? 8 : SIDE, 2 * HALF);
    for (int y = 0; y < p.h; y++) {
        for (int x = 0; x < p.w; x++) {
            const int from = part == Part::Middle ? INSIDE + x : LEFT + (part == Part::Left ? x : p.w - 1 - x);
            p.set(x, y, window[0].at(from, y < HALF ? TOP + y : FOOT + y - HALF));
        }
    }
    return file_of(rom, p);
}
