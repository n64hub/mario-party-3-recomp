#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <set>

#include "../../lib/mario-party-engine/src/same_math.h"
#include "model_file.h"
#include "retarget.h"

using namespace mp3;

namespace {
    using Bytes = std::span<const uint8_t>;
    using Vec = std::array<float, 3>;

    constexpr float DEGREES = 3.14159265f / 180.0f;

    float f32(Bytes b, size_t at) {
        uint32_t v = get32(b, at);
        float f;
        std::memcpy(&f, &v, 4);
        return std::isfinite(f) ? f : 0.0f;
    }

    // Turns as the game has them: a point is a row, and a joint turns about x, then y, then z.
    struct Turn {
        float m[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    };

    Turn operator*(const Turn& a, const Turn& b) {
        Turn r;
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) {
                r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
            }
        }
        return r;
    }

    Vec operator*(const Vec& v, const Turn& t) {
        Vec r;
        for (int j = 0; j < 3; j++) {
            r[j] = v[0] * t.m[0][j] + v[1] * t.m[1][j] + v[2] * t.m[2][j];
        }
        return r;
    }

    Vec operator+(const Vec& a, const Vec& b) { return { a[0] + b[0], a[1] + b[1], a[2] + b[2] }; }
    Vec operator-(const Vec& a, const Vec& b) { return { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; }
    Vec operator*(const Vec& a, float k) { return { a[0] * k, a[1] * k, a[2] * k }; }

    Turn back(const Turn& t) {
        Turn r;
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) {
                r.m[i][j] = t.m[j][i];
            }
        }
        return r;
    }

    Turn turn_of(const Vec& degrees) {
        float sx = mp::same_math::sin(degrees[0] * DEGREES), cx = mp::same_math::cos(degrees[0] * DEGREES);
        float sy = mp::same_math::sin(degrees[1] * DEGREES), cy = mp::same_math::cos(degrees[1] * DEGREES);
        float sz = mp::same_math::sin(degrees[2] * DEGREES), cz = mp::same_math::cos(degrees[2] * DEGREES);
        return { { { cy * cz, cy * sz, -sy },
            { sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy },
            { cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy } } };
    }

    float near_to(float angle, float want) { return angle - 360.0f * std::round((angle - want) / 360.0f); }

    // The angles of a turn, the ones nearest to `want` of all that give it, so a movement never goes the long way round.
    Vec angles_of(const Turn& t, const Vec& want) {
        float sy = std::clamp(-t.m[0][2], -1.0f, 1.0f);
        if (std::abs(sy) > 0.9999f) {
            // Straight up or down x and z turn about one axis: z stays where it was.
            float s = sy > 0 ? 1.0f : -1.0f;
            float x = mp::same_math::atan2(s * t.m[1][0], t.m[1][1]) / DEGREES + s * want[2];
            return { near_to(x, want[0]), near_to(s * 90.0f, want[1]), want[2] };
        }
        Vec a{ mp::same_math::atan2(t.m[1][2], t.m[2][2]) / DEGREES, mp::same_math::asin(sy) / DEGREES,
            mp::same_math::atan2(t.m[0][1], t.m[0][0]) / DEGREES };
        Vec b{ a[0] + 180.0f, 180.0f - a[1], a[2] + 180.0f };
        float da = 0, db = 0;
        for (int i = 0; i < 3; i++) {
            a[i] = near_to(a[i], want[i]);
            b[i] = near_to(b[i], want[i]);
            da += std::abs(a[i] - want[i]);
            db += std::abs(b[i] - want[i]);
        }
        return db < da ? b : a;
    }

    // Another way of saying the same turns: x and z half a turn on and y mirrored or not, and whole turns of each. It says a
    // whole movement's as well as one moment's.
    struct Said {
        bool other = false;
        Vec on{}; // whole turns, in degrees

        float value(float angle, int axis) const {
            return (other ? axis == 1 ? 180.0f - angle : angle + 180.0f : angle) + on[axis];
        }
        float slope(float slope, int axis) const { return other && axis == 1 ? -slope : slope; }
        bool same() const { return !other && on == Vec{}; }
    };

    // The one that says `turn` with the angles nearest to `want`, as angles_of picks them.
    Said nearest(const Vec& turn, const Vec& want) {
        Said best;
        float least = 1e9f;
        for (bool other : { false, true }) {
            Said said{ other, {} };
            float far = 0;
            for (int i = 0; i < 3; i++) {
                float angle = said.value(turn[i], i);
                said.on[i] = -360.0f * std::round((angle - want[i]) / 360.0f);
                far += std::abs(angle + said.on[i] - want[i]);
            }
            if (far < least) {
                least = far;
                best = said;
            }
        }
        return best;
    }

    enum Kind : uint8_t { MOVE = 0x17, SCALE = 0x1B, TURN = 0x4C };

    struct Key {
        float at, value, out, in; // `in` is the slope at the end of the stretch that starts here
    };

    float value_at(const std::vector<Key>& keys, float at) {
        size_t next = 0;
        while (next < keys.size() && keys[next].at <= at) {
            next++;
        }
        if (next == 0 || next == keys.size()) {
            return keys[next == 0 ? 0 : next - 1].value;
        }
        const Key& a = keys[next - 1];
        const Key& b = keys[next];
        float length = b.at - a.at;
        float t = (at - a.at) / length, t2 = t * t, t3 = t2 * t;
        return (2 * t3 - 3 * t2 + 1) * a.value + (3 * t2 - 2 * t3) * b.value +
            length * ((t3 - 2 * t2 + t) * a.out + (t3 - t2) * a.in);
    }

    struct Track {
        int joint, axis;
        uint8_t kind;
        std::vector<Key> keys;
    };

    struct Motion {
        uint32_t frames = 0;
        std::vector<Track> tracks;
    };

    constexpr size_t HEADER = 12;

    Motion read_motion(Bytes b) {
        Motion motion;
        if (b.size() < HEADER + 12 || std::memcmp(b.data(), "MTNX", 4) != 0) {
            return motion;
        }
        uint32_t count = get16(b, 8), times = get32(b, HEADER + 4), values = get32(b, HEADER + 8);
        for (uint32_t i = 0; i < count; i++) {
            size_t at = get32(b, HEADER + 12 + 4 * i);
            if (at + 16 > b.size() || (get16(b, at + 4) & 0x8000)) {
                continue;
            }
            Track track{ int(get16(b, at + 8) & 0x7FFF), int(get8(b, at + 1)) - 'E', uint8_t(get8(b, at)), {} };
            uint32_t first = get16(b, at + 10), value = get16(b, at + 12), keys = get16(b, at + 14);
            if (track.axis < 0 || track.axis > 2 || keys == 0) {
                continue;
            }
            // A key is its value and its slopes, or in a track of straight lines (none in this game, a few in the two before
            // it) its value alone.
            const bool lines = get16(b, at + 2) == 0x4954;
            for (uint32_t k = 0; k < keys; k++) {
                size_t v = values + 4 * (size_t(value) + (lines ? 1 : 3) * size_t(k));
                track.keys.push_back({ float(get16(b, times + 2 * (first + k))), f32(b, v), lines ? 0 : f32(b, v + 4),
                    lines ? 0 : f32(b, v + 8) });
            }
            for (uint32_t k = 0; lines && k + 1 < keys; k++) {
                Key& one = track.keys[k];
                const Key& next = track.keys[k + 1];
                one.out = one.in = next.at > one.at ? (next.value - one.value) / (next.at - one.at) : 0;
            }
            motion.tracks.push_back(std::move(track));
        }
        motion.frames = get16(b, 10);
        return motion;
    }

    std::vector<uint8_t> write_motion(const Motion& motion) {
        std::vector<uint8_t> out;
        auto p8 = [&](uint32_t v) { out.push_back(uint8_t(v)); };
        auto p16 = [&](uint32_t v) { p8(v >> 8); p8(v); };
        auto p32 = [&](uint32_t v) { p16(v >> 16); p16(v); };
        auto pad = [&]() { while (out.size() % 4) { p8(0); } };
        auto set32 = [&](size_t at, uint32_t v) {
            for (int i = 0; i < 4; i++) {
                out[at + i] = uint8_t(v >> (24 - 8 * i));
            }
        };
        size_t count = motion.tracks.size();
        out.insert(out.end(), { 'M', 'T', 'N', 'X' });
        p32(0);
        p16(uint32_t(count));
        p16(motion.frames);
        out.resize(HEADER + 4 * (3 + count));
        set32(HEADER, uint32_t(out.size()));
        out.insert(out.end(), count, 0x0D);
        pad();
        // Tracks with the same times share them, as in the game's own files.
        std::map<std::vector<uint32_t>, uint32_t> shared;
        std::vector<uint32_t> firsts, times;
        for (const Track& t : motion.tracks) {
            std::vector<uint32_t> at;
            for (const Key& k : t.keys) {
                at.push_back(uint32_t(std::lround(k.at)));
            }
            auto [found, fresh] = shared.try_emplace(at, uint32_t(times.size()));
            if (fresh) {
                times.insert(times.end(), at.begin(), at.end());
            }
            firsts.push_back(found->second);
        }
        set32(HEADER + 4, uint32_t(out.size()));
        for (uint32_t t : times) {
            p16(t);
        }
        pad();
        set32(HEADER + 8, uint32_t(out.size()));
        std::vector<uint32_t> values;
        uint32_t written = 0;
        for (const Track& t : motion.tracks) {
            values.push_back(written);
            for (const Key& k : t.keys) {
                for (float f : { k.value, k.out, k.in }) {
                    uint32_t v;
                    std::memcpy(&v, &f, 4);
                    p32(v);
                    written++;
                }
            }
        }
        for (size_t i = 0; i < count; i++) {
            const Track& t = motion.tracks[i];
            set32(HEADER + 12 + 4 * i, uint32_t(out.size()));
            p8(t.kind);
            p8('E' + t.axis);
            p16(0x2300);
            p32(motion.frames);
            p16(0x8000 | t.joint);
            p16(firsts[i]);
            p16(values[i]);
            p16(uint32_t(t.keys.size()));
        }
        set32(4, uint32_t(out.size()));
        return out;
    }

    // A model in one moment of a movement: where every joint is and how it is turned, in the model's own space.
    struct Pose {
        std::vector<Vec> at;
        std::vector<Turn> turn;
    };

    struct Local {
        std::vector<Vec> move, turn;
    };

    Pose pose_of(const std::vector<Joint>& joints, const Local& local) {
        Pose pose{ std::vector<Vec>(joints.size()), std::vector<Turn>(joints.size()) };
        for (size_t i = 0; i < joints.size(); i++) { // a joint comes after the one it hangs on
            Turn own = turn_of(local.turn[i]);
            int up = joints[i].parent;
            pose.turn[i] = up < 0 ? own : own * pose.turn[up];
            pose.at[i] = up < 0 ? local.move[i] : local.move[i] * pose.turn[up] + pose.at[up];
        }
        return pose;
    }

    Local standing(const std::vector<Joint>& joints) {
        Local local;
        for (const Joint& j : joints) {
            local.move.push_back(j.move);
            local.turn.push_back(j.turn);
        }
        return local;
    }

    // A mesh with all its corners at one point is never seen (what an item hangs on in a hand): it stands on nothing.
    bool seen(const Joint& joint) {
        return std::any_of(joint.points.begin(), joint.points.end(), [&](const Vec& p) { return p != joint.points[0]; });
    }

    float lowest(const std::vector<Joint>& joints, const Pose& pose) {
        float low = 1e9f;
        for (size_t i = 0; i < joints.size(); i++) {
            if (!seen(joints[i])) continue;
            const Turn& t = pose.turn[i];
            for (const Vec& p : joints[i].points) {
                low = std::min(low, p[0] * t.m[0][1] + p[1] * t.m[1][1] + p[2] * t.m[2][1] + pose.at[i][1]);
            }
        }
        return low == 1e9f ? 0.0f : low;
    }

    // A joint as the body sees it.
    Vec seen_from(const Pose& pose, int body, int joint) {
        return (pose.at[joint] - pose.at[body]) * back(pose.turn[body]);
    }
    Turn turned_from(const Pose& pose, int body, int joint) { return pose.turn[joint] * back(pose.turn[body]); }

    // A hand that hangs down along y, laid out to the side: right along -x, left along x.
    Turn laid_out(bool right) {
        float s = right ? 1.0f : -1.0f;
        return { { { 0, -s, 0 }, { s, 0, 0 }, { 0, 0, 1 } } };
    }

    class Mapper {
    public:
        Mapper(const std::vector<Joint>& from, const Build& from_build, const std::vector<Joint>& to, const Build& to_build)
            : from(from), to(to), f(from_build), t(to_build), rest(standing(to)) {
            from_still = pose_of(from, standing(from));
            to_still = pose_of(to, rest);
            ground = lowest(to, to_still) - lowest(from, from_still);
        }

        Local operator()(const Local& moved, const Local& before) const {
            Pose pose = pose_of(from, moved);
            Local out = rest;
            auto set_turn = [&](int joint, const Turn& turn) { out.turn[joint] = angles_of(turn, before.turn[joint]); };

            set_turn(t.body, turn_of(rest.turn[t.body]) * back(from_still.turn[f.body]) * pose.turn[f.body]);
            follow(set_turn, pose, f.head, t.head);
            limb(out, set_turn, pose, f.right_leg, t.right_leg);
            limb(out, set_turn, pose, f.left_leg, t.left_leg);
            arm(out, set_turn, pose, f.right_arm, t.right_arm, true);
            arm(out, set_turn, pose, f.left_arm, t.left_arm, false);
            if (t.hook >= 0 && f.hook >= 0 && !t.right_arm.empty() && !f.right_arm.empty()) {
                // What it carries is turned as in the other's hand.
                Turn held = turned_from(pose, f.right_arm.back(), f.hook);
                set_turn(t.hook, t.hands_out && !f.hands_out ? held * laid_out(true) : held);
            }

            // As high above the ground as the other, whatever part of either is the lowest: a crouch, a fall and a leap all
            // end where they should.
            out.move[t.body] = rest.move[t.body] + (pose.at[f.body] - from_still.at[f.body]);
            out.move[t.body][1] += lowest(from, pose) + ground - lowest(to, pose_of(to, out));
            return out;
        }

    private:
        template <class Set> void follow(Set& set_turn, const Pose& pose, int source, int joint) const {
            if (source < 0 || joint < 0) {
                return;
            }
            set_turn(joint, turned_from(to_still, t.body, joint) * back(turned_from(from_still, f.body, source)) *
                turned_from(pose, f.body, source));
        }

        // A foot that floats goes where the other's went, by the length of its own leg.
        template <class Set>
        void limb(Local& out, Set& set_turn, const Pose& pose, const std::vector<int>& source,
            const std::vector<int>& joints) const {
            if (source.empty() || joints.empty()) {
                return;
            }
            int foot = joints.back();
            follow(set_turn, pose, source.back(), foot);
            out.move[foot] = rest.move[foot] + (seen_from(pose, f.body, source.back()) -
                seen_from(from_still, f.body, source.back())) * 0.5f;
        }

        template <class Set>
        void arm(Local& out, Set& set_turn, const Pose& pose, const std::vector<int>& source,
            const std::vector<int>& joints, bool right) const {
            if (source.empty() || joints.empty()) {
                return;
            }
            int hand = joints.back();
            auto turned_as = [&](int joint) {
                Turn turn = turned_from(pose, f.body, joint);
                return t.hands_out && !f.hands_out ? back(laid_out(right)) * turn : turn;
            };
            Turn turn = turned_as(source.back());
            if (!t.arms_joined) {
                out.move[hand] = rest.move[hand] + (seen_from(pose, f.body, source.back()) -
                    seen_from(from_still, f.body, source.back())) * 0.6f;
                set_turn(hand, turn);
                return;
            }
            // An arm on its shoulder only turns. One of two parts is as bent as the other's, unless that one's upper part is a
            // stump (Mario's), which says nothing of where the arm points.
            Turn upper = source.size() > 1 && !stump(source) ? turned_as(source.front()) : turn;
            set_turn(joints.front(), (joints.size() > 1 ? upper : turn) * turn_of({ -t.reach, 0, 0 }));
            if (joints.size() > 1) {
                set_turn(hand, turn * back(upper));
            }
        }

        // Whether the upper part of an arm is less than half as long as the rest of it.
        bool stump(const std::vector<int>& arm) const {
            auto length = [](const Vec& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); };
            float rest_of_it = 0;
            for (const Vec& p : from[arm.back()].points) {
                rest_of_it = std::max(rest_of_it, length(p));
            }
            return length(from[arm.back()].move) < 0.5f * rest_of_it;
        }

        const std::vector<Joint>& from;
        const std::vector<Joint>& to;
        const Build& f;
        const Build& t;
        Local rest;
        Pose from_still, to_still;
        float ground;
    };
}

