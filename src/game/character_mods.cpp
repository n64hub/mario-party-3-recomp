// Character mods: characters other people made for Mario Party 3, which a player puts into the character_mods folder
// beside the saves, one folder each. None comes with this program. The game's text with the slips in it put right
// (text_fixes.h) is given to the game here too, whatever the options, and so is what a program this one is part of has
// of its own for the characters (More).
//
// Such a folder (tools/mods/character_pack.py makes one from a pack, and its header says how) has:
// - character.json: its name and plays_as, the character (0 Mario to 7 Daisy) it is a skin of, and a description if it has
//   one, the character select's: one line of up to 26 letters.
// - files/DIR/FILE: files of the game's main file system, uncompressed, which it gives in place of the game's.
// - text/LANGUAGE/GROUP: groups of the game's text, uncompressed, the same way.
// - base.bin and rom.bin: changes to the game's own file, records of a big-endian offset and length and then the bytes:
//   base.bin the pack's base patch's, the same for each of its characters, rom.bin the character's own.
// - text/LANGUAGE/GROUP.changed: which strings of the group are the character's, big-endian u16s.
// - faces/DIR/FILE/FRAME: its face in a sheet of every character's faces, RGBA5551, and .../sheet, the game's own sheet.
//
// Every folder is read when the game starts (mp3_mods_boot) and ready from its second frame (mp3_character_mods::frame),
// and none plays until a player picks it: on the character select, Z changes the character under the cursor to its next
// skin (patches/skins.c), after the colours it has (Looks). skin_of has the one each character wears, -1 for the game's
// own. Changing it:
// - puts the game's file and main's memory back as they were, then writes the changes of the skins worn. An overlay's
//   data and a voice are read from there when they are needed, so they follow;
// - gives the files, text groups and face sheets of the skins worn. Each is at a place of its own past the game's file's
//   end (MOD_DATA on), which the patch's DataInfoRead and func_80036448_main tell the game, and its DecodeData copies
//   from here. A group or a sheet that two skins change is put together from both.
//
// The skins worn are kept in character_skins.txt beside the saves, so that a saved match goes on with them. A new match's
// character select starts with every character as the game has it.
//
// An online match has the game's own characters. A skin can't be on one PC alone: its files have sizes of their own,
// which move what the game loads after them, and the PCs' memory has to be the same.
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "recomp.h"
#include "librecomp/game.hpp"
#include "librecomp/config.hpp"
#include "../../lib/mario-party-engine/src/rewind_keep.h"
#include "character_mods.h"
#include "rom_files.h"
#include "select_labels.h"
#include "text_fixes.h"
#ifndef __EMSCRIPTEN__
#include "../../lib/mario-party-engine/src/netplay/engine_native.h"
#endif

namespace {
    constexpr uint32_t MOD_DATA = 0x10000000; // patches/character_mods.c's
    constexpr uint32_t MAIN_ROM = 0x1060, MAIN_ROM_END = 0xA96F0, MAIN_VRAM = 0x80000460;
    constexpr uint32_t ROM_SIZE = 0x02000000;
    constexpr uint32_t TEXT[] = {0x1209850, 0x121CAA0, 0x12355C0, 0x124D440, 0x1261F90, 0x12765F0};

    struct Piece {
        uint32_t place;
        std::vector<uint8_t> data;
    };

    using mp3_character_mods::Records;

    struct TextGroup {
        std::vector<uint8_t> data;
        std::vector<uint16_t> changed;
    };

    struct Faces {
        std::vector<uint8_t> sheet;
        std::map<uint32_t, std::vector<uint8_t>> frames;
    };

