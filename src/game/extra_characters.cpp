#include <algorithm>
#include <cctype>
#include <map>
#include <string>

#include "extra_characters.h"
#include "models.h"
#include "pictures.h"
#include "retarget.h"
#include "rom_files.h"

// What shows a character, in the game's main file system (dir/file):
// - its own directory (OWN): files 0-159 its movements, 160-162 its model in high, medium and low detail, 163-171 the
//   pictures of its face, which the game puts on the model by the name of the texture there.
// - movements of single minigames and scenes, in three directories all characters share (SHARED_MOVES).
// - pictures and textures of its head and its name (PICTURES), one file a character, by its number, or one sheet.
//
// An extra character has a model and a few movements. The others are those of the game's players made over for its build
// (retarget.h). The rest of what it lacks is made too: a hand to carry things with, shut eyes, a picture of it (models.h).

namespace {
    using Bytes = std::vector<uint8_t>;
    using Rom = std::span<const uint8_t>;
    using mp3::Box;
    using mp3::Build;
    using mp3::Dye;
    using mp3::Joint;
    using mp3::Picture;

    constexpr int CHARACTERS = 8;
    constexpr uint32_t OWN[CHARACTERS] = {2, 3, 7, 4, 5, 6, 8, 9};
    constexpr uint32_t MODEL_HIGH = 160, MODEL_LOW = 162, FACE_FIRST = 163, FACES = 171;

    const Build HUMAN = {0, 12, {3, 4}, {1, 2}, {9, 10, 11}, {6, 7, 8}, 5};
    const Build WARIO = {0, 12, {1, 2}, {4, 5}, {6, 7, 8}, {9, 10, 11}, 3};
    // The build of a character that an extra one can play as (PLAYS_AS).
    const Build& build_of(int chr) {
        return chr == 4 ? WARIO : HUMAN;
    }

    struct Moves {
        int chr;
        uint32_t dir, first, last;
    };
    const Moves SHARED_MOVES[] = {
        {0, 15, 11, 17}, {0, 29, 59, 67}, {0, 29, 125, 125},
        {1, 15, 18, 19}, {1, 22, 67, 67}, {1, 29, 68, 78}, {1, 29, 126, 126},
        {4, 15, 22, 23}, {4, 22, 70, 70}, {4, 29, 97, 106}, {4, 29, 129, 129},
        {6, 22, 72, 72}, {6, 29, 116, 119},
    };

    struct Place {
        uint32_t dir, file;
        int number = 0; // of the picture or the texture
    };

    struct Character {
        const char* name;
        const char* description;
        Place model;
        // What its model needs to be a player's: joints with nothing to see of them, and where on which joint the one it
        // carries things on is, if it hasn't that. The numbers are its own file's; its build's are those after this.
        std::vector<int> hidden;
        int hand;
        std::array<float, 3> hook;
        Build build;
        Dye dye;
        // Pictures of it, none (directory 0) for one made from the model: its face with its eyes shut, its head and all of
        // it, cut out.
        Place shut, head, whole;
        float size = 1; // times its own, for one much bigger than the players
    };
    constexpr Place NONE = {0, 0};
    // Toad's face with open and shut eyes, and as he talks.
    constexpr uint32_t FACES_DIR = 10, BLINKS = 42, TALKS = 43;
    const Build TOAD = {0, 6, {1}, {4}, {3}, {5}, 2, true, false};
    const Build BABY_BOWSER = {0, 6, {1, 2}, {4, 5}, {7}, {8}, 3, true, true};
    const Build GAME_GUY = {0, 3, {7}, {11}, {1}, {2}, 10, true, true};
    constexpr const char* BABY_BOWSER_IS = "Little rascal!";
    const Character CHARACTER[mp3_extra::Count] = {
        {"Toad", "Always up for a party!", {10, 0}, {}, -1, {}, TOAD, {}, {FACES_DIR, BLINKS, 1}, {19, 296}, {53, 3}},
        {"Battle T", "Ready for a battle!", {10, 40}, {}, -1, {}, TOAD, {}, {FACES_DIR, BLINKS, 1}, NONE, NONE},
        {"Baby Bowser", BABY_BOWSER_IS, {10, 238}, {}, 2, {-20, 0, 0}, BABY_BOWSER, {}, {10, 256}, {19, 305}, {53, 6}},
        {"Baby Bowser", BABY_BOWSER_IS, {10, 238}, {}, 2, {-20, 0, 0}, BABY_BOWSER, {70, 175, 0}, {10, 256},
            {19, 305}, {53, 6}},
        {"Baby Bowser", BABY_BOWSER_IS, {10, 238}, {}, 2, {-20, 0, 0}, BABY_BOWSER, {70, 175, 220}, {10, 256},
            {19, 305}, {53, 6}},
        {"Game Guy", "Bets on it all.\nHe can't resist a gamble!", {10, 283}, {8, 9, 11, 12}, 7, {-75, 0, 0},
            GAME_GUY, {}, NONE, NONE, NONE, 0.63f},
    };