std::vector<Joint> mp3::read_joints(Bytes model) {
    std::vector<Joint> joints;
    Bytes objects = chunk(model, "OBJ1"), points = chunk(model, "VTX1"), faces = chunk(model, "FAC1");
    if (objects.empty() || points.empty() || faces.empty()) {
        return joints;
    }

    std::vector<std::vector<uint32_t>> corners;
    for (uint32_t at : faces_of(faces)) {
        std::vector<uint32_t>& face = corners.emplace_back();
        for (uint32_t k = 0; k < corners_of(get8(faces, at)); k++) {
            face.push_back(get16(faces, at + 1 + CORNER * k));
        }
    }
    float scale = f32(points, 4);
    auto point = [&](uint32_t i) {
        Vec v;
        for (int k = 0; k < 3; k++) {
            v[k] = float(int16_t(get16(points, 8 + 9 * size_t(i) + 2 * k))) * scale;
        }
        return v;
    };

    struct Mesh { uint32_t first, count; };
    std::map<uint32_t, int> groups;
    std::map<uint32_t, Mesh> meshes;
    std::vector<std::vector<uint32_t>> children;
    for (uint32_t i = 0, at = 4; i < get16(objects, 0) && at < objects.size(); i++) {
        uint32_t size = get16(objects, at), type = get8(objects, at + 2), id = get16(objects, at + 3);
        if (type == JOINT) {
            uint32_t count = get16(objects, at + 5), v = at + 7;
            if (count > 64) {
                return {};
            }
            groups[id] = int(joints.size());
            Joint& joint = joints.emplace_back();
            std::vector<uint32_t>& own = children.emplace_back();
            for (uint32_t k = 0; k < count; k++, v += 2) {
                own.push_back(get16(objects, v));
            }
            for (int k = 0; k < 3; k++) {
                joint.move[k] = f32(objects, v + 4 * k);
                joint.turn[k] = f32(objects, v + 12 + 4 * k);
                joint.scale[k] = f32(objects, v + 24 + 4 * k);
            }
        }
        else if (type == MESH) {
            meshes[id] = { get16(objects, at + 6), get16(objects, at + 8) };
        }
        at += 2 + size;
    }
    for (size_t i = 0; i < joints.size(); i++) {
        std::set<uint32_t> used;
        for (uint32_t child : children[i]) {
            if (auto group = groups.find(child); group != groups.end()) {
                if (group->second <= int(i)) {
                    return {};
                }
                joints[group->second].parent = int(i);
            }
            else if (auto mesh = meshes.find(child); mesh != meshes.end()) {
                for (uint32_t k = mesh->second.first; k < mesh->second.first + mesh->second.count && k < corners.size();
                    k++) {
                    used.insert(corners[k].begin(), corners[k].end());
                }
            }
        }
        for (uint32_t p : used) {
            joints[i].points.push_back(point(p));
        }
    }
    return joints;
}

