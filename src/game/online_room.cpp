// ONLINE PLAY. Online on the game's own mode select: the room the engine draws over the game
// (lib/mario-party-engine/src/netplay/room_overlay.h) in Mario Party 3's look, and the natives patches/online_lift.c,
// the Star Lift that opens it, calls. Start in the room starts every player's game again into the match (main.cpp gives
// the runtime the program's arguments for that).
//
// The look is read from the player's ROM the first time the mode select asks for Online, from directory 0 of the game's
// file system (mainfs), the files its message windows use:
// - 0x2C, the letters: 10 by 12 each, 4 bits a pixel, by the game's own character codes from 0x30. 15 is the letter
//   and 8 its paler pixels. The game moves on by D_800A2194_main's width after a letter, and draws a shadow under it;
// - 0x91, the window with a yellow border that the mode select's messages are in, a sprite of one picture 230 by 42;
// - 0x30, the glove that points at a choice, a sprite of one picture, which func_80060394_main's choices draw at 0.8 of
//   its size, moving 4 to the right and back.
// The room's sounds are the ones those windows make. A file that isn't as described leaves the room without a look, and
// the mode select without Online.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <mutex>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>

#include "engine_native.h"
#include "librecomp/game.hpp"
#include "librecomp/helpers.hpp"
#include "menu.h"
#include "recomp.h"
#include "room_overlay.h"

namespace {
    using netplay::RoomSkin;
    using netplay::RoomSound;
    using netplay::SkinImage;
    using Bytes = std::vector<uint8_t>;

    // Big endian reads that throw past the end (std::out_of_range), so a ROM that isn't laid out so ends in no skin.
    struct Reader {
        std::span<const uint8_t> bytes;

        uint8_t u8(size_t at) const {
            if (at >= bytes.size()) {
                throw std::out_of_range("online room: past the end of the game's data");
            }
            return bytes[at];
        }
        uint16_t u16(size_t at) const { return uint16_t(u8(at) << 8 | u8(at + 1)); }
        uint32_t u32(size_t at) const { return uint32_t(u16(at)) << 16 | u16(at + 2); }
    };

    // mainfs: a count and that many offsets to directories, each laid out the same way over its files. A file is its
    // size unpacked, the way it is packed, and its data.
    constexpr size_t MAINFS = 0x557E20;
    constexpr uint32_t MOST_UNPACKED = 0x40000;

    // Bytes and copies of the last 1024 (a copy's place counts from the window's start, where the writing begins at
    // 958), a flag bit for each, the lowest first.
    void unpack_lz(const Reader& rom, size_t at, uint32_t size, Bytes& out) {
        std::array<uint8_t, 1024> window{};
        size_t place = 958;
        auto put = [&](uint8_t byte) {
            out.push_back(byte);
            window[place] = byte;
            place = (place + 1) % window.size();
        };
        uint32_t flags = 0;
        while (out.size() < size) {
            flags >>= 1;
            if (!(flags & 0x100)) {
                flags = 0xFF00u | rom.u8(at++);
            }
            if (flags & 1) {
                put(rom.u8(at++));
                continue;
            }
            size_t from = rom.u8(at) | (rom.u8(at + 1) & 0xC0) << 2;
            int length = (rom.u8(at + 1) & 0x3F) + 3;
            at += 2;
            for (int i = 0; i < length; i++) {
                put(window[(from + i) % window.size()]);
            }
        }
    }

    // Bytes and copies of what is already out, 32 flag bits at a time, the highest first.
    void unpack_slide(const Reader& rom, size_t at, uint32_t size, Bytes& out) {
        at += 4;
        uint32_t flags = 0;
        for (int left = 0; out.size() < size; left--, flags <<= 1) {
            if (left == 0) {
                flags = rom.u32(at);
                at += 4;
                left = 32;
            }
            if (flags & 0x80000000u) {
                out.push_back(rom.u8(at++));
                continue;
            }
            uint32_t copy = rom.u16(at);
            at += 2;
            size_t back = (copy & 0xFFF) + 1;
            int length = (copy >> 12) ? int(copy >> 12) + 2 : rom.u8(at++) + 18;
            for (int i = 0; i < length; i++) {
                out.push_back(back <= out.size() ? out[out.size() - back] : 0);
            }
        }
    }