    enum class How {
        Head, // the head alone, on nothing
        Black, // the head on black
        Badge, // the head on the colour that is around the one there
        Whole, // all of it, on nothing
        Ring, // the head in front of a red ring
        Name, // the name, on nothing
        Start, // the name over the word START
    };
    // Pictures of a character's head or its name. `each` is how far the next character's is: files, or in a sheet pictures.
    struct Head {
        uint32_t dir, file;
        bool texture;
        int files_each, first, pictures, pictures_each;
        How how;
        Box box; // where in the picture, all of it for none
    };
    const Head HEADS[] = {
        {18, 45, false, 1, 0, 1, 0, How::Black, {}},
        {19, 54, false, 1, 0, 1, 0, How::Black, {}},
        {19, 216, false, 1, 0, 1, 0, How::Head, {}},
        {19, 263, false, 1, 0, 1, 0, How::Badge, {14, 4, 28, 28}},
        {20, 20, false, 1, 0, 1, 0, How::Black, {}},
        {21, 4, false, 1, 0, 1, 0, How::Black, {}},
        {33, 0, false, 1, 0, 1, 0, How::Head, {}},
        {33, 8, false, 1, 0, 1, 0, How::Head, {}},
        {64, 5, false, 1, 0, 1, 0, How::Ring, {}},
        {19, 238, false, 1, 0, 1, 0, How::Start, {}},
        {19, 469, false, 1, 0, 1, 0, How::Name, {}},
        {29, 31, false, 1, 0, 1, 0, How::Name, {}},
        {24, 8, false, 0, 0, 3, 3, How::Black, {3, 3, 26, 26}},
        {28, 2, false, 0, 0, 1, 1, How::Badge, {}},
        {31, 4, false, 0, 0, 1, 1, How::Badge, {1, 1, 16, 16}},
        {77, 16, false, 0, 0, 1, 1, How::Black, {}},
        {19, 179, true, 1, 0, 1, 0, How::Whole, {}},
        {19, 199, true, 1, 0, 1, 0, How::Head, {}},
        {23, 46, true, 1, 0, 1, 0, How::Head, {}},
        {60, 18, true, 1, 0, 1, 0, How::Badge, {2, 2, 28, 28}},
    };

    const Head* head_of(int chr, uint32_t dir, uint32_t file) {
        for (const Head& h : HEADS) {
            if (h.dir == dir && h.file + uint32_t(h.files_each * chr) == file) return &h;
        }
        return nullptr;
    }

    const Moves* moves_of(int chr, uint32_t dir, uint32_t file) {
        for (const Moves& m : SHARED_MOVES) {
            if (m.chr == chr && m.dir == dir && file >= m.first && file <= m.last) return &m;
        }
        return nullptr;
    }

    Picture picture(Rom rom, Place at) {
        std::vector<Picture> all = mp3::read_pictures(mp3::read_file(rom, at.dir, at.file));
        return size_t(at.number) < all.size() ? all[at.number] : Picture();
    }

    // The character's model as a player's.
    Bytes model_of(Rom rom, const Character& c) {
        Bytes model = mp3::read_file(rom, c.model.dir, c.model.file);
        for (int joint : c.hidden) model = mp3::without(model, joint);
        if (c.hand >= 0) model = mp3::with_hook(model, c.hand, c.hook);
        if (c.size != 1) model = mp3::scaled(model, c.size);
        return c.dye ? mp3::dyed(model, c.dye) : model;
    }