// The joints of the model a movement is made over for that it moves: all of them, but for one that leaves the body alone.
// The games lay such a movement over another (MP1's hammer held over the run in Bash 'n' Cash, arms only), and each joint
// it names is its own, not the other's: with tracks for the legs they stood still as the character ran (#1072 of Mario
// Party Trinity). So it moves the parts it moves of its own model, and no more.
static std::vector<bool> moved_joints(const Motion& motion, const Build& from, const Build& to, size_t count) {
    auto moves = [&](int joint) {
        return std::any_of(motion.tracks.begin(), motion.tracks.end(),
            [&](const Track& t) { return int(t.joint) == joint && t.kind != SCALE; });
    };
    if (moves(from.body)) {
        return std::vector<bool>(count, true);
    }
    std::vector<bool> moved(count, false);
    auto part = [&](const std::vector<int>& source, const std::vector<int>& joints) {
        if (std::any_of(source.begin(), source.end(), moves)) {
            for (int joint : joints) {
                if (joint >= 0 && size_t(joint) < count) {
                    moved[joint] = true;
                }
            }
        }
    };
    part({ from.head }, { to.head });
    part(from.left_arm, to.left_arm);
    part(from.right_leg, to.right_leg);
    part(from.left_leg, to.left_leg);
    // What it carries goes with the hand.
    part(from.right_arm, to.right_arm);
    part(from.right_arm, { to.hook });
    part({ from.hook }, { to.hook });
    return moved;
}