    // Runs: a count and the byte it repeats, or 128 and more and that many less 128 bytes as they are.
    void unpack_runs(const Reader& rom, size_t at, uint32_t size, Bytes& out) {
        while (out.size() < size) {
            uint8_t count = rom.u8(at++);
            if (count < 128) {
                out.insert(out.end(), count, rom.u8(at++));
                continue;
            }
            for (int i = 128; i < count; i++) {
                out.push_back(rom.u8(at++));
            }
        }
    }

    Bytes read_file(const Reader& rom, uint32_t directory, uint32_t file) {
        size_t at = MAINFS + rom.u32(MAINFS + 4 + 4 * directory);
        at += rom.u32(at + 4 + 4 * file);
        uint32_t size = rom.u32(at), packed = rom.u32(at + 4);
        if (size > MOST_UNPACKED) {
            throw std::out_of_range("online room: a file too big to be one of its pictures");
        }
        Bytes out;
        out.reserve(size + 256);
        switch (packed) {
            case 1: unpack_lz(rom, at + 8, size, out); break;
            case 2:
            case 3:
            case 4: unpack_slide(rom, at + 8, size, out); break;
            case 5: unpack_runs(rom, at + 8, size, out); break;
            default: throw std::out_of_range("online room: a file packed another way");
        }
        out.resize(size);
        return out;
    }

    // The first picture of a sprite file: offsets to its pictures, animations, pixels and palette, then the counts,
    // its size, its bits a pixel (4 or 8, by palette) at 0x19. A picture has its pixels' offset and its size.
    SkinImage sprite_picture(const Bytes& file) {
        Reader in{file};
        size_t picture = in.u32(0), palette = in.u32(12);
        int bits = in.u8(0x19);
        size_t pixels = in.u32(picture);
        SkinImage out;
        out.w = in.u16(picture + 4);
        out.h = in.u16(picture + 6);
        if (((bits != 4) && (bits != 8)) || (out.w > 320) || (out.h > 240)) {
            throw std::out_of_range("online room: a sprite of another kind");
        }
        size_t row = bits == 4 ? (out.w + 1) / 2 : out.w;
        for (int y = 0; y < out.h; y++) {
            for (int x = 0; x < out.w; x++) {
                uint8_t index = in.u8(pixels + y * row + (bits == 4 ? x / 2 : x));
                if (bits == 4) {
                    index = (x % 2) ? index & 0xF : index >> 4;
                }
                uint16_t c = in.u16(palette + 2 * index);
                for (int shift : { 11, 6, 1 }) {
                    out.rgba.push_back(uint8_t((c >> shift & 0x1F) * 255 / 31));
                }
                out.rgba.push_back((c & 1) ? 255 : 0);
            }
        }
        return out;
    }