    // Its head, or all of it as it stands waiting, cut out.
    Picture cut_out(Rom rom, const Character& c, bool head) {
        const Place& from = head ? c.head : c.whole;
        if (from.dir) {
            Picture p = picture(rom, from);
            if (c.dye) mp3::dye(p, c.dye);
            return p;
        }
        constexpr int SIZE = 64;
        Bytes model = model_of(rom, c);
        std::vector<Joint> joints = mp3::read_joints(model);
        if (!head) {
            Bytes waiting = mp3::retarget(mp3::read_file(rom, OWN[0], 0),
                mp3::read_joints(mp3::read_file(rom, OWN[0], MODEL_LOW)), HUMAN, joints, c.build);
            joints = mp3::moved(waiting, std::move(joints), 0);
        }
        return mp3::draw_model(model, joints, head ? c.build.head : -1, SIZE, SIZE);
    }

    // The colour most of the box's edge has.
    uint32_t around(const Picture& p, Box box) {
        std::map<uint32_t, int> seen;
        for (int x = box.x; x < box.x + box.w; x++) seen[p.at(x, box.y)]++, seen[p.at(x, box.y + box.h - 1)]++;
        for (int y = box.y; y < box.y + box.h; y++) seen[p.at(box.x, y)]++, seen[p.at(box.x + box.w - 1, y)]++;
        return std::max_element(seen.begin(), seen.end(), [](auto& a, auto& b) { return a.second < b.second; })->first;
    }

    // Words in the letters the game writes START with (one picture each, from A), as big as fits in the middle of the box.
    void write(Rom rom, Picture& p, Box box, const std::string& words) {
        struct Letter {
            Picture picture;
            Box ink;
        };
        constexpr int HEIGHT = 24, SPACE = 10;
        std::vector<Letter> letters;
        int width = 0;
        for (char c : words) {
            Letter l;
            if (c >= 'A' && c <= 'Z') {
                l.picture = picture(rom, {12, uint32_t(63 + c - 'A')});
                l.ink = mp3::ink(l.picture);
                l.ink.y = 0;
                l.ink.h = l.picture.h;
            }
            width += l.ink.w ? l.ink.w : SPACE;
            letters.push_back(std::move(l));
        }
        if (width == 0) return;
        double scale = std::min(double(box.w) / width, double(box.h) / HEIGHT);
        double x = box.x + (box.w - width * scale) / 2;
        int h = int(HEIGHT * scale), y = box.y + (box.h - h) / 2;
        for (const Letter& l : letters) {
            double w = (l.ink.w ? l.ink.w : SPACE) * scale;
            if (l.ink.w) mp3::draw(p, {int(x), y, std::max(1, int(x + w) - int(x)), h}, l.picture, l.ink);
            x += w;
        }
    }

    std::string upper(std::string s) {
        for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
        return s;
    }

    void draw_head(Rom rom, const Character& c, const Head& h, Picture& p) {
        Box box = h.box.w ? h.box : Box{0, 0, p.w, p.h};
        Picture head = cut_out(rom, c, true);
        Box all = mp3::ink(head);
        if (h.how == How::Whole) {
            Picture whole = cut_out(rom, c, false);
            mp3::fill(p, box, 0);
            mp3::draw(p, box, whole, mp3::ink(whole));
        } else if (h.how == How::Head) {
            Box was = mp3::ink(p);
            mp3::fill(p, box, 0);
            mp3::draw(p, was.w ? was : box, head, all);
        } else if (h.how == How::Badge) {
            mp3::fill(p, box, around(p, box));
            mp3::draw(p, {box.x + 1, box.y + 1, box.w - 2, box.h - 2}, head, all);
        } else if (h.how == How::Name) {
            mp3::fill(p, box, 0);
            write(rom, p, box, upper(c.name));
        } else if (h.how == How::Start) {
            mp3::fill(p, box, 0);
            write(rom, p, {box.x, box.y, box.w, box.h / 2}, upper(c.name));
            write(rom, p, {box.x, box.y + box.h / 2, box.w, box.h / 2}, "START");
        } else if (h.how == How::Ring) {
            double middle = box.w / 2.0, r = middle - 1;
            mp3::fill(p, box, 0);
            for (int y = 0; y < box.h; y++) {
                for (int x = 0; x < box.w; x++) {
                    double dx = x + 0.5 - middle, dy = y + 0.5 - middle, d = dx * dx + dy * dy;
                    if (d <= r * r) p.set(box.x + x, box.y + y, d >= (r - 6) * (r - 6) ? 0xE80000FF : 0);
                }
            }
            mp3::draw(p, {box.x + 5, box.y + 5, box.w - 10, box.h - 10}, head, all);
        } else {
            mp3::fill(p, box, 0x000000FF);
            mp3::draw(p, {box.x + 1, box.y + 1, box.w - 2, box.h - 2}, head, all);
        }
    }