    struct Skin {
        std::string id; // its folder
        std::string name;
        std::string description;
        int chr;
        Records records;
        std::map<uint32_t, uint32_t> files; // dir << 16 | file -> place
        std::map<uint64_t, TextGroup> text; // text's place << 32 | group
        std::map<uint32_t, Faces> faces; // dir << 16 | file
    };

#ifdef __EMSCRIPTEN__
    constexpr bool OFFERED = false; // the page has no folder to install any to
#else
    constexpr bool OFFERED = true;
#endif
    bool active = false; // from the second frame to the next boot, but in an online match
    int frames = 0; // since the boot
    std::vector<Piece> pieces; // by place
    std::vector<Skin> skins;
    Records base; // the packs' base patch's changes
    Records base_original; // the game's own bytes under them
    int skin_of[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    uint32_t label_place = 0; // the label the character select is reading in place of a picture, 0 for none
    mp3_character_mods::Looks looks{}; // a program's own, none without one
    mp3_character_mods::More more{}; // the same
    Records original; // the game's own bytes, where the skins worn have written
    // What the skins worn give together, and the places already made of them, by what they were made from.
    std::map<uint32_t, uint32_t> files;
    std::map<uint64_t, uint32_t> text;
    std::map<std::string, uint32_t> made;
    bool started = false; // the folders are read

    std::vector<uint8_t> read_all(const std::filesystem::path& path) {
        std::ifstream f(path, std::ios::binary);
        return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }

    uint32_t be32(const uint8_t* p) {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
    }

    // What follows a name in character.json, up to the value's end. Its letters past ASCII are left out, as the game's text
    // has none of them.
    std::string json_value(const std::string& json, const std::string& name) {
        size_t at = json.find('"' + name + '"');
        if (at == std::string::npos || (at = json.find(':', at)) == std::string::npos) return "";
        at = json.find_first_not_of(" \t\r\n", at + 1);
        if (at == std::string::npos) return "";
        const bool quoted = json[at] == '"';
        size_t end = quoted ? json.find('"', ++at) : json.find_first_of(",}\r\n", at);
        std::string value = json.substr(at, end == std::string::npos ? end : end - at);
        std::erase_if(value, [](char c) { return c < ' ' || c > '~' || c == '\\'; });
        return value;
    }

    uint32_t add_piece(std::vector<uint8_t>&& data) {
        uint32_t place = pieces.empty() ? MOD_DATA
                                        : (pieces.back().place + uint32_t(pieces.back().data.size()) + 0xF) & ~0xFu;
        pieces.push_back({place, std::move(data)});
        return place;
    }

    const Piece* piece_at(uint32_t place) {
        size_t lo = 0, hi = pieces.size();
        while (lo < hi) { // the last piece at or before place
            size_t mid = (lo + hi) / 2;
            if (pieces[mid].place <= place) lo = mid + 1; else hi = mid;
        }
        if (lo == 0) return nullptr;
        const Piece& p = pieces[lo - 1];
        return place < p.place + p.data.size() + 1 ? &p : nullptr;
    }

    // Folders named by a number, and the numbers.
    std::vector<std::pair<uint32_t, std::filesystem::path>> numbered(const std::filesystem::path& folder) {
        std::vector<std::pair<uint32_t, std::filesystem::path>> out;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
            // The name as the system has it: string() throws for one its code page has no letters for.
            const std::filesystem::path name = entry.path().filename();
            uint32_t number = 0;
            bool digits = !name.empty() && name.native().size() <= 9;
            for (auto c : name.native()) {
                digits = digits && c >= '0' && c <= '9';
                number = digits ? number * 10 + uint32_t(c - '0') : 0;
            }
            if (digits) {
                out.emplace_back(number, entry.path());
            }
        }
        return out;
    }

    Records read_records(const std::filesystem::path& path) {
        Records out;
        std::vector<uint8_t> edits = read_all(path);
        size_t size = recomp::get_rom().size();
        for (size_t at = 0; at + 8 <= edits.size();) {
            uint32_t offset = be32(&edits[at]), length = be32(&edits[at + 4]);
            at += 8;
            if (at + uint64_t(length) > edits.size() || uint64_t(offset) + length > std::min<uint64_t>(size, ROM_SIZE)) {
                break;
            }
            out.emplace_back(offset, std::vector<uint8_t>(edits.begin() + at, edits.begin() + at + length));
            at += length;
        }
        return out;
    }