std::vector<uint8_t> mp3::retarget(Bytes file, const std::vector<Joint>& from, const Build& from_build,
    const std::vector<Joint>& to, const Build& to_build) {
    Motion motion = read_motion(file);
    if (motion.tracks.empty() || from.empty() || to.empty()) {
        return {};
    }
    Mapper map(from, from_build, to, to_build);
    std::set<int> times{ 0 };
    for (const Track& t : motion.tracks) {
        for (const Key& k : t.keys) {
            times.insert(int(k.at));
        }
    }

    Local still = standing(from);
    auto sample = [&](float at, const Local& before) {
        Local local = still;
        for (const Track& t : motion.tracks) {
            if (size_t(t.joint) < from.size() && t.kind != SCALE && t.keys.front().at <= at) {
                (t.kind == TURN ? local.turn : local.move)[t.joint][t.axis] = value_at(t.keys, at);
            }
        }
        return map(local, before);
    };

    // A stretch of the movement as the game would play it from its two ends and the slopes there, and how far that is off
    // half way: too far, and it is made of two.
    struct Stretch { int at; Local start, out, in; };
    std::vector<Stretch> stretches;
    constexpr float STEP = 0.02f;
    auto slope = [](const Local& a, const Local& b) {
        Local d = a;
        for (size_t i = 0; i < a.move.size(); i++) {
            d.move[i] = (b.move[i] - a.move[i]) * (1.0f / STEP);
            d.turn[i] = (b.turn[i] - a.turn[i]) * (1.0f / STEP);
        }
        return d;
    };
    auto add = [&](auto& self, int a, int b, const Local& start) -> Local {
        Local out = slope(start, sample(a + STEP, start));
        // Followed in small steps, so angles never jump to another way of saying the same turn.
        Local middle = start, end = start;
        float half = (a + b) * 0.5f;
        for (int i = 1; i <= 8; i++) {
            end = sample(a + (b - a) * i / 8.0f, end);
            if (i == 4) {
                middle = end;
            }
        }
        Local in = slope(sample(b - STEP, end), end);
        float off = 0;
        for (size_t i = 0; i < to.size(); i++) {
            for (int k = 0; k < 3; k++) {
                using Vecs = std::vector<Vec>;
                auto miss = [&](const Vecs& s, const Vecs& e, const Vecs& so, const Vecs& ei, const Vecs& m) {
                    std::vector<Key> keys{ { float(a), s[i][k], so[i][k], ei[i][k] }, { float(b), e[i][k], 0, 0 } };
                    return std::abs(value_at(keys, half) - m[i][k]);
                };
                off = std::max({ off, miss(start.move, end.move, out.move, in.move, middle.move),
                    miss(start.turn, end.turn, out.turn, in.turn, middle.turn) * 0.3f });
            }
        }
        if (off > 1.5f && b - a >= 4) {
            int m = (a + b) / 2;
            return self(self, m, b, self(self, a, m, start));
        }
        stretches.push_back({ a, start, out, in });
        return end;
    };

    Local now = sample(0, standing(to));
    for (auto it = times.begin(); std::next(it) != times.end(); ++it) {
        now = add(add, *it, *std::next(it), now);
    }
    Local none = slope(now, now);
    stretches.push_back({ *times.rbegin(), now, none, none });

    // The game goes from one movement to the next by the angles, not the turns, and an arm that has swung right round is where
    // it began with angles a whole turn on: it would swing back round as the next movement starts (#835 of Mario Party
    // Trinity). So a movement ends, as it starts, with the angles nearest to the model's own. They change half way, where no
    // other movement is mixed in, from one key to another of the same time and the same turn: the game never plays what is
    // between two such keys.
    size_t half = 0;
    for (size_t i = 1; i < stretches.size(); i++) {
        const int middle = *times.rbegin() / 2;
        if (half == 0 || std::abs(stretches[i].at - middle) < std::abs(stretches[half].at - middle)) {
            half = i;
        }
    }

    Motion made;
    made.frames = motion.frames;
    const std::vector<bool> moved = moved_joints(motion, from_build, to_build, to.size());
    for (size_t i = 0; i < to.size(); i++) {
        if (!moved[i]) {
            continue;
        }
        const Said ending = half ? nearest(now.turn[i], to[i].turn) : Said{};
        for (uint8_t kind : { MOVE, TURN }) {
            const bool changes = kind == TURN && !ending.same();
            for (int axis = 0; axis < 3; axis++) {
                Track track{ int(i), axis, kind, {} };
                for (size_t n = 0; n < stretches.size(); n++) {
                    const Stretch& s = stretches[n];
                    auto pick = [&](const Local& l) { return (kind == TURN ? l.turn : l.move)[i][axis]; };
                    Key key{ float(s.at), pick(s.start), pick(s.out), pick(s.in) };
                    if (changes && n == half) {
                        track.keys.push_back({ key.at, key.value, 0, 0 });
                    }
                    if (changes && n >= half) {
                        key = { key.at, ending.value(key.value, axis), ending.slope(key.out, axis),
                            ending.slope(key.in, axis) };
                    }
                    track.keys.push_back(key);
                }
                bool moves = std::any_of(track.keys.begin(), track.keys.end(), [&](const Key& key) {
                    return std::abs(key.value - track.keys[0].value) > 0.02f || std::abs(key.out) > 0.02f ||
                        std::abs(key.in) > 0.02f;
                });
                if (!moves) {
                    track.keys.resize(1);
                    track.keys[0].out = track.keys[0].in = 0;
                }
                made.tracks.push_back(std::move(track));
            }
        }
    }
    return write_motion(made);
}

