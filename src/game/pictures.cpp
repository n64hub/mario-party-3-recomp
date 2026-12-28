#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "model_file.h"
#include "pictures.h"

// A picture file: at 0x0 the places of its frames (12 bytes each: a u32 place, u16s width, height and middle), of what
// follows them, of the pixels and of the palette; at 0x19 the bits of a pixel, at 0x1A the colours of the palette, which
// ends the file, RGBA5551.
//
// In a model file (model_file.h) BMP1 is a texture: u16s its number and format, a byte (its colours), u16s width, height
// and its palette's number, 8 bytes, the pixels. PAL1 is a palette: u16s its number and how many, RGBA8888. STRG has the
// names: how many (u16), a byte each for their lengths, their letters.

namespace {
    using Bytes = std::vector<uint8_t>;
    using View = std::span<const uint8_t>;
    using mp3::Chunk;
    using mp3::chunks;
    using mp3::get16;
    using mp3::get32;
    using mp3::Picture;

    void put16(Bytes& b, size_t at, uint32_t v) {
        b[at] = uint8_t(v >> 8);
        b[at + 1] = uint8_t(v);
    }
    void put32(Bytes& b, size_t at, uint32_t v) {
        put16(b, at, v >> 16);
        put16(b, at + 2, v);
    }

    uint32_t wide(uint32_t c) { // of RGBA5551
        auto five = [&](int shift) { uint32_t v = c >> shift & 31; return v << 3 | v >> 2; };
        return five(11) << 24 | five(6) << 16 | five(1) << 8 | (c & 1 ? 255 : 0);
    }
    uint32_t narrow(uint32_t c) {
        auto five = [&](int shift) { return std::min(31u, ((c >> shift & 255) * 31 + 127) / 255); };
        return five(24) << 11 | five(16) << 6 | five(8) << 1 | ((c & 255) >= 128);
    }
    bool clear(uint32_t c) { return (c & 255) < 128; }

    int apart(uint32_t a, uint32_t b) {
        int r = int(a >> 24) - int(b >> 24), g = int(a >> 16 & 255) - int(b >> 16 & 255),
            bl = int(a >> 8 & 255) - int(b >> 8 & 255);
        return 2 * r * r + 4 * g * g + bl * bl;
    }

    // Up to `room` colours (all opaque) that come nearest to those counted.
    std::vector<uint32_t> choose(const std::map<uint32_t, int>& counted, size_t room) {
        std::vector<std::pair<int, uint32_t>> order;
        for (const auto& [c, n] : counted) order.emplace_back(n, c);
        std::sort(order.rbegin(), order.rend());
        std::vector<uint32_t> chosen;
        if (order.size() <= room) {
            for (const auto& [n, c] : order) chosen.push_back(c);
            return chosen;
        }
        if (room == 0) return chosen;
        // The commonest, then each time the one farthest from those chosen, for its number; then a few rounds of means.
        std::vector<double> far(order.size(), 1e18);
        size_t next = 0;
        while (chosen.size() < room) {
            chosen.push_back(order[next].second);
            double best = -1;
            for (size_t i = 0; i < order.size(); i++) {
                far[i] = std::min(far[i], double(apart(order[i].second, chosen.back())));
                double weight = far[i] * std::sqrt(double(order[i].first));
                if (weight > best) best = weight, next = i;
            }
        }
        for (int round = 0; round < 6; round++) {
            std::vector<std::array<double, 4>> sum(chosen.size(), {0, 0, 0, 0});
            for (const auto& [n, c] : order) {
                size_t near = 0;
                for (size_t i = 1; i < chosen.size(); i++) {
                    if (apart(c, chosen[i]) < apart(c, chosen[near])) near = i;
                }
                for (int k = 0; k < 3; k++) sum[near][k] += double(n) * (c >> (24 - 8 * k) & 255);
                sum[near][3] += n;
            }
            for (size_t i = 0; i < chosen.size(); i++) {
                if (sum[i][3] == 0) continue;
                uint32_t c = 255;
                for (int k = 0; k < 3; k++) c |= uint32_t(std::lround(sum[i][k] / sum[i][3])) << (24 - 8 * k);
                chosen[i] = c;
            }
        }
        return chosen;
    }