    // Writes changes into the game's file as the runtime holds it, which every read is from, and into main's memory.
    // What was there goes to kept, when there is one. Without rdram, the file only.
    void write_records(uint8_t* rdram, const Records& records, Records* kept) {
        std::span<const uint8_t> game = recomp::get_rom();
        uint8_t* rom = const_cast<uint8_t*>(game.data());
        for (const auto& [offset, data] : records) {
            if (kept) {
                kept->emplace_back(offset, std::vector<uint8_t>(rom + offset, rom + offset + data.size()));
            }
            std::memcpy(rom + offset, data.data(), data.size());
            for (uint32_t i = 0; rdram && i < data.size(); i++) {
                uint32_t o = offset + i;
                if (o >= MAIN_ROM && o < MAIN_ROM_END) {
                    MEM_B(0, (gpr)(int32_t)(MAIN_VRAM + o - MAIN_ROM)) = data[i];
                }
            }
        }
    }

    // The game's own bytes back where changes were written, the last written first.
    void undo(uint8_t* rdram, Records& kept) {
        std::reverse(kept.begin(), kept.end());
        write_records(rdram, kept, nullptr);
        kept.clear();
    }

    void load(const std::filesystem::path& folder) {
        std::vector<uint8_t> bytes = read_all(folder / "character.json");
        const std::string json(bytes.begin(), bytes.end()), plays_as = json_value(json, "plays_as");
        if (plays_as.size() != 1 || plays_as[0] < '0' || plays_as[0] > '7') return;
        std::u8string id = folder.filename().u8string();
        Skin skin{std::string(id.begin(), id.end()), json_value(json, "name"), json_value(json, "description"),
            plays_as[0] - '0'};
        if (skin.name.empty()) return;
        skin.records = read_records(folder / "rom.bin");
        for (const auto& [dir, dir_path] : numbered(folder / "files")) {
            for (const auto& [file, path] : numbered(dir_path)) {
                skin.files[(dir << 16) | file] = add_piece(read_all(path));
            }
        }
        for (const auto& [language, language_path] : numbered(folder / "text")) {
            if (language >= std::size(TEXT)) continue;
            for (const auto& [group, path] : numbered(language_path)) {
                TextGroup& t = skin.text[(uint64_t(TEXT[language]) << 32) | group];
                t.data = read_all(path);
                std::filesystem::path changed_path = path;
                changed_path += ".changed";
                std::vector<uint8_t> changed = read_all(changed_path);
                for (size_t i = 0; i + 1 < changed.size(); i += 2) {
                    t.changed.push_back(uint16_t(changed[i] << 8 | changed[i + 1]));
                }
            }
        }
        for (const auto& [dir, dir_path] : numbered(folder / "faces")) {
            for (const auto& [file, path] : numbered(dir_path)) {
                Faces& f = skin.faces[(dir << 16) | file];
                f.sheet = read_all(path / "sheet");
                for (const auto& [frame, frame_path] : numbered(path)) {
                    f.frames[frame] = read_all(frame_path);
                }
            }
        }
        skins.push_back(std::move(skin));
    }

    void put32(std::vector<uint8_t>& to, uint32_t v) {
        for (int shift = 24; shift >= 0; shift -= 8) to.push_back(uint8_t(v >> shift));
    }

    // A text group with each skin's own strings: a count, the strings' places, the strings.
    std::vector<uint8_t> join_text(const std::vector<const TextGroup*>& groups) {
        const std::vector<uint8_t>& first = groups[0]->data;
        uint32_t count = first.size() < 4 ? 0 : be32(&first[0]);
        std::vector<const TextGroup*> owner(count, groups[0]);
        for (const TextGroup* g : groups) {
            if (g->data.size() < 4 + 4 * size_t(count) || be32(&g->data[0]) != count) return first;
            for (uint16_t i : g->changed) {
                if (i < count) owner[i] = g;
            }
        }
        std::vector<uint8_t> out, body;
        put32(out, count);
        for (uint32_t i = 0; i < count; i++) {
            const std::vector<uint8_t>& d = owner[i]->data;
            uint32_t from = be32(&d[4 + 4 * i]), to = i + 1 < count ? be32(&d[8 + 4 * i]) : uint32_t(d.size());
            put32(out, 4 + 4 * count + uint32_t(body.size()));
            if (from <= to && to <= d.size()) body.insert(body.end(), d.begin() + from, d.begin() + to);
            while (body.size() % 2) body.push_back(0);
        }
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }

    // A sheet of faces with the skins' own. Its pictures are bytes that pick from one palette of up to 256 colours, so
    // the new faces use the places that the faces they replace leave free, the commonest colours first, and what doesn't
    // fit becomes the nearest colour there is.
    std::vector<uint8_t> join_faces(const std::vector<const Faces*>& all) {
        std::vector<uint8_t> out = all[0]->sheet;
        auto be16 = [&](size_t at) { return uint16_t(out[at] << 8 | out[at + 1]); };
        if (out.size() < 0x20 || out[0x19] != 8) return out;
        uint32_t frames_end = be32(&out[4]), palette = be32(&out[12]);
        if (frames_end < 0x20 || frames_end > out.size() || palette + uint64_t(2) > out.size()) return out;
        uint32_t frames = (frames_end - 0x20) / 12;
        std::vector<uint16_t> colours;
        for (size_t at = palette; at + 1 < out.size() && colours.size() < 256; at += 2) colours.push_back(be16(at));
        std::map<uint32_t, const std::vector<uint8_t>*> faces;
        for (const Faces* f : all) {
            for (const auto& [frame, pixels] : f->frames) faces[frame] = &pixels;
        }
        struct Frame { uint32_t at; uint32_t size; };
        auto frame_at = [&](uint32_t i) {
            size_t e = 0x20 + 12 * size_t(i);
            return Frame{be32(&out[e]), uint32_t(be16(e + 4)) * be16(e + 6)};
        };
        std::vector<bool> used(colours.size(), false);
        used[0] = true; // what the game draws as nothing
        std::map<uint16_t, uint32_t> wanted;
        for (uint32_t i = 0; i < frames; i++) {
            Frame f = frame_at(i);
            if (uint64_t(f.at) + f.size > out.size()) return out;
            auto face = faces.find(i);
            if (face == faces.end() || face->second->size() != f.size * 2) {
                faces.erase(i);
                for (uint32_t p = 0; p < f.size; p++) {
                    if (out[f.at + p] < used.size()) used[out[f.at + p]] = true;
                }
            } else {
                for (uint32_t p = 0; p < f.size; p++) {
                    wanted[uint16_t((*face->second)[2 * p] << 8 | (*face->second)[2 * p + 1])]++;
                }
            }
        }
        std::map<uint16_t, uint8_t> place;
        for (size_t i = 0; i < colours.size(); i++) {
            if (used[i]) place.emplace(colours[i], uint8_t(i));
        }
        std::vector<std::pair<uint32_t, uint16_t>> order;
        for (const auto& [c, n] : wanted) {
            if (!place.count(c)) order.emplace_back(n, c);
        }
        std::sort(order.rbegin(), order.rend());
        size_t next = 0;
        for (const auto& [n, c] : order) {
            while (next < used.size() && used[next]) next++;
            if (next == used.size()) break;
            used[next] = true;
            colours[next] = c;
            place[c] = uint8_t(next);
            out[palette + 2 * next] = uint8_t(c >> 8);
            out[palette + 2 * next + 1] = uint8_t(c);
        }
        for (const auto& [n, c] : order) {
            if (place.count(c)) continue;
            int best = 1 << 30;
            for (size_t i = 0; i < colours.size(); i++) {
                if (!used[i] || ((colours[i] ^ c) & 1)) continue;
                int r = (colours[i] >> 11) - (c >> 11), g = ((colours[i] >> 6) & 31) - ((c >> 6) & 31),
                    b = ((colours[i] >> 1) & 31) - ((c >> 1) & 31), d = 2 * r * r + 4 * g * g + b * b;
                if (d < best) {
                    best = d;
                    place[c] = uint8_t(i);
                }
            }
        }
        for (const auto& [i, pixels] : faces) {
            if (i >= frames) continue;
            Frame f = frame_at(i);
            for (uint32_t p = 0; p < f.size; p++) {
                out[f.at + p] = place[uint16_t((*pixels)[2 * p] << 8 | (*pixels)[2 * p + 1])];
            }
        }
        return out;
    }

