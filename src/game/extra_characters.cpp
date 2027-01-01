#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <string>

#include "extra_characters.h"
#include "extra_parts.h"
#include "models.h"
#include "pictures.h"
#include "retarget.h"
#include "rom_files.h"

// What shows a character, in the game's main file system (dir/file):
// - its own directory (OWN): files 0-159 its movements, 160-162 its model in high, medium and low detail, 163-171 the
//   pictures of its face, which the game puts on the model by the name of the texture there.
// - movements of single minigames and scenes, in three directories all characters share (SHARED_MOVES).
// - pictures and textures of its head and its name (HEADS), one file a character, by its number, or one sheet.
// - models of single minigames that its head is a part of, or all of it (PIECES), one file a character.
// - things of its colour in single minigames (THINGS), one file a character: a ball, a plane, a golf club (which is of its
//   size too, CLUB_FIRST).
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

    // Chip Shot Challenge: a character's golf club, and the movements it makes with it, over the ball and the swing, which
    // no other minigame has. The club is as long as the players' hands are high, and an extra character's hands are lower.
    constexpr uint32_t GOLF_DIR = 60, CLUB_FIRST = 10, ADDRESS = 0x5E, SWING = 0x5F;
    // So its club is smaller, and it holds it higher: hands that float by `lift`, arms on its shoulders further to the
    // front by `reach` degrees. With these the club's head is on the ground over the ball, as the players' are.
    struct Golf {
        float size, lift, reach;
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
        Golf golf;
        Dye dye;
        // Pictures of it, none (directory 0) for one made from the model: its face with its eyes shut, its head and all of
        // it, cut out.
        Place shut, head, whole;
        float size = 1; // times its own, for one much bigger than the players
        // Whether its model's own movement is it standing, as a player's is, and not one of a scene it was made for.
        bool stands = true;
        // Whether it is well tested in the whole game. Until then the character select says it is experimental.
        bool tested = false;
    };
    constexpr Place NONE = {0, 0};
    // Toad's face with open and shut eyes, and as he talks.
    constexpr uint32_t FACES_DIR = 10, BLINKS = 42, TALKS = 43;
    const Build TOAD = {0, 6, {1}, {4}, {3}, {5}, 2, true, false};
    const Build BABY_BOWSER = {0, 6, {1, 2}, {4, 5}, {7}, {8}, 3, true, true};
    const Build BELLTOP = {0, 3, {7}, {11}, {1}, {2}, 10, true, true};
    constexpr Golf TOAD_GOLF = {0.55f, 20, 0}, BABY_BOWSER_GOLF = {0.85f, 0, 0}, BELLTOP_GOLF = {0.65f, 0, 38};
    constexpr const char* TOAD_IS = "Always up for a party!";
    constexpr const char* BABY_BOWSER_IS = "Little rascal!";
    const Character CHARACTER[mp3_extra::Count] = {
        {"Toad", TOAD_IS, {10, 0}, {}, -1, {}, TOAD, TOAD_GOLF, {340, 372, 220}, {FACES_DIR, BLINKS, 1}, {19, 296}, {53, 3}},
        {"Battle T", "Ready for a battle!", {10, 40}, {}, -1, {}, TOAD, TOAD_GOLF, {}, {FACES_DIR, BLINKS, 1}, NONE, NONE},
        {"Baby Bowser", BABY_BOWSER_IS, {10, 238}, {}, 2, {-20, 0, 0}, BABY_BOWSER, BABY_BOWSER_GOLF,
            {70, 175, 275}, {10, 256}, {19, 305}, {53, 6}},
        {"Baby Bowser", BABY_BOWSER_IS, {10, 238}, {}, 2, {-20, 0, 0}, BABY_BOWSER, BABY_BOWSER_GOLF,
            {70, 175, 0}, {10, 256}, {19, 305}, {53, 6}},
        {"Baby Bowser", BABY_BOWSER_IS, {10, 238}, {}, 2, {-20, 0, 0}, BABY_BOWSER, BABY_BOWSER_GOLF,
            {70, 175, 220}, {10, 256}, {19, 305}, {53, 6}},
        {"Belltop", "Starts every duel!\nHe pays the winner in coins.", {10, 283}, {8, 9, 11, 12}, 7, {-75, 0, 0},
            BELLTOP, BELLTOP_GOLF, {}, NONE, NONE, NONE, 0.49f, false},
        {"Toad", TOAD_IS, {10, 0}, {}, -1, {}, TOAD, TOAD_GOLF, {340, 372, 46}, {FACES_DIR, BLINKS, 1}, {19, 296},
            {53, 3}},
    };

    // The two colours each is known by: what a thing of its own has most of, and what goes with that. Mario Party Trinity has
    // the same in the minigames of the first two games (its docs/decisions.md, 106), but for Belltop, whose first colour is
    // his yellow there and his crimson here, where yellow is Daisy's. They are its own in every party, whoever it plays as.
    // And the colour of its hands, which have no gloves.
    struct Colours {
        uint32_t first, second, hand; // 0xRRGGBBAA
    };
    constexpr Colours COLOURS[mp3_extra::Count] = {
        {0xF5F8FFFF, 0x0B54E6FF, 0xF2B58CFF}, // Toad's white, with the blue of his spots
        {0x24F2C2FF, 0xF75C19FF, 0xF2B58CFF}, // Battle T's turquoise, with his orange
        {0x620E8CFF, 0xF2AD24FF, 0xF2B130FF}, // a Baby Bowser's shell, with his skin: purple,
        {0x8C0E1BFF, 0xF2AD24FF, 0xF2B130FF}, // red
        {0x1B48B2FF, 0xF2AD24FF, 0xF2B130FF}, // and blue
        {0xCC1448FF, 0xF2D61DFF, 0xF2C89DFF}, // Belltop
        {0xF5F8FFFF, 0xF2BC0CFF, 0xF2B58CFF}, // Toad's white, with yellow
    };

    enum class How {
        Head, // the head alone, on nothing
        Black, // the head on black
        Badge, // the head on the colour that is around the one there, or on its own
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
        int corner = 0; // how many pixels of the box's first line, and of its last, a cut corner takes at each end
        float ground = 0; // how much of its own colour a badge has for its ground, the rest white. 0: the ground there
    };
    const Head HEADS[] = {
        {18, 45, false, 1, 0, 1, 0, How::Black, {}},
        {19, 54, false, 1, 0, 1, 0, How::Black, {}},
        {19, 216, false, 1, 0, 1, 0, How::Head, {}},
        // A player's status box on the board: what is inside the rim of its tile, which is 30 x 30 with its corners cut.
        {19, 263, false, 1, 0, 1, 0, How::Black, {15, 5, 28, 28}, 3},
        {20, 20, false, 1, 0, 1, 0, How::Black, {}},
        {21, 4, false, 1, 0, 1, 0, How::Black, {}},
        {33, 0, false, 1, 0, 1, 0, How::Head, {}},
        {33, 8, false, 1, 0, 1, 0, How::Head, {}},
        {64, 5, false, 1, 0, 1, 0, How::Ring, {}},
        {19, 238, false, 1, 0, 1, 0, How::Start, {}},
        {19, 469, false, 1, 0, 1, 0, How::Name, {}},
        {29, 31, false, 1, 0, 1, 0, How::Name, {}},
        {24, 8, false, 0, 0, 3, 3, How::Black, {3, 3, 26, 26}},
        {28, 2, false, 0, 0, 1, 1, How::Badge, {}, 0, 0.35f},
        {31, 4, false, 0, 0, 1, 1, How::Badge, {1, 1, 16, 16}},
        {77, 16, false, 0, 0, 1, 1, How::Black, {}},
        {19, 179, true, 1, 0, 1, 0, How::Whole, {}},
        {19, 199, true, 1, 0, 1, 0, How::Head, {}},
        {23, 46, true, 1, 0, 1, 0, How::Head, {}},
        {60, 18, true, 1, 0, 1, 0, How::Badge, {1, 1, 30, 30}, 0, 1},
    };

    using mp3::Stretch;
    // A model of a minigame's with a character's head in it, or with one who rides: which of its faces those are. For the
    // characters an extra one can play as; the others' files are not here, and of THINGS there is Luigi's alone.
    struct Piece {
        int chr;
        uint32_t dir, file;
        float size; // of a head there, to a player's own
        Stretch head;
        Stretch body = {}, limbs = {}; // of one who rides
    };
    const Piece PIECES[] = {
        {1, 34, 13, 1, {54, 79}}, // on a fish
        {1, 37, 5, 1, {30, 138}}, // on a box
        {1, 56, 13, 1, {0, 60}}, // in a plane
        {1, 68, 10, 2, {39, 60}}, // in a boat
        {0, 77, 1, 0.6f, {42, 66}, {24, 18}, {108, 56}}, {1, 77, 2, 0.6f, {44, 60}, {24, 20}, {104, 46}}, // on a rocking horse
        {4, 77, 5, 0.6f, {46, 66}, {24, 22}, {112, 58}}, {6, 77, 12, 0.6f, {20, 69}, {0, 20}, {128, 52}},
    };

    // Something of a minigame's that each character has one of in a colour of its own. An extra one's is made from Luigi's,
    // whose blue nothing else there has: the eight are the same but for the colour, a letter and the head (PIECES).
    enum Whose : uint8_t { FIRST, SECOND, HAND, WHITE };
    struct Part {
        int texture; // its number, or Paint::OWN
        float first, last; // the hues there that are his
        Whose colour = FIRST, pale = WHITE;
        bool whites = false, flat = false;
        float least = 0.2f;
    };
    struct Thing {
        uint32_t dir, file;
        std::vector<Part> parts; // none for a picture, all of it in the one colour
        bool one = false; // one file, for all, with a texture a character by its number, which the minigame finds by its name
        Whose colour = FIRST; // a picture's
    };
    constexpr int LUIGI = 1;
    const Thing THINGS[] = {
        {0, 106, {}, false, HAND}, // the hand that takes hold (Messy Memory)
        {33, 16, {}, false, HAND}, // the hand that points (Game Guy's minigames)
        {33, 28, {{0, 210, 230, FIRST, SECOND, true}}}, // a chip, with a star (Game Guy's Sweet Surprise)
        {34, 12, {{2, 210, 225}, {mp3::Paint::OWN, 210, 230}}}, // a fish (Hand, Line and Sinker)
        {37, 4, {{3, 228, 236}}}, // a box (Messy Memory)
        {56, 0, {{0, 230, 250}}}, // a ball (Aces High)
        {56, 12, {{2, 195, 215}, {3, 195, 215}, {3, 30, 180, SECOND, SECOND, false, true, 0.05f}}}, // a plane, with a letter
        {56, 20, {}}, // and its arrow on the radar
        {57, 3, {{0, 230, 250}}}, // a ball (Bounce 'n' Trounce)
        {GOLF_DIR, CLUB_FIRST, {{mp3::Paint::OWN, 230, 250}}}, // a golf club (Chip Shot Challenge)
        {68, 9, {{2, 220, 240}}}, // a boat (Dizzy Dinghies)
        {94, 18, {{0, 0, 360, FIRST, FIRST, true, true}}, true}, // a strip of the balloons (Bobbing Bow-loons)
    };

    const Thing* thing_of(int chr, uint32_t dir, uint32_t file) {
        for (const Thing& t : THINGS) {
            if (t.dir == dir && t.file + uint32_t(t.one ? 0 : chr) == file) return &t;
        }
        return nullptr;
    }

    const Piece* piece_of(int chr, uint32_t dir, uint32_t file) {
        for (const Piece& p : PIECES) {
            if (p.chr == chr && p.dir == dir && p.file == file) return &p;
        }
        return nullptr;
    }

    const Head* head_of(int chr, uint32_t dir, uint32_t file) {
        for (const Head& h : HEADS) {
            if (h.dir == 21 && chr > 5) continue; // after the first six are the letters of a rank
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

    bool is_club(int chr, uint32_t dir, uint32_t file) {
        return dir == GOLF_DIR && file == CLUB_FIRST + uint32_t(chr);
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
        model = mp3::joined(model, c.build.head);
        return c.dye ? mp3::dyed(model, c.dye) : model;
    }

    // How it stands waiting, for a model with its joints.
    Bytes waiting(Rom rom, const Character& c, const std::vector<Joint>& joints) {
        return mp3::retarget(mp3::read_file(rom, OWN[0], 0), mp3::read_joints(mp3::read_file(rom, OWN[0], MODEL_LOW)),
            HUMAN, joints, c.build);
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
        if (!head) joints = mp3::moved(waiting(rom, c, joints), joints, 0);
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

    // That much of a colour, the rest white.
    uint32_t tinted(uint32_t colour, float much) {
        uint32_t out = 0xFF;
        for (int k = 8; k <= 24; k += 8) out |= uint32_t(255 - (255 - float(colour >> k & 255)) * much) << k;
        return out;
    }

    void draw_head(Rom rom, const Character& c, const Head& h, Picture& p) {
        Box box = h.box.w ? h.box : Box{0, 0, p.w, p.h};
        Picture head = cut_out(rom, c, true);
        Box all = mp3::ink(head);
        const Picture theirs = p;
        if (h.how == How::Whole) {
            Picture whole = cut_out(rom, c, false);
            mp3::fill(p, box, 0);
            mp3::draw(p, box, whole, mp3::ink(whole));
        } else if (h.how == How::Head) {
            Box was = mp3::ink(p);
            mp3::fill(p, box, 0);
            mp3::draw(p, was.w ? was : box, head, all);
        } else if (h.how == How::Badge) {
            mp3::fill(p, box, h.ground > 0 ? tinted(COLOURS[&c - CHARACTER].first, h.ground) : around(p, box));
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
        // The corners cut off the box are the picture's own, and the head keeps a pixel of black from them as from the box's
        // sides: Mario Party Trinity takes the greys joined to the rim for the rim, which Belltop's bow is not.
        const int cut = h.corner ? h.corner + 2 : 0;
        for (int y = 0; y < cut; y++) {
            for (int x = 0; x < cut - y; x++) {
                for (int px : {box.x + x, box.x + box.w - 1 - x}) {
                    for (int py : {box.y + y, box.y + box.h - 1 - y}) {
                        p.set(px, py, x + y < h.corner ? theirs.at(px, py) : 0x000000FF);
                    }
                }
            }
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
            const Bytes theirs = mp3::read_file(rom, dir, file);
            if (!c.stands) model = mp3::with_own_movement(model, waiting(rom, c, mp3::read_joints(model)));
            model = mp3::with_name(model, mp3::name_ending(model, FACE), mp3::name_ending(theirs, FACE));
            // And its head, which it puts on another body: in the Bowser Suit, or in Dizzy Dinghies' boat.
            return mp3::with_mesh_name(model, c.build.head, mp3::mesh_name(theirs, build_of(chr).head));
        }
        // Its own movements are Mario's; one of a minigame is that of the character it plays as, whose place in it it
        // takes.
        uint32_t from = own ? OWN[0] : OWN[chr];
        std::vector<Joint> joints = mp3::read_joints(model);
        Build build = c.build;
        if (own && (file == ADDRESS || file == SWING) && !joints.empty()) {
            build.reach = c.golf.reach;
            for (int hand : {build.right_arm.back(), build.left_arm.back()}) joints[hand].move[1] += c.golf.lift;
        }
        return mp3::retarget(mp3::read_file(rom, own ? from : dir, file),
                             mp3::read_joints(mp3::read_file(rom, from, MODEL_LOW)), own ? HUMAN : build_of(chr),
                             joints, build);
    }

    using Vec = std::array<float, 3>;
    struct Room {
        Vec low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
        void add(const Vec& p, const mp3::Placed& at) {
            for (int j = 0; j < 3; j++) {
                float v = at.at[j] + p[0] * at.turn[0][j] + p[1] * at.turn[1][j] + p[2] * at.turn[2][j];
                low[j] = std::min(low[j], v), high[j] = std::max(high[j], v);
            }
        }
        float middle(int axis) const { return (low[axis] + high[axis]) / 2; }
    };

    // A model as it stands still.
    struct Standing {
        std::vector<Joint> joints;
        std::vector<mp3::Placed> placed;
        explicit Standing(std::span<const uint8_t> model) : joints(mp3::read_joints(model)), placed(mp3::place(joints)) {}

        // That joint and all that hangs on it.
        std::vector<bool> from(int top) const {
            std::vector<bool> out(joints.size());
            for (size_t i = 0; i < joints.size(); i++) {
                out[i] = int(i) == top || (joints[i].parent >= 0 && out[joints[i].parent]);
            }
            return out;
        }
        Room room(const std::vector<bool>& of) const {
            Room r;
            for (size_t i = 0; i < joints.size(); i++) {
                for (const Vec& p : joints[i].points) {
                    if (of[i]) r.add(p, placed[i]);
                }
            }
            return r;
        }
        // Turns an arm or a leg to point there, out to its own side for x: at its first joint, or for a hand that floats
        // beside the body around that.
        void point(int limb, bool floats, Vec to) {
            const std::vector<bool> all = from(limb);
            Vec around = placed[limb].at, is;
            const Room r = room(all);
            if (floats) around = {placed[0].at[0], around[1], placed[0].at[2]};
            float a = 0, b = 0, along = 0;
            for (int j = 0; j < 3; j++) is[j] = r.middle(j) - around[j];
            if (is[0] < 0) to[0] = -to[0];
            for (int j = 0; j < 3; j++) a += is[j] * is[j], b += to[j] * to[j];
            if (a <= 0) return;
            for (int j = 0; j < 3; j++) is[j] /= std::sqrt(a), to[j] /= std::sqrt(b), along += is[j] * to[j];
            if (along < -0.99f) return;
            // The shortest turn from one to the other.
            const Vec x{is[1] * to[2] - is[2] * to[1], is[2] * to[0] - is[0] * to[2], is[0] * to[1] - is[1] * to[0]};
            auto turned = [&](const Vec& v) {
                const Vec c{x[1] * v[2] - x[2] * v[1], x[2] * v[0] - x[0] * v[2], x[0] * v[1] - x[1] * v[0]};
                const float d = (x[0] * v[0] + x[1] * v[1] + x[2] * v[2]) / (1 + along);
                return Vec{v[0] * along + c[0] + x[0] * d, v[1] * along + c[1] + x[1] * d, v[2] * along + c[2] + x[2] * d};
            };
            for (size_t i = 0; i < joints.size(); i++) {
                if (!all[i]) continue;
                mp3::Placed& p = placed[i];
                const Vec at = turned({p.at[0] - around[0], p.at[1] - around[1], p.at[2] - around[2]});
                for (int j = 0; j < 3; j++) p.at[j] = around[j] + at[j];
                for (auto& row : p.turn) {
                    const Vec v = turned({row[0], row[1], row[2]});
                    std::copy(v.begin(), v.end(), row);
                }
            }
        }
    };

    // A minigame's model with the character's head for the one there, or with it for the one who rides there.
    Bytes piece_file(Rom rom, const Character& c, const Piece& piece, int chr, const Bytes& theirs) {
        const Bytes model = model_of(rom, c);
        const Standing player(mp3::read_file(rom, OWN[chr], MODEL_HIGH));
        Standing extra(model);
        if (player.joints.empty() || extra.joints.empty()) return theirs;
        const std::vector<bool> head = extra.from(c.build.head);
        mp3::Graft graft{model, extra.placed, head};
        graft.size = piece.size;

        const bool rides = piece.body.count != 0;
        auto placed = [&](Stretch s) { return rides ? mp3::mesh_at(theirs, s) : graft.mesh; };
        auto room = [&](Stretch s) {
            Room r;
            for (const Vec& p : mp3::points_of(theirs, s)) r.add(p, placed(s));
            return r;
        };
        if (!rides) {
            // It rests where the other's does, its neck over the other's.
            const Room was = room(piece.head), own = extra.room(head), other = player.room(player.from(build_of(chr).head));
            const Vec& neck = player.placed[build_of(chr).head].at;
            graft.from = extra.placed[c.build.head].at;
            graft.from[1] = own.low[1];
            graft.to = {was.middle(0), was.low[1], was.middle(2) + (neck[2] - other.middle(2)) * graft.size};
            return mp3::grafted(theirs, piece.head, graft);
        }
        // It sits where the other does, its arms to the front and its legs to the sides.
        std::vector<bool> trunk(extra.joints.size());
        trunk[c.build.body] = true;
        const Room seat = room(piece.body), own = extra.room(trunk);
        graft.from = {own.middle(0), own.low[1], own.middle(2)};
        graft.to = {seat.middle(0), seat.low[1], seat.middle(2)};
        for (const std::vector<int>* arm : {&c.build.right_arm, &c.build.left_arm}) {
            extra.point(arm->front(), !c.build.arms_joined, {0.35f, -0.2f, 1});
        }
        for (const std::vector<int>* leg : {&c.build.right_leg, &c.build.left_leg}) {
            extra.point(leg->front(), false, {0.7f, -0.7f, 0.5f});
        }
        graft.joints = extra.placed;
        Bytes out = mp3::hidden(theirs, piece.limbs);
        graft.mesh = placed(piece.head);
        out = mp3::grafted(out, piece.head, graft);
        graft.shown.flip();
        graft.mesh = placed(piece.body);
        return mp3::grafted(out, piece.body, graft);
    }

    // The pictures of a file in that colour, their darker parts darker still, so that a white one shows on white.
    Bytes in_colour(const Bytes& theirs, uint32_t colour) {
        std::vector<Picture> all = mp3::read_pictures(theirs);
        std::map<int, Picture> changed;
        for (size_t i = 0; i < all.size(); i++) {
            auto light = [](uint32_t c) { return std::max({c >> 24, c >> 16 & 255, c >> 8 & 255}); };
            uint32_t most = 1;
            for (uint32_t c : all[i].rgba) if (c & 255) most = std::max(most, light(c));
            for (uint32_t& c : all[i].rgba) {
                if ((c & 255) == 0) continue;
                uint32_t to = c & 255;
                for (int k = 8; k <= 24; k += 8) to |= (colour >> k & 255) * light(c) / most * light(c) / most << k;
                c = to;
            }
            changed[int(i)] = all[i];
        }
        return mp3::with_pictures(theirs, changed);
    }

    // A thing in the colours of the character, from Luigi's, or from `theirs` if all of them have the one file.
    Bytes thing_file(int extra, const Thing& thing, int chr, const Bytes& theirs) {
        const uint32_t whose[] = {COLOURS[extra].first, COLOURS[extra].second, COLOURS[extra].hand, 0xFFFFFFFF};
        if (thing.parts.empty()) return in_colour(theirs, whose[thing.colour]);
        std::vector<mp3::Paint> paints;
        for (const Part& p : thing.parts) {
            paints.push_back({thing.one ? chr : p.texture, p.first, p.last, whose[p.colour], whose[p.pale], p.whites, p.flat,
                p.least});
        }
        return mp3::painted(theirs, paints, thing.one ? 0 : char('A' + extra));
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
        {ToadBlue, ToadYellow, BattleT}, {BabyBowserBlue, BabyBowserRed, BabyBowserPurple}, {Belltop}};
    return all;
}

const char* mp3_extra::name(int extra) {
    return CHARACTER[extra].name;
}

const char* mp3_extra::description(int extra) {
    return CHARACTER[extra].description;
}

bool mp3_extra::experimental(int extra) {
    return !CHARACTER[extra].tested;
}

mp3_extra::Body mp3_extra::body(Rom rom, int extra) {
    return {model_of(rom, CHARACTER[extra]), CHARACTER[extra].build};
}

const Build& mp3_extra::mario_build() {
    return HUMAN;
}

std::vector<uint8_t> mp3_extra::face(Rom rom, int extra, bool talks) {
    return face_file(rom, CHARACTER[extra], talks);
}

Picture mp3_extra::portrait(Rom rom, int extra, bool head) {
    return cut_out(rom, CHARACTER[extra], head);
}

void mp3_extra::write(Rom rom, Picture& p, Box box, const std::string& words) {
    ::write(rom, p, box, upper(words));
}

bool mp3_extra::shows(int chr, uint32_t dir, uint32_t file) {
    return (dir == OWN[chr] && file <= FACES) || moves_of(chr, dir, file) || head_of(chr, dir, file) ||
        piece_of(chr, dir, file) || thing_of(chr, dir, file);
}

std::vector<uint8_t> mp3_extra::make(Rom rom, const Plays& plays, uint32_t dir, uint32_t file) {
    Bytes out;
    for (int chr = 0; chr < CHARACTERS; chr++) {
        if (plays[chr] < 0 || !shows(chr, dir, file)) continue;
        const Character& c = CHARACTER[plays[chr]];
        if (const Thing* thing = thing_of(chr, dir, file)) {
            const uint32_t luigis = thing->one ? file : thing->file + LUIGI;
            if (out.empty()) out = mp3::read_file(rom, dir, luigis);
            out = thing_file(plays[chr], *thing, chr, out);
            if (const Piece* piece = piece_of(LUIGI, dir, luigis)) out = piece_file(rom, c, *piece, LUIGI, out);
            if (is_club(chr, dir, file)) out = mp3::scaled(out, c.golf.size);
            continue;
        }
        if (const Piece* piece = piece_of(chr, dir, file)) {
            return piece_file(rom, c, *piece, chr, mp3::read_file(rom, dir, file));
        }
        const Head* h = head_of(chr, dir, file);
        if (!h) return body_file(rom, c, chr, dir, file);
        if (out.empty()) out = mp3::read_file(rom, dir, file);
        out = head_file(rom, c, *h, chr, out);
    }
    return out;
}

static constexpr const char* NAMES[CHARACTERS] = {
    "Mario", "Luigi", "Peach", "Yoshi", "Wario", "DK", "Waluigi", "Daisy"};

// Letters under 0x20 are colours and other codes. A character's name is a string of its own, in capitals or not, which the
// game puts into its sentences.
std::vector<uint8_t> mp3_extra::with_names(std::span<const uint8_t> group, const Plays& plays) {
    return mp3::change_text(group, [&](uint32_t, const Bytes& text) -> std::optional<Bytes> {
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
        if (name.empty()) return std::nullopt;
        auto at = std::search(text.begin(), text.end(), word.begin(), word.end());
        if (at == text.end()) return std::nullopt; // codes between its letters
        Bytes named(text.begin(), at);
        named.insert(named.end(), name.begin(), name.end());
        named.insert(named.end(), at + word.size(), text.end());
        return named;
    });
}

// The names in the program itself are in wide capitals (Shift JIS: A is 82 60, the space 81 40), alone or before a space
// and more.
std::string mp3_extra::with_wide_name(const std::string& text, const Plays& plays) {
    static const std::string SPACE = "\x81\x40";
    auto wide = [](const char* name) {
        std::string out;
        for (char l : upper(name)) out += l == ' ' ? SPACE : std::string{char(0x82), char(0x60 + (l - 'A'))};
        return out;
    };
    for (int chr = 0; chr < CHARACTERS; chr++) {
        if (plays[chr] < 0) continue;
        const std::string name = wide(NAMES[chr]);
        if (text != name && !text.starts_with(name + SPACE)) continue;
        return wide(CHARACTER[plays[chr]].name) + text.substr(name.size());
    }
    return "";
}

// The game's voices are ten lines, each a run of nine sound effects: one of silence and the eight characters' own, in
// their order. What else a character sounds like (its steps, its jumps) is the same recording for all of them.
//
// What the extra ones say is as the game has it from them elsewhere: Toad four calls, of which these are his three
// clearest, and Baby Bowser one laugh. It has none of Belltop, the bell that starts the duels, who says Game Guy's
// laugh. One laugh for every line would have them laugh as they lose, so it is lower there, and higher where they are
// hurt.
mp3_extra::Voice mp3_extra::voice(const Plays& plays, int id) {
    enum Mood { Glad, Cheer, Lost, Hurt };
    static constexpr struct {
        int first;
        Mood mood;
    } LINES[] = {
        {0x262, Glad}, // "I got it!"
        {0x26B, Lost}, // "I lost!"
        {0x274, Cheer}, // "<name>'s the winner!"
        {0x27D, Cheer}, // the same
        {0x286, Hurt}, // a cry of pain
        {0x28F, Cheer}, // "I'm the best!"
        {0x2AB, Hurt}, // a cry of pain
        {LAUGH, Glad}, // a laugh
        {0x2BD, Cheer}, // a cheer
        {0x2C6, Cheer}, // Story mode won
    };
    static constexpr Voice TOAD[] = {{0x298, 0}, {0x299, 0}, {0x29A, 0}, {0x29A, 300}}; // "Yes!", "Yahoo!", "Ohh"
    static constexpr Voice BABY_BOWSER[] = {{0x2A0, 0}, {0x2A0, 0}, {0x2A0, -400}, {0x2A0, 300}};
    static constexpr Voice BELLTOP[] = {{0x2A1, 0}, {0x2A1, 0}, {0x2A1, -400}, {0x2A1, 300}};
    for (const auto& line : LINES) {
        int chr = id - line.first - 1;
        if (chr < 0 || chr >= CHARACTERS || plays[chr] < 0) continue;
        switch (plays[chr]) {
            case ToadBlue:
            case ToadYellow:
            case BattleT: return TOAD[line.mood];
            case Belltop: return BELLTOP[line.mood];
            default: return BABY_BOWSER[line.mood];
        }
    }
    return {id, 0};
}