    // Colours for `pictures` in a palette whose places marked in `used` stay as they are. Gives each picture's pixels as
    // places in the palette, which grows up to `most`.
    std::vector<Bytes> place_colours(std::vector<uint32_t>& palette, std::vector<bool> used, size_t most,
                                     const std::vector<const Picture*>& pictures) {
        std::map<uint32_t, int> counted;
        bool clears = false;
        for (const Picture* p : pictures) {
            for (uint32_t c : p->rgba) {
                if (clear(c)) clears = true;
                else counted[c | 255]++;
            }
        }
        if (palette.size() < most) {
            palette.resize(most, 0);
            used.resize(most, false);
        }
        size_t nothing = 0;
        if (clears) {
            while (nothing < palette.size() && !(used[nothing] && clear(palette[nothing]))) nothing++;
            if (nothing == palette.size()) {
                nothing = std::find(used.begin(), used.end(), false) - used.begin();
                if (nothing == palette.size()) nothing = 0;
                palette[nothing] = 0;
                used[nothing] = true;
            }
        }
        for (size_t i = 0; i < palette.size(); i++) {
            if (used[i] && !clear(palette[i])) counted.erase(palette[i]);
        }
        std::vector<uint32_t> chosen = choose(counted, std::count(used.begin(), used.end(), false));
        for (size_t i = 0, n = 0; i < palette.size() && n < chosen.size(); i++) {
            if (used[i]) continue;
            palette[i] = chosen[n++];
            used[i] = true;
        }
        std::map<uint32_t, uint8_t> nearest;
        std::vector<Bytes> out;
        for (const Picture* p : pictures) {
            Bytes& to = out.emplace_back();
            for (uint32_t c : p->rgba) {
                if (clear(c)) {
                    to.push_back(uint8_t(nothing));
                    continue;
                }
                auto [it, isnew] = nearest.try_emplace(c | 255, uint8_t(0));
                if (isnew) {
                    int best = 1 << 30;
                    for (size_t i = 0; i < palette.size(); i++) {
                        if (!used[i] || clear(palette[i])) continue;
                        int d = apart(c, palette[i]);
                        if (d < best) best = d, it->second = uint8_t(i);
                    }
                }
                to.push_back(it->second);
            }
        }
        while (!used.empty() && !used.back()) {
            used.pop_back();
            palette.pop_back();
        }
        return out;
    }

    struct Frame {
        size_t at;
        int w, h;
    };

    std::vector<Frame> frames_of(View b) {
        std::vector<Frame> out;
        if (get32(b, 0) != 0x20 || b.size() < 0x2C || (b[0x19] != 8 && b[0x19] != 4)) return out;
        uint32_t end = get32(b, 4), palette = get32(b, 12);
        if (end < 0x2C || end > b.size() || palette + size_t(2) > b.size()) return out;
        for (size_t e = 0x20; e + 12 <= end; e += 12) {
            Frame f{get32(b, e), int(get16(b, e + 4)), int(get16(b, e + 6))};
            if (f.at + (size_t(f.w) * f.h * b[0x19] + 7) / 8 > b.size()) return {};
            out.push_back(f);
        }
        return out;
    }

    uint32_t pixel(View b, size_t at, size_t i, int bits) {
        return bits == 8 ? b[at + i] : (i % 2 ? b[at + i / 2] & 15 : b[at + i / 2] >> 4);
    }

    void put_pixels(Bytes& b, size_t at, const Bytes& pixels, int bits) {
        for (size_t i = 0; i < pixels.size(); i++) {
            uint8_t& to = b[bits == 8 ? at + i : at + i / 2];
            to = bits == 8 ? pixels[i] : i % 2 ? uint8_t((to & 0xF0) | pixels[i]) : uint8_t((to & 0x0F) | pixels[i] << 4);
        }
    }

    struct Texture {
        size_t at; // of the pixels
        int w, h, bits; // 4 or 8 with a palette, 32 without
        Chunk palette;
    };

    bool find_texture(View b, int number, Texture& t) {
        std::vector<Chunk> all = chunks(b, "BMP1");
        if (number < 0 || size_t(number) >= all.size() || all[number].size < 17) return false;
        Chunk c = all[number];
        t.w = int(get16(b, c.at + 5));
        t.h = int(get16(b, c.at + 7));
        size_t pixels = size_t(t.w) * t.h;
        if (pixels == 0) return false;
        t.at = c.at + 17;
        size_t size = c.size - 17;
        if (get16(b, c.at + 2) == 0x0127) {
            t.at = c.at + 13;
            t.bits = 32;
            return c.size - 13 >= 4 * pixels;
        }
        t.bits = size >= pixels ? 8 : 4;
        if (size < (pixels * t.bits + 7) / 8) return false;
        for (Chunk p : chunks(b, "PAL1")) {
            if (p.size >= 8 && get16(b, p.at) == get16(b, c.at + 9)) {
                t.palette = p;
                return true;
            }
        }
        return false;
    }
}