    // Has the game play the skins worn.
    void wear(uint8_t* rdram) {
        undo(rdram, original);
        files.clear();
        text.clear();
        std::map<uint64_t, std::vector<const TextGroup*>> groups;
        std::map<uint32_t, std::vector<const Faces*>> sheets;
        std::map<uint64_t, std::string> group_key;
        std::map<uint32_t, std::string> sheet_key;
        for (int s : skin_of) {
            if (s < 0) continue;
            const Skin& skin = skins[s];
            write_records(rdram, skin.records, &original);
            files.insert(skin.files.begin(), skin.files.end());
            for (const auto& [key, t] : skin.text) {
                groups[key].push_back(&t);
                group_key[key] += "," + std::to_string(s);
            }
            for (const auto& [key, f] : skin.faces) {
                sheets[key].push_back(&f);
                sheet_key[key] += "," + std::to_string(s);
            }
        }
        for (const auto& [key, all] : groups) {
            auto [it, isnew] = made.try_emplace("text " + std::to_string(key) + group_key[key], 0);
            if (isnew) it->second = add_piece(join_text(all));
            text[key] = it->second;
        }
        for (const auto& [key, all] : sheets) {
            auto [it, isnew] = made.try_emplace("faces " + std::to_string(key) + sheet_key[key], 0);
            if (isnew) it->second = add_piece(join_faces(all));
            files[key] = it->second;
        }
    }

    std::filesystem::path worn_path() {
        return recomp::get_config_path() / "character_skins.txt";
    }

    // The place of a group of text with the game's slips in it put right (text_fixes.h), from the one at place, 0 for the
    // game's own. The same place when it has none.
    uint32_t fixed_text(mp3_text_fixes::Group which, uint32_t place) {
        static const std::vector<mp3_text_fixes::Group> groups = mp3_text_fixes::groups();
        if (std::find(groups.begin(), groups.end(), which) == groups.end()) return place;
        auto [it, isnew] = made.try_emplace("fixed " + std::to_string(which.strings) + "/" + std::to_string(which.group) +
            " " + std::to_string(place), place);
        if (isnew) {
            const Piece* p = place == 0 ? nullptr : piece_at(place);
            std::vector<uint8_t> data = mp3_text_fixes::apply(which,
                p ? p->data : mp3::read_text(recomp::get_rom(), which.strings, which.group));
            if (!data.empty()) it->second = add_piece(std::move(data));
        }
        return it->second;
    }

    void save_worn() {
        std::ofstream f(worn_path());
        for (int s : skin_of) {
            if (s >= 0) f << skins[s].id << "\n";
        }
        if (more.save) more.save(f);
    }

    void load_worn() {
        std::ifstream f(worn_path());
        for (std::string id; std::getline(f, id);) {
            if (more.load && more.load(id)) continue;
            for (size_t s = 0; s < skins.size(); s++) {
                if (skins[s].id == id) skin_of[skins[s].chr] = int(s);
            }
        }
    }

    // The skins worn go back with a rewind and a loaded state (the engine's rewind_keep.h). The game's memory comes back
    // by itself, main's with the changes the skins had made then, so only what is outside it is made again: the game's
    // file, the files and text given, and character_skins.txt, as the game's own save goes back.
    class KeptSkins final : public mp_rewind::Kept {
    public:
        std::shared_ptr<const void> copy() const override {
            if (last == nullptr || *last != now()) last = std::make_shared<const Worn>(now());
            return last;
        }