    // A face with its eyes shut, for one with nothing on it but its eyes: each becomes a line.
    Picture lids(Picture face) {
        const uint32_t skin = around(face, {0, 0, face.w, face.h});
        auto apart = [&](uint32_t c) {
            int far = 0;
            for (int k = 8; k <= 24; k += 8) far += std::abs(int(c >> k & 255) - int(skin >> k & 255));
            return far > 90;
        };
        for (int x = 0; x < face.w; x++) {
            int first = -1, last = -1;
            for (int y = 0; y < face.h; y++) {
                if (!apart(face.at(x, y))) continue;
                if (first < 0) first = y;
                last = y;
                face.set(x, y, skin);
            }
            if (first < 0) continue;
            int y = (first + 2 * last) / 3;
            face.set(x, y, 0x181018FF);
            face.set(x, y + 1, 0x181018FF);
        }
        return face;
    }

    // The pictures of a face the game puts on a model: open and shut eyes, as Toad's, or for `talks` his that talk.
    Bytes face_file(Rom rom, const Character& c, bool talks) {
        const bool toads_face = c.shut.dir == FACES_DIR && c.shut.file == BLINKS;
        Bytes toads = mp3::read_file(rom, FACES_DIR, toads_face && talks ? TALKS : BLINKS);
        if (toads_face) return toads;
        Bytes model = model_of(rom, c);
        Picture open = mp3::read_texture(model, 0), shut = c.shut.dir ? picture(rom, c.shut) : lids(open);
        if (c.dye) mp3::dye(shut, c.dye);
        return mp3::with_pictures(mp3::resized(toads, open.w, open.h), {{0, open}, {1, shut}});
    }

    // A file of the character's own directory, or a movement of a minigame.
    Bytes body_file(Rom rom, const Character& c, int chr, uint32_t dir, uint32_t file) {
        const bool own = dir == OWN[chr];
        if (own && file >= FACE_FIRST) return face_file(rom, c, file == FACES);
        Bytes model = model_of(rom, c);
        if (own && file >= MODEL_HIGH && file <= MODEL_LOW) {
            // The game finds the face's texture by its name, the character's own.
            constexpr std::string_view FACE = "_0_DEF";
            return mp3::with_name(model, mp3::name_ending(model, FACE),
                mp3::name_ending(mp3::read_file(rom, dir, file), FACE));
        }
        // Its own movements are Mario's; one of a minigame is that of the character it plays as, whose place in it it
        // takes.
        uint32_t from = own ? OWN[0] : OWN[chr];
        return mp3::retarget(mp3::read_file(rom, own ? from : dir, file),
                             mp3::read_joints(mp3::read_file(rom, from, MODEL_LOW)), own ? HUMAN : build_of(chr),
                             mp3::read_joints(model), c.build);
    }

    // `theirs` with the pictures of chr's head those of the character.
    Bytes head_file(Rom rom, const Character& c, const Head& h, int chr, const Bytes& theirs) {
        if (h.texture) {
            Picture p = mp3::read_texture(theirs, h.first);
            if (p.w == 0) return theirs;
            draw_head(rom, c, h, p);
            return mp3::with_texture(theirs, h.first, p);
        }
        std::vector<Picture> all = mp3::read_pictures(theirs);
        std::map<int, Picture> changed;
        for (int i = 0; i < h.pictures; i++) {
            size_t at = h.first + h.pictures_each * chr + i;
            if (at >= all.size()) return theirs;
            draw_head(rom, c, h, all[at]);
            changed[int(at)] = all[at];
        }
        return mp3::with_pictures(theirs, changed);
    }
}