mp3::Box mp3::ink(const Picture& p) {
    int x0 = p.w, y0 = p.h, x1 = 0, y1 = 0;
    for (int y = 0; y < p.h; y++) {
        for (int x = 0; x < p.w; x++) {
            if (clear(p.at(x, y))) continue;
            x0 = std::min(x0, x), x1 = std::max(x1, x + 1);
            y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
        }
    }
    return x1 > x0 ? Box{x0, y0, x1 - x0, y1 - y0} : Box{};
}

void mp3::fill(Picture& to, Box at, uint32_t colour) {
    for (int y = at.y; y < at.y + at.h; y++) {
        for (int x = at.x; x < at.x + at.w; x++) to.set(x, y, colour);
    }
}

void mp3::draw(Picture& to, Box at, const Picture& p, Box from, bool foot) {
    if (at.w <= 0 || at.h <= 0 || from.w <= 0 || from.h <= 0) return;
    double scale = std::min(double(at.w) / from.w, double(at.h) / from.h);
    int w = std::max(1, int(std::lround(from.w * scale))), h = std::max(1, int(std::lround(from.h * scale)));
    int left = at.x + (at.w - w) / 2, top = at.y + (foot ? at.h - h : (at.h - h) / 2);
    double sx = double(from.w) / w, sy = double(from.h) / h;
    // Each pixel is the mean of what it covers, of at least a pixel's width around its middle.
    double half_x = std::max(sx, 1.0) / 2, half_y = std::max(sy, 1.0) / 2;
    bool same = w == from.w && h == from.h;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double r = 0, g = 0, b = 0, a = 0, all = 0;
            double cx = (x + 0.5) * sx, cy = (y + 0.5) * sy;
            int x0 = same ? x : int(std::floor(cx - half_x)), x1 = same ? x + 1 : int(std::ceil(cx + half_x));
            int y0 = same ? y : int(std::floor(cy - half_y)), y1 = same ? y + 1 : int(std::ceil(cy + half_y));
            for (int v = y0; v < y1; v++) {
                double wy = same ? 1 : std::min(v + 1.0, cy + half_y) - std::max(double(v), cy - half_y);
                for (int u = x0; u < x1; u++) {
                    double n = wy * (same ? 1 : std::min(u + 1.0, cx + half_x) - std::max(double(u), cx - half_x));
                    if (n <= 0) continue;
                    all += n;
                    if (u < 0 || v < 0 || u >= from.w || v >= from.h) continue;
                    uint32_t c = p.at(from.x + u, from.y + v);
                    double k = n * (c & 255) / 255;
                    r += k * (c >> 24), g += k * (c >> 16 & 255), b += k * (c >> 8 & 255), a += k;
                }
            }
            if (a <= 0 || all <= 0) continue;
            double cover = a / all;
            uint32_t under = to.at(left + x, top + y);
            if ((under & 255) < 128) { // nothing there: an edge is all or nothing
                if (cover < 0.5) continue;
                cover = 1;
            }
            uint32_t c = 255;
            const double over[3] = {r / a, g / a, b / a};
            for (int k = 0; k < 3; k++) {
                int shift = 24 - 8 * k;
                double v = over[k] * cover + (under >> shift & 255) * (1 - cover);
                c |= uint32_t(std::clamp(std::lround(v), 0l, 255l)) << shift;
            }
            to.set(left + x, top + y, c);
        }
    }
}

std::vector<mp3::Picture> mp3::read_pictures(View file) {
    std::vector<Picture> out;
    size_t palette = get32(file, 12);
    for (const Frame& f : frames_of(file)) {
        Picture& p = out.emplace_back(f.w, f.h);
        for (size_t i = 0; i < p.rgba.size(); i++) {
            p.rgba[i] = wide(get16(file, palette + 2 * pixel(file, f.at, i, file[0x19])));
        }
    }
    return out;
}

std::vector<uint8_t> mp3::resized(View file, int w, int h) {
    std::vector<Frame> frames = frames_of(file);
    if (frames.empty()) return {};
    const size_t pixels = get32(file, 8), size = (size_t(w) * h * file[0x19] + 7) / 8;
    if (pixels < 0x2C || pixels > file.size()) return {};
    Bytes out(file.begin(), file.begin() + pixels);
    out.resize(pixels + size * frames.size() + 2, 0);
    put32(out, 12, uint32_t(pixels + size * frames.size()));
    put16(out, 0x14, w);
    put16(out, 0x16, uint32_t(h * frames.size()));
    out[0x1A] = 1;
    for (size_t i = 0; i < frames.size(); i++) {
        size_t at = 0x20 + 12 * i;
        put32(out, at, uint32_t(pixels + size * i));
        put16(out, at + 4, w);
        put16(out, at + 6, h);
        put16(out, at + 8, w / 2);
        put16(out, at + 10, h / 2);
    }
    return out;
}