        void put_back(const void* copy) override {
            const Worn& then = *static_cast<const Worn*>(copy);
            if (then == now()) return;
            active = then.active;
            frames = then.frames;
            std::copy(then.skins.begin(), then.skins.end(), skin_of);
            wear(nullptr);
            if (active) save_worn();
        }

    private:
        struct Worn {
            bool active;
            int frames;
            std::array<int, 8> skins;
            bool operator==(const Worn&) const = default;
        };
        static Worn now() {
            return {active, frames, std::to_array(skin_of)};
        }
        mutable std::shared_ptr<const Worn> last;
    };
    KeptSkins kept_skins;

    // The character's outfits and colours to choose from beside its usual ones. One in a skin wears no outfit over it.
    int outfits(int chr) {
        return looks.outfits && skin_of[chr] < 0 ? looks.outfits(chr) : 0;
    }
    int colours(int chr) {
        return looks.colours ? looks.colours(chr) : 0;
    }

    // text into the game's memory at to, at most room bytes with the zero that ends it.
    void put_text(uint8_t* rdram, gpr to, const std::string& s, size_t room) {
        size_t n = std::min(s.size(), room - 1);
        for (size_t i = 0; i < n; i++) MEM_B(i, to) = s[i];
        MEM_B(n, to) = 0;
    }

}

// us.toml's hook in DataInit, which the game calls once a boot: the program's copy of the game's file and main's data as
// the game has them (a program that takes the game back to its boot for an online match still has the last boot's
// changes in them), then the character mods read from their folders, once a program.
extern "C" void mp3_mods_boot(uint8_t* rdram) {
    if (more.undo) more.undo(rdram);
    undo(rdram, original);
    undo(rdram, base_original);
    files.clear();
    text.clear();
    std::fill(std::begin(skin_of), std::end(skin_of), -1);
    if (more.reset) more.reset();
    label_place = 0;
    active = false;
    frames = 0;
    // Before any other piece, so that they have the same places on every PC of an online match: the game keeps the places in
    // its memory, which has to be the same on all of them.
    for (const mp3_text_fixes::Group& which : mp3_text_fixes::groups()) fixed_text(which, 0);
    if (started || !OFFERED) return;
    started = true;
    std::vector<std::filesystem::path> folders;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(recomp::get_config_path() / "character_mods", ec)) {
        if (entry.is_directory(ec)) folders.push_back(entry.path());
    }
    std::sort(folders.begin(), folders.end()); // the order Z goes through them
    for (const std::filesystem::path& folder : folders) {
        if (base.empty()) base = read_records(folder / "base.bin"); // the same for each character of a pack
        load(folder);
    }
}

// The first flush connects a match, if there is one, so the frame after it is the first that can tell. In a match
// nothing of the game's changes: the players' packs aren't compared, and every copy's memory has to be the same.
void mp3_character_mods::frame(uint8_t* rdram) {
    if (frames > 1 || ++frames < 2) return;
#ifndef __EMSCRIPTEN__
    if (mp_netplay::session() != nullptr) return;
#endif
    if (!OFFERED) return;
    active = true;
    if (more.undo) more.undo(rdram); // still there after a rewind to before this frame
    undo(rdram, original);
    undo(rdram, base_original);
    write_records(rdram, base, &base_original); // none of it shows by itself
    load_worn();
    wear(rdram);
}

void mp3_character_mods::set_looks(const Looks& given) {
    looks = given;
}

void mp3_character_mods::set_more(const More& given) {
    more = given;
}

bool mp3_character_mods::on() {
    return active;
}

uint32_t mp3_character_mods::give(std::vector<uint8_t>&& data) {
    return add_piece(std::move(data));
}

const std::vector<uint8_t>* mp3_character_mods::given(uint32_t place) {
    const Piece* p = piece_at(place);
    return p ? &p->data : nullptr;
}

void mp3_character_mods::show(uint32_t place) {
    label_place = place;
}