    // `from` drawn at `scale`, moved right by `dx`, in a picture `w` by `h` whose middle is its own.
    SkinImage drawn_at(const SkinImage& from, float scale, float dx, int w, int h) {
        auto at = [&](int x, int y, int channel) -> float {
            if ((x < 0) || (y < 0) || (x >= from.w) || (y >= from.h)) {
                return 0.0f;
            }
            return from.rgba[(size_t(y) * from.w + x) * 4 + channel];
        };
        SkinImage out{ w, h, Bytes(size_t(w) * h * 4) };
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                float u = (x + 0.5f - w / 2.0f - dx) / scale + from.w / 2.0f - 0.5f;
                float v = (y + 0.5f - h / 2.0f) / scale + from.h / 2.0f - 0.5f;
                int left = int(std::floor(u)), top = int(std::floor(v));
                float alpha = 0.0f, colour[3] = {};
                for (int i = 0; i < 4; i++) {
                    int px = left + (i & 1), py = top + (i >> 1);
                    float part = ((i & 1) ? u - left : 1.0f - (u - left)) * ((i >> 1) ? v - top : 1.0f - (v - top));
                    part *= at(px, py, 3) / 255.0f;
                    alpha += part;
                    for (int c = 0; c < 3; c++) {
                        colour[c] += part * at(px, py, c);
                    }
                }
                uint8_t* to = &out.rgba[(size_t(y) * w + x) * 4];
                for (int c = 0; c < 3; c++) {
                    to[c] = alpha > 0.0f ? uint8_t(std::min(255.0f, colour[c] / alpha + 0.5f)) : 0;
                }
                to[3] = uint8_t(std::min(255.0f, alpha * 255.0f + 0.5f));
            }
        }
        return out;
    }

    constexpr int LETTER_W = 10, LETTER_H = 12, LETTER_BYTES = LETTER_W / 2 * LETTER_H;
    constexpr int FIRST_LETTER = 0x30;
    constexpr size_t LETTER_WIDTHS = 0x800A2194 - 0x80000400 + 0x1000;  // D_800A2194_main in the ROM
    constexpr uint8_t LETTER = 0xF;
    constexpr uint8_t SOFT_ALPHA = 0x88;    // a letter's paler pixels
    constexpr uint8_t SHADOW_ALPHA = 0x3A;  // of black: the game's grey on the windows' pale middle

    // The characters whose code in the game's font isn't their ASCII one.
    struct OwnCode {
        char ascii;
        uint8_t code;
    };
    constexpr OwnCode OWN_CODES[] = {
        { '+', 0x3C }, { '-', 0x3D }, { '"', 0x5B }, { '\'', 0x5C }, { '(', 0x5D }, { ')', 0x5E }, { '/', 0x5F },
        { ':', 0x7B }, { '%', 0x7C }, { '&', 0x7E }, { ',', 0x82 }, { '.', 0x85 }, { '_', 0x86 }, { '!', 0xC2 },
        { '?', 0xC3 },
    };

    void add_letter(RoomSkin& skin, const Reader& rom, const Reader& font, char ascii, uint8_t code) {
        size_t at = font.u32(8) + size_t(code - FIRST_LETTER) * LETTER_BYTES;
        netplay::SkinLetter letter;
        auto pixel = [&](int x, int y) -> uint8_t {
            if ((x < 0) || (y < 0) || (x >= LETTER_W) || (y >= LETTER_H)) {
                return 0;
            }
            uint8_t two = font.u8(at + (y * LETTER_W + x) / 2);
            return (x % 2) ? two & 0xF : two >> 4;
        };
        // White, which takes the text's colour, over its own shadow in black a pixel right and down.
        letter.image = { LETTER_W + 1, LETTER_H + 1, {} };
        for (int y = 0; y <= LETTER_H; y++) {
            for (int x = 0; x <= LETTER_W; x++) {
                uint8_t here = pixel(x, y), white = (here || !pixel(x - 1, y - 1)) ? 255 : 0;
                uint8_t alpha = here == LETTER ? 255 : here ? SOFT_ALPHA : white ? 0 : SHADOW_ALPHA;
                letter.image.rgba.insert(letter.image.rgba.end(), { white, white, white, alpha });
            }
        }
        letter.y = 1;
        letter.advance = rom.u8(LETTER_WIDTHS + code);
        skin.letters[ascii] = std::move(letter);
    }

    // What the game's thread plays next (mp3_online_sound), from the menus' thread.
    std::mutex sounds_mutex;
    std::deque<int16_t> sounds;

    // The game's sound effects (HuAudFXPlay) of its message windows and their choices.
    int16_t sound_effect(RoomSound sound) {
        switch (sound) {
            case RoomSound::Open: return 0x11D;
            case RoomSound::Close: return 0x137;
            case RoomSound::Move: return 1;
            case RoomSound::Confirm: return 3;
            case RoomSound::Back: return 4;
        }
        return 0;
    }

    RoomSkin read_skin(std::span<const uint8_t> bytes) {
        Reader rom{bytes};
        RoomSkin skin;

        skin.frame = sprite_picture(read_file(rom, 0, 0x91));
        skin.left = skin.right = 14;
        skin.top = skin.bottom = 14;

        Bytes font_file = read_file(rom, 0, 0x2C);
        Reader font{font_file};
        for (char c = '0'; c <= '9'; c++) add_letter(skin, rom, font, c, c);
        for (char c = 'A'; c <= 'Z'; c++) add_letter(skin, rom, font, c, c);
        for (char c = 'a'; c <= 'z'; c++) add_letter(skin, rom, font, c, c);
        for (const OwnCode& own : OWN_CODES) add_letter(skin, rom, font, own.ascii, own.code);
        skin.letters[' '].advance = rom.u8(LETTER_WIDTHS + ' ');

        // The glove's way right and back, 18 of the game's frames at 60 a second, in steps of two.
        SkinImage glove = sprite_picture(read_file(rom, 0, 0x30));
        constexpr int STEPS = 9;
        for (int i = 0; i < STEPS; i++) {
            float right = 4.0f * std::sin(float(i) / STEPS * std::numbers::pi_v<float>);
            skin.cursor.push_back(drawn_at(glove, 0.8f, right - 2.0f, 24, 20));
        }
        skin.cursor_ms = 33;
        skin.choice_indent = 24;

        skin.text_width = 228;
        skin.pad_x = 12;
        skin.pad_y = 10;
        // The windows' own text colours on their pale middle.
        skin.title = { 255, 64, 64, 255 };
        skin.text = { 0, 0, 255, 255 };
        skin.choice = { 0, 0, 255, 255 };
        skin.cannot = { 160, 150, 190, 255 };
        skin.turning = { 255, 64, 64, 255 };

        skin.sound = [](RoomSound sound) {
            std::lock_guard lock(sounds_mutex);
            sounds.push_back(sound_effect(sound));
        };
        return skin;
    }

    // The room has its look, read once. Only the game's thread asks.
    bool has_look() {
        static const bool look = [] {
            try {
                mp_netplay_menu::set_room_skin(read_skin(recomp::get_rom()));
                return true;
            } catch (const std::out_of_range& e) {
                fprintf(stderr, "%s; the mode select has no Online\n", e.what());
                return false;
            }
        }();
        return look;
    }
}

// Whether the mode select has Online: where the start menu shows its own, and not in a match.
extern "C" void mp3_online_on(uint8_t* rdram, recomp_context* ctx) {
    _return<uint32_t>(ctx, mp_netplay_menu::game_pages_on() && !mp_netplay::session() && has_look());
}

// Opens the room. False when it can't.
extern "C" void mp3_online_show(uint8_t* rdram, recomp_context* ctx) {
    {
        std::lock_guard lock(sounds_mutex);
        sounds.clear();
    }
    _return<uint32_t>(ctx, mp_netplay_menu::show_room());
}

extern "C" void mp3_online_showing(uint8_t* rdram, recomp_context* ctx) {
    _return<uint32_t>(ctx, mp_netplay_menu::room_showing());
}

// The room's next sound effect to play, 0 for none.
extern "C" void mp3_online_sound(uint8_t* rdram, recomp_context* ctx) {
    std::lock_guard lock(sounds_mutex);
    int16_t effect = 0;
    if (!sounds.empty()) {
        effect = sounds.front();
        sounds.pop_front();
    }
    _return<int32_t>(ctx, effect);
}
