#include <algorithm>
#include <array>

#include "rom_files.h"

namespace {
    constexpr uint32_t FILES = 0x557E20; // the main file system's place in the ROM

    // The ROM from a place on. Past its end it reads zeros.
    struct Reader {
        std::span<const uint8_t> rom;
        size_t at;

        uint8_t byte() {
            return at < rom.size() ? rom[at++] : 0;
        }
        uint32_t word() {
            uint32_t v = 0;
            for (int i = 0; i < 4; i++) v = v << 8 | byte();
            return v;
        }
    };

    enum { NONE, LZ, SLIDE, FSLIDE, FSLIDE_2, RLE };

    std::vector<uint8_t> decode(Reader in, uint32_t size, uint32_t type) {
        std::vector<uint8_t> out;
        out.reserve(size);
        auto put = [&](uint8_t b) {
            if (out.size() < size) out.push_back(b);
        };
        if (type == NONE) {
            while (out.size() < size) put(in.byte());
        } else if (type == LZ) {
            std::array<uint8_t, 1024> window{};
            uint32_t at = 958, flags = 0;
            auto both = [&](uint8_t b) {
                put(b);
                window[at] = b;
                at = (at + 1) & 0x3FF;
            };
            while (out.size() < size) {
                flags >>= 1;
                if (!(flags & 0x100)) flags = 0xFF00 | in.byte();
                if (flags & 1) {
                    both(in.byte());
                } else {
                    uint32_t from = in.byte(), length = in.byte();
                    from |= (length & 0xC0) << 2;
                    length = 3 + (length & 0x3F);
                    for (uint32_t i = 0; i < length; i++) both(window[(from + i) & 0x3FF]);
                }
            }
        } else if (type == SLIDE || type == FSLIDE || type == FSLIDE_2) {
            in.word(); // the size again
            uint32_t flags = 0;
            int left = 0;
            while (out.size() < size) {
                if (left == 0) {
                    flags = in.word();
                    left = 32;
                }
                if (flags & 0x80000000) {
                    put(in.byte());
                } else {
                    uint32_t pair = in.byte() << 8;
                    pair |= in.byte();
                    size_t back = (pair & 0xFFF) + 1;
                    uint32_t length = pair >> 12;
                    length = length == 0 ? 0x12 + in.byte() : length + 2;
                    for (uint32_t i = 0; i < length; i++) put(back > out.size() ? 0 : out[out.size() - back]);
                }
                flags <<= 1;
                left--;
            }
        } else if (type == RLE) {
            while (out.size() < size) {
                uint32_t n = in.byte();
                if (n & 0x80) {
                    for (n -= 0x80; n > 0; n--) put(in.byte());
                } else {
                    uint8_t b = in.byte();
                    if (n == 0 && in.at >= in.rom.size()) break;
                    for (; n > 0; n--) put(b);
                }
                if (in.at >= in.rom.size()) break;
            }
        }
        return out;
    }

    // What is at a place: its size, how it is packed, and it.
    std::vector<uint8_t> unpack(std::span<const uint8_t> rom, size_t at) {
        Reader in{rom, at};
        uint32_t size = in.word(), type = in.word();
        if (in.at >= rom.size() || size > 0x400000) return {};
        return decode(in, size, type);
    }
}

std::vector<uint8_t> mp3::read_file(std::span<const uint8_t> rom, uint32_t dir, uint32_t file) {
    auto word = [&](size_t at) { return Reader{rom, at}.word(); };
    if (dir >= word(FILES)) return {};
    size_t files = FILES + size_t(word(FILES + 4 + 4 * size_t(dir)));
    if (file >= word(files)) return {};
    size_t at = files + word(files + 4 + 4 * size_t(file));
    return unpack(rom, at);
}

std::vector<uint8_t> mp3::read_text(std::span<const uint8_t> rom, uint32_t strings, uint32_t group) {
    auto word = [&](size_t at) { return Reader{rom, at}.word(); };
    if (group >= word(strings)) return {};
    return unpack(rom, strings + size_t(word(strings + 4 + 4 * size_t(group))));
}

// A group is a count, its strings' places, and the strings: a length (the letters with the 0 that ends them, and one more),
// the letters, and zeros to an even size.
std::vector<uint8_t> mp3::change_text(std::span<const uint8_t> group,
        const std::function<std::optional<std::vector<uint8_t>>(uint32_t, const std::vector<uint8_t>&)>& change) {
    auto word = [&](size_t at) { return Reader{group, at}.word(); };
    if (group.size() < 4) return {};
    const uint32_t count = word(0);
    if (count > (group.size() - 4) / 4) return {};
    std::vector<uint8_t> places, body;
    bool changed = false;
    auto put = [](std::vector<uint8_t>& to, uint32_t v, int bytes) {
        while (bytes-- > 0) to.push_back(uint8_t(v >> (8 * bytes)));
    };
    put(places, count, 4);
    for (uint32_t i = 0; i < count; i++) {
        size_t from = word(4 + 4 * size_t(i)), to = i + 1 < count ? word(8 + 4 * size_t(i)) : group.size();
        if (from + 2 > to || to > group.size()) return {};
        put(places, 4 + 4 * count + uint32_t(body.size()), 4);
        std::vector<uint8_t> text(group.begin() + from + 2, std::find(group.begin() + from + 2, group.begin() + to, 0));
        if (std::optional<std::vector<uint8_t>> now = change(i, text)) {
            changed = true;
            put(body, uint32_t(now->size()) + 2, 2);
            body.insert(body.end(), now->begin(), now->end());
            body.push_back(0);
        } else {
            body.insert(body.end(), group.begin() + from, group.begin() + to);
        }
        while (body.size() % 2) body.push_back(0);
    }
    if (!changed) return {};
    places.insert(places.end(), body.begin(), body.end());
    return places;
}