void mp3_character_mods::write(uint8_t* rdram, const Records& records, Records& kept) {
    write_records(rdram, records, &kept);
}

void mp3_character_mods::write_back(uint8_t* rdram, Records& kept) {
    undo(rdram, kept);
}

void mp3_character_mods::take_off(uint8_t* rdram, uint32_t chrs) {
    for (int chr = 0; chr < 8; chr++) {
        if (chrs & (1u << chr)) skin_of[chr] = -1;
    }
    wear(rdram);
    save_worn();
}

void mp3_character_mods::save() {
    save_worn();
}

// Whether there is anything to choose on the character select, for us.toml's hooks and patches/skins.c.
extern "C" int mp3_skins_on() {
    if (active || (looks.more && looks.more())) return 1;
    for (int chr = 0; chr < 8; chr++) {
        if (outfits(chr) > 0 || colours(chr) > 0) return 1;
    }
    return 0;
}

// s32 mp3_looks(s32 chr, s32 colours): how many outfits the character has beside its usual one, or colours and skins.
extern "C" void mp3_looks(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    int chr = int(ctx->r4) & 7;
    if (ctx->r5 == 0) {
        ctx->r2 = outfits(chr);
        return;
    }
    ctx->r2 = colours(chr) +
        (active ? int(std::count_if(skins.begin(), skins.end(), [&](const Skin& s) { return s.chr == chr; })) : 0);
}

// s32 mp3_outfit_step(s32 chr, s32 step): the character's next outfit (step 1) or the one before (-1), after the last its
// usual one; 1 when it changed.
extern "C" void mp3_outfit_step(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    int chr = int(ctx->r4) & 7, step = int(ctx->r5) < 0 ? -1 : 1, count = outfits(chr) + 1;
    ctx->r2 = count > 1;
    if (count > 1) looks.wear(chr, (looks.outfit(chr) + count + step) % count);
}

// s32 mp3_color_step(s32 chr): the character's next colour, after the last of them its skins, and then its usual one; 1
// when it changed.
extern "C" void mp3_color_step(uint8_t* rdram, recomp_context* ctx) {
    int chr = int(ctx->r4) & 7, count = colours(chr);
    std::vector<std::pair<int, int>> choices; // colour, skin
    for (int c = 0; c <= count; c++) choices.emplace_back(c, -1);
    for (size_t s = 0; active && s < skins.size(); s++) {
        if (skins[s].chr == chr) choices.emplace_back(0, int(s));
    }
    ctx->r2 = choices.size() > 1;
    if (choices.size() < 2) return;
    const int before = skin_of[chr];
    size_t at = std::find(choices.begin(), choices.end(), std::pair(before < 0 && count ? looks.colour(chr) : 0, before)) -
        choices.begin();
    const auto [colour, skin] = choices[(at + 1) % choices.size()];
    if (count) looks.paint(chr, colour);
    if (skin == before) return;
    skin_of[chr] = skin;
    wear(rdram);
    save_worn();
}

// s32 mp3_label(s32 kind, s32 chr): the next picture the game reads is one of the character select's labels, until this is
// told -1. 0 is the arrow with L, 1 with R, 2 the Z button, 3 the character's outfit, 4 only that outfit's name, and 5
// online play's badge on the mode select (patches/online_grid.c), `chr` its picture of eight. Gives how wide it is in its
// own pixels, 0 when there is none.
extern "C" void mp3_label(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    static std::map<std::string, std::pair<uint32_t, int>> labels; // place and width
    const int kind = int(ctx->r4), chr = int(ctx->r5) & 7;
    label_place = 0;
    ctx->r2 = 0;
    enum { ARROW_L, ARROW_R, Z, OUTFIT, OUTFIT_NAME, NEW_BADGE, KINDS };
    const bool own = kind == OUTFIT || kind == OUTFIT_NAME;
    if (kind < 0 || kind >= KINDS || (own && outfits(chr) <= 0)) return;
    const std::string name = own ? looks.outfit_name(chr, looks.outfit(chr)) : kind == NEW_BADGE ? std::to_string(chr) : "";
    auto [it, isnew] = labels.try_emplace(std::to_string(kind) + " " + name);
    if (isnew) {
        std::span<const uint8_t> rom = recomp::get_rom();
        mp3::Label l;
        switch (kind) {
            case ARROW_L: case ARROW_R: l = mp3::arrow_label(rom, kind == ARROW_R); break;
            case Z: l = mp3::button_label(rom, mp3::Button::Z); break;
            case NEW_BADGE: l = mp3::new_badge(rom, chr); break;
            default: l = mp3::words_label(rom, kind == OUTFIT ? "Outfit: " : "", name); break;
        }
        if (!l.file.empty()) it->second = {add_piece(std::move(l.file)), l.width};
    }
    label_place = it->second.first;
    ctx->r2 = it->second.second;
}