const std::vector<std::vector<int>>& mp3_extra::squares() {
    static const std::vector<std::vector<int>> all = {
        {Toad, BattleT}, {BabyBowser, BabyBowserRed, BabyBowserBlue}, {GameGuy}};
    return all;
}

const char* mp3_extra::name(int extra) {
    return CHARACTER[extra].name;
}

const char* mp3_extra::description(int extra) {
    return CHARACTER[extra].description;
}

bool mp3_extra::shows(int chr, uint32_t dir, uint32_t file) {
    return (dir == OWN[chr] && file <= FACES) || moves_of(chr, dir, file) || head_of(chr, dir, file);
}

std::vector<uint8_t> mp3_extra::make(Rom rom, const Plays& plays, uint32_t dir, uint32_t file) {
    Bytes out;
    for (int chr = 0; chr < CHARACTERS; chr++) {
        if (plays[chr] < 0 || !shows(chr, dir, file)) continue;
        const Character& c = CHARACTER[plays[chr]];
        const Head* h = head_of(chr, dir, file);
        if (!h) return body_file(rom, c, chr, dir, file);
        if (out.empty()) out = mp3::read_file(rom, dir, file);
        out = head_file(rom, c, *h, chr, out);
    }
    return out;
}

// A group is a count, its strings' places, and the strings: a length (the letters with the 0 that ends them, and one more),
// the letters, and zeros to an even size. Letters under 0x20 are colours and other codes. A character's name is a string of
// its own, in capitals or not, which the game puts into its sentences.
std::vector<uint8_t> mp3_extra::with_names(std::span<const uint8_t> group, const Plays& plays) {
    static constexpr const char* NAMES[CHARACTERS] = {
        "Mario", "Luigi", "Peach", "Yoshi", "Wario", "DK", "Waluigi", "Daisy"};
    auto be32 = [&](size_t at) {
        return uint32_t(group[at]) << 24 | uint32_t(group[at + 1]) << 16 | uint32_t(group[at + 2]) << 8 | group[at + 3];
    };
    if (group.size() < 4) return {};
    const uint32_t count = be32(0);
    if (count > (group.size() - 4) / 4) return {};
    Bytes places, body;
    bool changed = false;
    auto put = [](Bytes& to, uint32_t v, int bytes) {
        while (bytes-- > 0) to.push_back(uint8_t(v >> (8 * bytes)));
    };
    put(places, count, 4);
    for (uint32_t i = 0; i < count; i++) {
        size_t from = be32(4 + 4 * i), to = i + 1 < count ? be32(8 + 4 * i) : group.size();
        if (from + 2 > to || to > group.size()) return {};
        Bytes text(group.begin() + from + 2, std::find(group.begin() + from + 2, group.begin() + to, 0));
        put(places, 4 + 4 * count + uint32_t(body.size()), 4);
        std::string word;
        for (uint8_t b : text) {
            if (b >= 0x20) word += char(b);
        }
        std::string name;
        for (int chr = 0; chr < CHARACTERS && !word.empty(); chr++) {
            if (plays[chr] < 0) continue;
            if (word == NAMES[chr]) name = CHARACTER[plays[chr]].name;
            if (word == upper(NAMES[chr])) name = upper(CHARACTER[plays[chr]].name);
        }
        if (name.empty()) {
            body.insert(body.end(), group.begin() + from, group.begin() + to);
        } else {
            changed = true;
            auto at = std::search(text.begin(), text.end(), word.begin(), word.end());
            if (at == text.end()) return {};
            at = text.erase(at, at + word.size());
            text.insert(at, name.begin(), name.end());
            put(body, uint32_t(text.size()) + 2, 2);
            body.insert(body.end(), text.begin(), text.end());
            body.push_back(0);
        }
        while (body.size() % 2) body.push_back(0);
    }
    if (!changed) return {};
    places.insert(places.end(), body.begin(), body.end());
    return places;
}