std::vector<uint8_t> mp3::with_pictures(View file, const std::map<int, Picture>& changed) {
    Bytes out(file.begin(), file.end());
    std::vector<Frame> frames = frames_of(file);
    if (frames.empty()) return out;
    int bits = file[0x19];
    size_t at = get32(file, 12), most = bits == 8 ? 255 : 16;
    std::vector<uint32_t> palette;
    for (size_t p = at; p + 2 <= file.size() && palette.size() < 256; p += 2) palette.push_back(wide(get16(file, p)));
    std::vector<bool> used(palette.size(), false);
    std::vector<Picture> round; // in the colours a palette can hold
    std::vector<const Picture*> pictures;
    std::vector<Frame> places;
    for (size_t i = 0; i < frames.size(); i++) {
        auto it = changed.find(int(i));
        if (it != changed.end() && it->second.w == frames[i].w && it->second.h == frames[i].h) {
            round.push_back(it->second);
            for (uint32_t& c : round.back().rgba) c = wide(narrow(c));
            places.push_back(frames[i]);
            continue;
        }
        for (size_t p = 0; p < size_t(frames[i].w) * frames[i].h; p++) {
            uint32_t v = pixel(file, frames[i].at, p, bits);
            if (v < used.size()) used[v] = true;
        }
    }
    if (round.empty()) return out;
    // With the others' colours filling the palette, all of them share it anew.
    constexpr int ENOUGH = 24;
    if (bits == 8 && round.size() < frames.size() && int(most) - std::count(used.begin(), used.end(), true) < ENOUGH) {
        round = read_pictures(file);
        for (const auto& [i, p] : changed) {
            if (i >= 0 && size_t(i) < round.size() && p.w == round[i].w && p.h == round[i].h) round[i] = p;
        }
        for (Picture& p : round) {
            for (uint32_t& c : p.rgba) c = wide(narrow(c));
        }
        places = frames;
        used.assign(palette.size(), false);
    }
    for (const Picture& p : round) pictures.push_back(&p);
    std::vector<Bytes> pixels = place_colours(palette, used, most, pictures);
    for (size_t i = 0; i < pixels.size(); i++) put_pixels(out, places[i].at, pixels[i], bits);
    out.resize(at + 2 * palette.size());
    for (size_t i = 0; i < palette.size(); i++) put16(out, at + 2 * i, narrow(palette[i]));
    out[0x1A] = uint8_t(palette.size());
    return out;
}

mp3::Picture mp3::read_texture(View model, int number) {
    Texture t{};
    if (!find_texture(model, number, t)) return {};
    Picture p(t.w, t.h);
    for (size_t i = 0; i < p.rgba.size(); i++) {
        p.rgba[i] = get32(model, t.bits == 32 ? t.at + 4 * i : t.palette.at + 4 + 4 * pixel(model, t.at, i, t.bits));
    }
    return p;
}

std::vector<uint8_t> mp3::with_texture(View model, int number, const Picture& p) {
    Bytes out(model.begin(), model.end());
    Texture t{};
    if (!find_texture(model, number, t) || p.w != t.w || p.h != t.h) return out;
    if (t.bits == 32) {
        for (size_t i = 0; i < p.rgba.size(); i++) put32(out, t.at + 4 * i, p.rgba[i]);
        return out;
    }
    // As many colours as it has room for already, so that the palette's bytes and the file's stay as many.
    size_t room = (t.palette.size - 4) / 4;
    std::vector<uint32_t> palette;
    std::vector<Bytes> pixels = place_colours(palette, {}, std::min<size_t>(room, t.bits == 8 ? 256 : 16), {&p});
    put_pixels(out, t.at, pixels[0], t.bits);
    palette.resize(room, 0);
    for (size_t i = 0; i < room; i++) put32(out, t.palette.at + 4 + 4 * i, palette[i]);
    return out;
}

std::string_view mp3::name_ending(View model, std::string_view ending) {
    for (Chunk c : chunks(model, "STRG")) {
        size_t count = get16(model, c.at), at = c.at + 2 + count;
        for (size_t i = 0; i < count; i++) {
            size_t length = model[c.at + 2 + i];
            if (at + length > model.size()) break;
            std::string_view name(reinterpret_cast<const char*>(&model[at]), length);
            if (name.ends_with(ending)) return name;
            at += length;
        }
    }
    return {};
}

std::vector<uint8_t> mp3::with_name(View model, std::string_view name, std::string_view to) {
    Bytes out(model.begin(), model.end());
    std::string_view found = name_ending(model, name);
    if (found.size() == to.size() && found == name) {
        std::memcpy(&out[reinterpret_cast<const uint8_t*>(found.data()) - model.data()], to.data(), to.size());
    }
    return out;
}