// void mp3_skins_reset(void): every character as the game has it, for a new match's character select.
extern "C" void mp3_skins_reset(uint8_t* rdram, recomp_context* ctx) {
    (void)ctx;
    if (!active) return;
    std::fill(std::begin(skin_of), std::end(skin_of), -1);
    if (more.reset) more.reset();
    wear(rdram);
    save_worn();
}

// s32 mp3_skin_name(s32 chr, char* name, char* description): whether the character wears a skin, and that one's name (24
// bytes) and description (80).
extern "C" void mp3_skin_name(uint8_t* rdram, recomp_context* ctx) {
    int chr = int(ctx->r4) & 7, s = skin_of[chr];
    gpr description = ctx->r6;
    const Skin* k = s < 0 ? nullptr : &skins[s];
    ctx->r2 = active && k;
    if (!ctx->r2) return;
    if (ctx->r5) put_text(rdram, ctx->r5, k->name, 24);
    if (description) put_text(rdram, description, k->description, 80);
}

// u32 mp3_mod_file(u32 dir, u32 file): the place of a file a mod gives, 0 for the game's own.
extern "C" void mp3_mod_file(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    uint32_t dir = uint32_t(ctx->r4), file = uint32_t(ctx->r5) & 0xFFFF;
    auto it = files.find(dir << 16 | file);
    uint32_t place = 0;
    if (label_place != 0) {
        place = label_place;
    } else if (it != files.end()) {
        place = it->second;
    } else if (active && more.file) {
        place = more.file(dir, file);
    }
    ctx->r2 = (gpr)(int32_t)place;
}

// u32 mp3_mod_text(u32 strings, u32 group): the same for a group of text, by its language's place.
extern "C" void mp3_mod_text(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    uint32_t strings = uint32_t(ctx->r4), group = uint32_t(ctx->r5);
    auto it = text.find((uint64_t(strings) << 32) | group);
    uint32_t place = it == text.end() ? 0 : it->second;
    if (active && more.text) place = more.text(strings, group, place);
    ctx->r2 = (gpr)(int32_t)fixed_text({strings, group}, place);
}

// s32 mp3_mod_size(u32 place): how big the file or group at place is.
extern "C" void mp3_mod_size(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    const Piece* p = piece_at(uint32_t(ctx->r4));
    ctx->r2 = p ? (gpr)(int32_t)(p->data.size() - (uint32_t(ctx->r4) - p->place)) : 0;
}

// void mp3_mod_copy(u32 place, void* dest, s32 len): copy len bytes from place, past its end zeros (the game reads a
// file rounded up to an even size).
extern "C" void mp3_mod_copy(uint8_t* rdram, recomp_context* ctx) {
    uint32_t place = uint32_t(ctx->r4);
    gpr dest = ctx->r5;
    int32_t len = int32_t(ctx->r6);
    const Piece* p = piece_at(place);
    for (int32_t i = 0; i < len; i++) {
        size_t at = place - (p ? p->place : 0) + size_t(i);
        MEM_B(i, dest) = (p && at < p->data.size()) ? p->data[at] : 0;
    }
}