// MTN1, one for a joint: its number (u16), how many tracks, the frames (u16), then the tracks: a u16 size, 0x0D, the kind,
// the frames (u32), the axis, 0x2354 for curves, how many keys, and each key's time (u16), value and two slopes.
std::vector<uint8_t> mp3::with_own_movement(Bytes model, Bytes file) {
    const Motion motion = read_motion(file);
    const Bytes objects = chunk(model, "OBJ1");
    if (motion.tracks.empty() || objects.empty()) {
        return { model.begin(), model.end() };
    }
    auto put = [](std::vector<uint8_t>& to, uint32_t v, int bytes) {
        while (bytes-- > 0) {
            to.push_back(uint8_t(v >> (8 * bytes)));
        }
    };
    std::vector<uint8_t> movement;
    int joint = 0;
    for (uint32_t i = 0, at = 4; i < get16(objects, 0) && at < objects.size(); i++, at += 2 + get16(objects, at)) {
        if (get8(objects, at + 2) != JOINT) {
            continue;
        }
        std::vector<uint8_t> tracks;
        uint32_t count = 0;
        for (const Track& t : motion.tracks) {
            if (t.joint != joint) {
                continue;
            }
            count++;
            put(tracks, uint32_t(10 + 14 * t.keys.size()), 2);
            put(tracks, 0x0D00 | t.kind, 2);
            put(tracks, motion.frames, 4);
            put(tracks, uint32_t('E' + t.axis), 1);
            put(tracks, 0x2354, 2);
            put(tracks, uint32_t(t.keys.size()), 1);
            for (const Key& k : t.keys) {
                put(tracks, uint32_t(std::lround(k.at)), 2);
                for (float f : { k.value, k.out, k.in }) {
                    uint32_t v;
                    std::memcpy(&v, &f, 4);
                    put(tracks, v, 4);
                }
            }
        }
        joint++;
        if (count == 0) {
            continue;
        }
        movement.insert(movement.end(), { 'M', 'T', 'N', '1' });
        put(movement, uint32_t(5 + tracks.size()), 4);
        put(movement, get16(objects, at + 3), 2);
        put(movement, count, 1);
        put(movement, motion.frames, 2);
        movement.insert(movement.end(), tracks.begin(), tracks.end());
        if (movement.size() % 2) {
            movement.push_back(0);
        }
    }

    // In the place of the one there, which is before the names.
    std::vector<uint8_t> out(model.begin(), model.begin() + MODEL_HEADER);
    for (const Chunk& c : chunks(model, "")) {
        const char* kind = reinterpret_cast<const char*>(&model[c.at - 8]);
        if (std::memcmp(kind, "MTN1", 4) == 0) {
            continue;
        }
        if (std::memcmp(kind, "STRG", 4) == 0) {
            out.insert(out.end(), movement.begin(), movement.end());
        }
        out.insert(out.end(), model.begin() + c.at - 8, model.begin() + c.at + c.size);
        if (out.size() % 2) {
            out.push_back(0);
        }
    }
    for (int i = 0; i < 4; i++) {
        out[4 + i] = uint8_t(uint32_t(out.size() - 8) >> (24 - 8 * i));
    }
    return out;
}

std::vector<Joint> mp3::moved(Bytes file, std::vector<Joint> joints, float at) {
    for (const Track& t : read_motion(file).tracks) {
        if (size_t(t.joint) < joints.size() && t.kind != SCALE) {
            (t.kind == TURN ? joints[t.joint].turn : joints[t.joint].move)[t.axis] = value_at(t.keys, at);
        }
    }
    return joints;
}

std::vector<Placed> mp3::place(const std::vector<Joint>& joints) {
    Pose pose = pose_of(joints, standing(joints));
    std::vector<Placed> out(joints.size());
    for (size_t i = 0; i < joints.size(); i++) {
        out[i].at = pose.at[i];
        std::memcpy(out[i].turn, pose.turn[i].m, sizeof(out[i].turn));
    }
    return out;
}
