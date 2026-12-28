#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string_view>

#include "model_file.h"
#include "models.h"

namespace {
    using Bytes = std::vector<uint8_t>;
    using View = std::span<const uint8_t>;
    using Vec = std::array<float, 3>;
    using namespace mp3;

    void put16(Bytes& b, uint32_t v) {
        b.push_back(uint8_t(v >> 8));
        b.push_back(uint8_t(v));
    }
    void put32(Bytes& b, uint32_t v) {
        put16(b, v >> 16);
        put16(b, v);
    }
    void put_float(Bytes& b, float f) {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        put32(b, v);
    }
    void set16(Bytes& b, size_t at, uint32_t v) {
        if (at + 2 > b.size()) return;
        b[at] = uint8_t(v >> 8);
        b[at + 1] = uint8_t(v);
    }
    float get_float(View b, size_t at) {
        uint32_t v = get32(b, at);
        float f;
        std::memcpy(&f, &v, 4);
        return std::isfinite(f) ? f : 0.0f;
    }

    // The file with some of its chunks others, by their letters.
    Bytes with_chunks(View model, const std::map<std::string_view, Bytes>& changed) {
        Bytes out(model.begin(), model.begin() + std::min(model.size(), MODEL_HEADER));
        for (Chunk c : chunks(model, "")) {
            std::string_view kind(reinterpret_cast<const char*>(&model[c.at - 8]), 4);
            auto it = changed.find(kind);
            View bytes = it == changed.end() ? model.subspan(c.at, c.size) : View(it->second);
            out.insert(out.end(), kind.begin(), kind.end());
            put32(out, uint32_t(bytes.size()));
            out.insert(out.end(), bytes.begin(), bytes.end());
            if (bytes.size() % 2) out.push_back(0);
        }
        set16(out, 4, uint32_t(out.size() - 8) >> 16);
        set16(out, 6, uint32_t(out.size() - 8));
        return out;
    }

    struct Part {
        uint32_t kind, number;
        Bytes bytes; // with its size
    };

    std::vector<Part> objects_of(View list) {
        std::vector<Part> out;
        for (size_t i = 0, at = 4; i < get16(list, 0); i++) {
            size_t size = 2 + get16(list, at);
            if (size < 7 || at + size > list.size()) return {};
            out.push_back({get8(list, at + 2), get16(list, at + 3), Bytes(list.begin() + at, list.begin() + at + size)});
            at += size;
        }
        return out;
    }

    std::vector<uint32_t> on(const Part& joint) {
        std::vector<uint32_t> out;
        for (uint32_t i = 0; i < get16(joint.bytes, 5); i++) out.push_back(get16(joint.bytes, 7 + 2 * i));
        return out;
    }

    // Where in the list a joint is, by its place among the joints. The list's end for none.
    size_t find_joint(const std::vector<Part>& objects, int joint) {
        size_t at = 0;
        for (; at < objects.size(); at++) {
            if (objects[at].kind == JOINT && joint-- == 0) break;
        }
        return at;
    }

    uint32_t dye_colour(uint32_t c, const Dye& d) {
        float r = float(c >> 24), g = float(c >> 16 & 255), b = float(c >> 8 & 255);
        float high = std::max({r, g, b}), low = std::min({r, g, b}), wide = high - low;
        if (wide < 8) return c;
        float hue = high == r ? (g - b) / wide : high == g ? 2 + (b - r) / wide : 4 + (r - g) / wide;
        hue = hue * 60 + (hue < 0 ? 360 : 0);
        if (hue < float(d.first) || hue > float(d.last)) return c;
        // A little of what it was off the middle stays, so its shades do too.
        float to = float(d.to) + (hue - float(d.first + d.last) / 2) * 0.25f;
        uint32_t out = c & 255;
        to = std::fmod(to / 60 + 6, 6.0f);
        const float part[3] = {std::abs(to - 3) - 1, 2 - std::abs(to - 2), 2 - std::abs(to - 4)}; // of red, green, blue
        for (int k = 0; k < 3; k++) {
            out |= uint32_t(std::lround(low + wide * std::clamp(part[k], 0.0f, 1.0f))) << (24 - 8 * k);
        }
        return out;
    }

    // Where a joint is on the one it hangs on.
    size_t place_at(const Part& joint) {
        return 7 + 2 * size_t(get16(joint.bytes, 5));
    }
    // And how it is turned there.
    void set_place(Part& joint, const Vec& at, const Vec& turn) {
        Bytes b;
        for (const Vec& v : {at, turn}) {
            for (float f : v) put_float(b, f);
        }
        std::copy(b.begin(), b.end(), joint.bytes.begin() + place_at(joint));
    }

    Part joint_of(uint32_t number, const std::vector<uint32_t>& on_it, const Vec& at) {
        const uint32_t size = 0x36 + 2 * uint32_t(on_it.size());
        Part p{JOINT, number, {}};
        put16(p.bytes, size);
        p.bytes.push_back(JOINT);
        put16(p.bytes, number);
        put16(p.bytes, uint32_t(on_it.size()));
        for (uint32_t child : on_it) put16(p.bytes, child);
        for (float f : {at[0], at[1], at[2], 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f}) put_float(p.bytes, f);
        p.bytes.resize(2 + size, 0);
        return p;
    }

    // The points with one more, where the joint is whose mesh has it.
    Bytes with_middle(View points) {
        Bytes out(points.begin(), points.end());
        const uint32_t count = get16(points, 0);
        out.resize(8 + 9 * size_t(count));
        set16(out, 0, count + 1);
        out.insert(out.end(), {0, 0, 0, 0, 0, 0, 0, 0, 127});
        return out;
    }

    // One joint more for a model and one mesh, two triangles with their corners in its middle: nothing to see.
    struct Added {
        uint32_t joint, mesh; // their numbers
        Bytes names, faces, points;
        Part shape;
    };

    std::optional<Added> added(View model, const std::vector<Part>& objects, std::string_view joint_name,
        std::string_view mesh_name) {
        View names = chunk(model, "STRG"), faces = chunk(model, "FAC1"), points = chunk(model, "VTX1");
        auto first_mesh = std::find_if(objects.begin(), objects.end(), [](const Part& o) { return o.kind == MESH; });
        const std::vector<uint32_t> starts = faces_of(faces);
        if (first_mesh == objects.end() || starts.empty() || names.size() < 2) return {};

        const uint32_t joint = get16(names, 0), mesh = joint + 1; // an object's number is its name's
        Added a{joint, mesh, {}, Bytes(faces.begin(), faces.end()), with_middle(points), {MESH, mesh, first_mesh->bytes}};
        put16(a.names, joint + 2);
        a.names.insert(a.names.end(), names.begin() + 2, names.begin() + std::min<size_t>(names.size(), 2 + joint));
        a.names.push_back(uint8_t(joint_name.size()));
        a.names.push_back(uint8_t(mesh_name.size()));
        a.names.insert(a.names.end(), names.begin() + std::min<size_t>(names.size(), 2 + joint), names.end());
        a.names.insert(a.names.end(), joint_name.begin(), joint_name.end());
        a.names.insert(a.names.end(), mesh_name.begin(), mesh_name.end());

        set16(a.faces, 0, uint32_t(starts.size() + 2));
        uint32_t like = starts[0];
        for (uint32_t s : starts) {
            uint32_t corners = corners_of(get8(faces, s));
            if (corners && get16(faces, s + 1 + CORNER * corners + 2) == 0xFFFF) { // no texture
                like = s;
                break;
            }
        }
        for (int i = 0; i < 2; i++) {
            a.faces.push_back(TRIANGLE);
            for (int k = 0; k < 3; k++) {
                a.faces.insert(a.faces.end(), faces.begin() + like + 1, faces.begin() + like + 1 + CORNER);
                set16(a.faces, a.faces.size() - CORNER, get16(points, 0));
            }
            size_t end = like + 1 + CORNER * corners_of(get8(faces, like));
            a.faces.insert(a.faces.end(), faces.begin() + end, faces.begin() + end + 5);
        }
        set16(a.shape.bytes, 3, mesh);
        set16(a.shape.bytes, 6, uint32_t(starts.size()));
        set16(a.shape.bytes, 8, 2);
        return a;
    }

    // The model with that, and these for its objects but the mesh.
    Bytes with_added(View model, std::vector<Part> objects, const Added& more) {
        View list = chunk(model, "OBJ1");
        auto camera = std::find_if(objects.begin(), objects.end(), [](const Part& o) { return o.kind == CAMERA; });
        objects.insert(camera, more.shape);
        Bytes all(list.begin(), list.begin() + 4);
        set16(all, 0, uint32_t(objects.size()));
        for (const Part& o : objects) all.insert(all.end(), o.bytes.begin(), o.bytes.end());
        return with_chunks(model, {{"OBJ1", all}, {"STRG", more.names}, {"FAC1", more.faces}, {"VTX1", more.points}});
    }
}

std::vector<uint8_t> mp3::with_hook(View model, int hand, const std::array<float, 3>& at) {
    std::vector<Part> objects = objects_of(chunk(model, "OBJ1"));
    size_t parent = find_joint(objects, hand);
    std::optional<Added> more = added(model, objects, "item_hook_group", "item_hook");
    if (parent == objects.size() || !more) return Bytes(model.begin(), model.end());

    // The first of what hangs on the hand, which the file has last.
    const uint32_t joint = more->joint;
    Bytes& own = objects[parent].bytes;
    set16(own, 0, get16(own, 0) + 2);
    set16(own, 5, get16(own, 5) + 1);
    own.insert(own.begin() + 7, {uint8_t(joint >> 8), uint8_t(joint)});
    std::set<uint32_t> below{objects[parent].number};
    size_t last = parent;
    for (size_t i = parent; i < objects.size(); i++) {
        if (objects[i].kind != JOINT || !below.count(objects[i].number)) continue;
        last = i;
        for (uint32_t child : on(objects[i])) below.insert(child);
    }
    objects.insert(objects.begin() + last + 1, joint_of(joint, {more->mesh}, at));
    return with_added(model, std::move(objects), *more);
}

std::vector<uint8_t> mp3::with_body(View given, const std::vector<int>& with, const std::array<float, 3>& body) {
    const std::vector<Joint> joints = read_joints(given);
    Bytes same(given.begin(), given.end()), model = same;
    if (joints.empty()) return same;
    // What hangs on the body, turned as the first joint is and no other way: that is the turn it has on a body that isn't.
    std::vector<int> limbs;
    for (int i = 1; i < int(joints.size()); i++) {
        if (joints[i].parent != 0 || std::find(with.begin(), with.end(), i) != with.end()) continue;
        limbs.push_back(i);
        model = joined(model, i);
    }
    const std::vector<Placed> placed = place(joints);
    std::vector<Part> objects = objects_of(chunk(model, "OBJ1"));
    std::optional<Added> more = added(model, objects, "atama_group", "karada");
    if (!more || objects[0].kind != JOINT) return same;

    std::set<uint32_t> of_head;
    for (const Part& o : objects) {
        if (o.kind == MESH) of_head.insert(o.number);
    }
    for (int joint : with) {
        const size_t at = find_joint(objects, joint);
        if (at < objects.size()) of_head.insert(objects[at].number);
    }
    std::map<uint32_t, Vec> goes; // by its number, where on the body
    auto from_body = [&](int joint) {
        Vec at = placed[joint].at;
        for (int k = 0; k < 3; k++) at[k] -= body[k];
        return at;
    };
    for (int joint : limbs) goes[objects[find_joint(objects, joint)].number] = from_body(joint);
    std::vector<uint32_t> heads, rest;
    for (uint32_t child : on(objects[0])) (of_head.count(child) ? heads : rest).push_back(child);
    // The head is the last on the body, so it is the first after it in the file.
    rest.push_back(more->joint);
    rest.push_back(more->mesh);

    std::vector<Part> ordered{joint_of(objects[0].number, rest, body), joint_of(more->joint, heads, {})}, others;
    set_place(ordered[1], from_body(0), joints[0].turn);
    for (size_t i = 1; i < objects.size(); i++) {
        Part& o = objects[i];
        const bool on_head = std::find(heads.begin(), heads.end(), o.number) != heads.end();
        if (o.kind == JOINT && goes.count(o.number)) set_place(o, goes[o.number], joints[0].turn);
        (o.kind == JOINT && on_head ? ordered : others).push_back(std::move(o));
    }
    std::move(others.begin(), others.end(), std::back_inserter(ordered));
    Bytes out = with_added(model, std::move(ordered), *more);
    for (size_t i = 2 + with.size(); i < joints.size() + 1; i++) out = joined(out, int(i));
    return out;
}

std::vector<uint8_t> mp3::hidden(View model, Stretch stretch) {
    View faces = chunk(model, "FAC1"), points = chunk(model, "VTX1");
    std::vector<uint32_t> starts = faces_of(faces);
    Bytes changed(faces.begin(), faces.end());
    auto away = [&](uint32_t corner) { // from the mesh's middle
        int far = 0;
        for (int k = 0; k < 3; k++) {
            far += std::abs(int(int16_t(get16(points, 8 + 9 * size_t(get16(faces, corner)) + 2 * k))));
        }
        return far;
    };
    const uint32_t end = std::min<uint32_t>(stretch.first + stretch.count, uint32_t(starts.size()));
    // Every corner of every face at one point: the nearest to the middle.
    uint32_t near = 0;
    for (uint32_t i = stretch.first; i < end; i++) {
        for (uint32_t k = 0; k < corners_of(get8(faces, starts[i])); k++) {
            uint32_t corner = starts[i] + 1 + CORNER * k;
            if (near == 0 || away(corner) < away(near)) near = corner;
        }
    }
    for (uint32_t i = stretch.first; i < end; i++) {
        for (uint32_t k = 0; k < corners_of(get8(faces, starts[i])); k++) {
            set16(changed, starts[i] + 1 + CORNER * k, get16(faces, near));
        }
    }
    return with_chunks(model, {{"FAC1", changed}});
}

std::vector<uint8_t> mp3::without(View model, int joint) {
    std::vector<Part> objects = objects_of(chunk(model, "OBJ1"));
    Bytes out(model.begin(), model.end());
    size_t at = find_joint(objects, joint);
    if (at == objects.size()) return out;
    for (uint32_t child : on(objects[at])) {
        for (const Part& o : objects) {
            if (o.kind == MESH && o.number == child) out = hidden(out, {get16(o.bytes, 6), get16(o.bytes, 8)});
        }
    }
    return out;
}

std::vector<std::array<float, 3>> mp3::points_of(View model, Stretch stretch) {
    View faces = chunk(model, "FAC1"), points = chunk(model, "VTX1");
    std::vector<uint32_t> starts = faces_of(faces);
    const float scale = get_float(points, 4);
    std::vector<Vec> out;
    for (uint32_t i = stretch.first; i < stretch.first + stretch.count && i < starts.size(); i++) {
        for (uint32_t k = 0; k < corners_of(get8(faces, starts[i])); k++) {
            size_t p = 8 + 9 * size_t(get16(faces, starts[i] + 1 + CORNER * k));
            Vec& v = out.emplace_back();
            for (int j = 0; j < 3; j++) v[j] = float(int16_t(get16(points, p + 2 * j))) * scale;
        }
    }
    return out;
}

mp3::Placed mp3::mesh_at(View model, Stretch stretch) {
    constexpr size_t PART = 56;
    View list = chunk(model, "SKL1");
    const size_t count = list.size() < 3 ? 0 : std::min<size_t>(list[2], (list.size() - 3) / PART);
    std::vector<Joint> parts(count);
    std::map<uint32_t, size_t> by_number;
    for (size_t i = 0; i < count; i++) {
        const size_t at = 3 + PART * i, next = get16(list, at + 51);
        for (int k = 0; k < 3; k++) {
            parts[i].move[k] = get_float(list, at + 3 + 4 * k);
            parts[i].turn[k] = get_float(list, at + 15 + 4 * k);
            parts[i].scale[k] = get_float(list, at + 27 + 4 * k);
        }
        if (get16(list, at + 53) && i + 1 < count) parts[i + 1].parent = int(i);
        if (next && i + next < count) parts[i + next].parent = parts[i].parent;
        by_number.emplace(get16(list, at + 1), i);
    }
    for (const Part& o : objects_of(chunk(model, "OBJ1"))) {
        if (o.kind != MESH || stretch.first < get16(o.bytes, 6)) continue;
        if (stretch.first >= get16(o.bytes, 6) + get16(o.bytes, 8)) continue;
        auto it = by_number.find(o.number);
        if (it != by_number.end()) return place(parts)[it->second];
    }
    return Graft().mesh;
}

std::vector<uint8_t> mp3::grafted(View model, Stretch stretch, const Graft& graft) {
    const View other = graft.model;
    View faces = chunk(model, "FAC1"), points = chunk(model, "VTX1"), list = chunk(model, "OBJ1");
    View more_faces = chunk(other, "FAC1"), more_points = chunk(other, "VTX1");
    std::vector<Part> objects = objects_of(list), more_objects = objects_of(chunk(other, "OBJ1"));
    std::vector<uint32_t> starts = faces_of(faces), more_starts = faces_of(more_faces);
    const float scale = get_float(points, 4), more_scale = get_float(more_points, 4);
    const uint32_t end = stretch.first + stretch.count;
    Bytes same(model.begin(), model.end());
    if (objects.empty() || end > starts.size() || scale <= 0) return same;

    // Its colours, materials and textures go after those there, whose numbers they then follow. A texture's number, and
    // its palette's, is its name's.
    struct List {
        View own, more;
        Bytes all;
        uint32_t before;
    };
    auto join = [&](const char* kind) {
        List l{chunk(model, kind), chunk(other, kind), {}, 0};
        l.before = get16(l.own, 0);
        l.all.assign(l.own.begin(), l.own.end());
        if (l.all.empty()) l.all.resize(2, 0);
        set16(l.all, 0, l.before + get16(l.more, 0));
        l.all.insert(l.all.end(), l.more.begin() + std::min<size_t>(2, l.more.size()), l.more.end());
        return l;
    };
    List colours = join("COL1"), materials = join("MAT1"), looks = join("ATR1");
    View names = chunk(model, "STRG"), more_names = chunk(other, "STRG");
    const uint32_t named = get16(names, 0), more_named = get16(more_names, 0);
    if (names.size() < 2 + named || more_names.size() < 2 + more_named) return same;
    Bytes strings;
    put16(strings, named + more_named);
    strings.insert(strings.end(), names.begin() + 2, names.begin() + 2 + named);
    strings.insert(strings.end(), more_names.begin() + 2, more_names.begin() + 2 + more_named);
    strings.insert(strings.end(), names.begin() + 2 + named, names.end());
    strings.insert(strings.end(), more_names.begin() + 2 + more_named, more_names.end());
    for (uint32_t i = 0; i < get16(materials.more, 0); i++) {
        size_t at = 2 + 12 * size_t(materials.before + i);
        for (size_t k : {0, 2, 4, 10}) set16(materials.all, at + k, get16(materials.all, at + k) + colours.before);
    }
    size_t look = std::max<size_t>(looks.own.size(), 2);
    for (uint32_t i = 0; i < get16(looks.more, 0) && look + 12 <= looks.all.size(); i++) {
        if (get16(looks.all, look + 3) != 0xFFFF) {
            set16(looks.all, look + 3, get16(looks.all, look + 3) + colours.before);
        }
        set16(looks.all, look + 10, get16(looks.all, look + 10) + named);
        look += 2 + get16(looks.all, look);
    }

    // Its faces, with their points where they go.
    Bytes new_points(points.begin(), points.end()), new_faces(faces.begin(), faces.begin() + starts[stretch.first]);
    uint32_t point_count = get16(points, 0), count = 0;
    std::map<std::pair<int, uint32_t>, uint32_t> point_of; // by its joint and its number there
    auto turned = [](const Vec& v, const Placed& by, bool back) {
        Vec r{};
        for (int j = 0; j < 3; j++) {
            for (int k = 0; k < 3; k++) r[j] += v[k] * (back ? by.turn[j][k] : by.turn[k][j]);
        }
        return r;
    };
    int joint = -1;
    for (const Part& o : more_objects) {
        if (o.kind != JOINT || ++joint >= int(graft.joints.size()) || !graft.shown[joint]) continue;
        const Placed& placed = graft.joints[joint];
        for (uint32_t child : on(o)) {
            for (const Part& mesh : more_objects) {
                if (mesh.kind != MESH || mesh.number != child) continue;
                for (uint32_t i = get16(mesh.bytes, 6), n = get16(mesh.bytes, 8); n && i < more_starts.size(); i++, n--) {
                    const uint32_t at = more_starts[i], corners = corners_of(get8(more_faces, at));
                    if (corners == 0) continue;
                    const uint32_t tail = at + 1 + CORNER * corners;
                    size_t start = new_faces.size();
                    new_faces.insert(new_faces.end(), more_faces.begin() + at, more_faces.begin() + tail + 5);
                    for (uint32_t k = 0; k < corners; k++) {
                        const size_t corner = start + 1 + CORNER * k;
                        const uint32_t number = get16(new_faces, corner);
                        auto [it, first] = point_of.try_emplace({joint, number}, point_count);
                        if (first) {
                            const size_t p = 8 + 9 * size_t(number);
                            Vec v, n;
                            for (int j = 0; j < 3; j++) {
                                v[j] = float(int16_t(get16(more_points, p + 2 * j))) * more_scale;
                                n[j] = float(int8_t(get8(more_points, p + 6 + j)));
                            }
                            v = turned(v, placed, false);
                            n = turned(turned(n, placed, false), graft.mesh, true);
                            for (int j = 0; j < 3; j++) {
                                v[j] = (v[j] + placed.at[j] - graft.from[j]) * graft.size + graft.to[j] - graft.mesh.at[j];
                            }
                            v = turned(v, graft.mesh, true);
                            for (float f : v) {
                                put16(new_points, uint32_t(std::lround(std::clamp(f / scale, -32767.0f, 32767.0f))));
                            }
                            const float length = std::max(1.0f, std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]));
                            for (float f : n) new_points.push_back(uint8_t(int8_t(std::lround(f * 127 / length))));
                            point_count++;
                        }
                        set16(new_faces, corner, it->second);
                        const uint32_t colour = get16(new_faces, corner + 2);
                        if ((colour & 0xFF) != 0xFF) set16(new_faces, corner + 2, colour + colours.before);
                    }
                    const size_t own = start + 1 + CORNER * corners;
                    set16(new_faces, own, get16(new_faces, own) + materials.before);
                    if (get16(new_faces, own + 2) != 0xFFFF) {
                        set16(new_faces, own + 2, get16(new_faces, own + 2) + looks.before);
                    }
                    count++;
                }
            }
        }
    }
    if (count == 0) return same;
    if (end < starts.size()) new_faces.insert(new_faces.end(), faces.begin() + starts[end], faces.end());
    set16(new_faces, 0, uint32_t(starts.size()) - stretch.count + count);
    set16(new_points, 0, point_count);

    // The meshes have their own faces still.
    Bytes all(list.begin(), list.begin() + 4);
    for (Part& o : objects) {
        if (o.kind == MESH) {
            uint32_t first = get16(o.bytes, 6), many = get16(o.bytes, 8);
            if (first >= end) set16(o.bytes, 6, first - stretch.count + count);
            else if (first <= stretch.first && first + many >= end) set16(o.bytes, 8, many - stretch.count + count);
        }
        all.insert(all.end(), o.bytes.begin(), o.bytes.end());
    }
    Bytes changed = with_chunks(model, {{"OBJ1", all}, {"STRG", strings}, {"FAC1", new_faces}, {"VTX1", new_points},
        {"COL1", colours.all}, {"MAT1", materials.all}, {"ATR1", looks.all}});

    // Its textures after the last there, and its palettes after theirs.
    std::multimap<size_t, const char*> after;
    const size_t last = chunks(changed, "").back().at;
    for (const char* kind : {"BMP1", "PAL1"}) {
        std::vector<Chunk> there = chunks(changed, kind);
        after.emplace(there.empty() ? last : there.back().at, kind);
    }
    Bytes out(changed.begin(), changed.begin() + MODEL_HEADER);
    auto put = [&](View from, Chunk c) {
        out.insert(out.end(), from.begin() + c.at - 8, from.begin() + c.at + c.size);
        if (c.size % 2) out.push_back(0);
        return out.size() - c.size - c.size % 2;
    };
    for (Chunk c : chunks(changed, "")) {
        put(changed, c);
        for (auto [it, stop] = after.equal_range(c.at); it != stop; it++) {
            for (Chunk m : chunks(other, it->second)) {
                const size_t at = put(other, m);
                const bool palette = it->second[0] == 'P';
                set16(out, at, get16(out, at) + named);
                if (!palette && get16(out, at + 2) != 0x0127) set16(out, at + 9, get16(out, at + 9) + named);
            }
        }
    }
    set16(out, 4, uint32_t(out.size() - 8) >> 16);
    set16(out, 6, uint32_t(out.size() - 8));
    return out;
}

std::vector<uint8_t> mp3::joined(View model, int joint) {
    View faces = chunk(model, "FAC1"), points = chunk(model, "VTX1"), list = chunk(model, "OBJ1");
    std::vector<Part> objects = objects_of(list);
    const std::vector<uint32_t> starts = faces_of(faces);
    const std::vector<Joint> joints = read_joints(model);
    const std::vector<Placed> placed = place(joints);
    const float scale = get_float(points, 4);
    const size_t top = find_joint(objects, joint);
    Bytes same(model.begin(), model.end());
    if (joint < 0 || top == objects.size() || size_t(joint) >= joints.size() || starts.empty() || scale <= 0) return same;

    // The meshes, by their number: on which joint each is that hangs there.
    std::map<uint32_t, int> on_joint;
    std::vector<bool> below(joints.size());
    uint32_t whole = 0xFFFF; // the one that all become
    int at = -1;
    for (const Part& o : objects) {
        if (o.kind != JOINT || ++at >= int(joints.size())) continue;
        below[at] = at == joint || (joints[at].parent >= 0 && below[joints[at].parent]);
        if (!below[at]) continue;
        for (uint32_t child : on(o)) {
            for (const Part& mesh : objects) {
                if (mesh.kind != MESH || mesh.number != child) continue;
                on_joint.emplace(child, at);
                if (at == joint && whole == 0xFFFF) whole = child;
            }
        }
    }
    if (whole == 0xFFFF) return same;

    // The space its points are to be in: that of what it hangs on, from where it is.
    Placed space = Graft().mesh;
    if (joints[joint].parent >= 0) space = placed[joints[joint].parent];
    space.at = placed[joint].at;
    auto turned = [](const Vec& v, const Placed& by, bool back) {
        Vec r{};
        for (int j = 0; j < 3; j++) {
            for (int k = 0; k < 3; k++) r[j] += v[k] * (back ? by.turn[j][k] : by.turn[k][j]);
        }
        return r;
    };

    // The others' faces, then its, then two with their corners in the middle for the meshes that are empty now.
    Bytes new_faces(faces.begin(), faces.begin() + starts[0]), new_points(points.begin(), points.end());
    uint32_t count = 0, point_count = get16(points, 0);
    auto put_face = [&](uint32_t i) {
        const size_t start = new_faces.size(), corners = corners_of(get8(faces, starts[i]));
        new_faces.insert(new_faces.end(), faces.begin() + starts[i],
            faces.begin() + std::min(faces.size(), starts[i] + (corners ? 6 + CORNER * corners : 12)));
        count++;
        return start;
    };
    auto range = [&](const Part& mesh) {
        const uint32_t first = std::min<uint32_t>(get16(mesh.bytes, 6), uint32_t(starts.size()));
        return std::pair(first, std::min<uint32_t>(first + get16(mesh.bytes, 8), uint32_t(starts.size())));
    };
    for (Part& o : objects) {
        if (o.kind != MESH || on_joint.count(o.number)) continue;
        const auto [first, end] = range(o);
        set16(o.bytes, 6, count);
        for (uint32_t i = first; i < end; i++) put_face(i);
    }
    const uint32_t its = count;
    const size_t first_of_its = new_faces.size();
    std::map<std::pair<int, uint32_t>, uint32_t> point_of; // by its joint and its number
    for (const Part& o : objects) {
        if (o.kind != MESH || !on_joint.count(o.number)) continue;
        const int from = on_joint[o.number];
        const auto [first, end] = range(o);
        for (uint32_t i = first; i < end; i++) {
            const size_t start = put_face(i);
            for (uint32_t k = 0; k < corners_of(get8(new_faces, start)); k++) {
                const size_t corner = start + 1 + CORNER * k;
                const uint32_t number = get16(new_faces, corner);
                auto [it, added] = point_of.try_emplace({from, number}, point_count);
                if (added) {
                    const size_t p = 8 + 9 * size_t(number);
                    Vec v, n;
                    for (int j = 0; j < 3; j++) {
                        v[j] = float(int16_t(get16(points, p + 2 * j))) * scale;
                        n[j] = float(int8_t(get8(points, p + 6 + j)));
                    }
                    v = turned(v, placed[from], false);
                    for (int j = 0; j < 3; j++) v[j] += placed[from].at[j] - space.at[j];
                    v = turned(v, space, true);
                    n = turned(turned(n, placed[from], false), space, true);
                    for (float f : v) {
                        put16(new_points, uint32_t(std::lround(std::clamp(f / scale, -32767.0f, 32767.0f))));
                    }
                    const float length = std::max(1.0f, std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]));
                    for (float f : n) new_points.push_back(uint8_t(int8_t(std::lround(f * 127 / length))));
                    point_count++;
                }
                set16(new_faces, corner, it->second);
            }
        }
    }
    const uint32_t nothing = count;
    set16(new_points, 0, point_count);
    if (its == nothing) return same;
    if (on_joint.size() > 1) {
        const uint32_t corners = corners_of(new_faces[first_of_its]);
        Bytes like(new_faces.begin() + first_of_its, new_faces.begin() + first_of_its + (corners ? 6 + CORNER * corners : 12));
        for (uint32_t k = 0; k < corners; k++) set16(like, 1 + CORNER * k, point_count);
        new_points = with_middle(new_points);
        point_count++;
        for (int twice = 0; twice < 2; twice++) new_faces.insert(new_faces.end(), like.begin(), like.end());
        count += 2;
    }
    set16(new_faces, 0, count);

    for (Part& o : objects) {
        if (o.kind != MESH || !on_joint.count(o.number)) continue;
        set16(o.bytes, 6, o.number == whole ? its : nothing);
        set16(o.bytes, 8, o.number == whole ? nothing - its : 2);
    }
    // Where it is stays; how it is turned and how big is in its points now.
    Bytes& own = objects[top].bytes;
    const size_t turn = 7 + 2 * size_t(get16(own, 5)) + 12;
    if (turn + 24 > own.size()) return same;
    Bytes still;
    for (float f : {0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f}) put_float(still, f);
    std::copy(still.begin(), still.end(), own.begin() + turn);
    Bytes all(list.begin(), list.begin() + 4);
    for (const Part& o : objects) all.insert(all.end(), o.bytes.begin(), o.bytes.end());
    return with_chunks(model, {{"OBJ1", all}, {"FAC1", new_faces}, {"VTX1", new_points}});
}

namespace {
    // The number of the first mesh on a joint, which is its name's. None: past all of them.
    uint32_t mesh_on(View model, int joint) {
        const std::vector<Part> objects = objects_of(chunk(model, "OBJ1"));
        const size_t at = find_joint(objects, joint);
        if (joint < 0 || at == objects.size()) return 0xFFFF;
        for (uint32_t child : on(objects[at])) {
            for (const Part& o : objects) {
                if (o.kind == MESH && o.number == child) return child;
            }
        }
        return 0xFFFF;
    }
    // Where a name's letters are in the names.
    std::pair<size_t, size_t> letters_of(View names, uint32_t number) {
        const size_t count = get16(names, 0);
        if (number >= count) return {0, 0};
        size_t at = 2 + count;
        for (size_t i = 0; i < number; i++) at += get8(names, 2 + i);
        const size_t length = get8(names, 2 + number);
        return at + length > names.size() ? std::pair<size_t, size_t>{0, 0} : std::pair(at, length);
    }
}

std::string mp3::mesh_name(View model, int joint) {
    View names = chunk(model, "STRG");
    const auto [at, length] = letters_of(names, mesh_on(model, joint));
    return std::string(names.begin() + at, names.begin() + at + length);
}

std::vector<uint8_t> mp3::with_mesh_name(View model, int joint, std::string_view name) {
    View names = chunk(model, "STRG");
    const uint32_t number = mesh_on(model, joint);
    const auto [at, length] = letters_of(names, number);
    if (length == 0 || name.empty() || name.size() > 255) return Bytes(model.begin(), model.end());
    Bytes changed(names.begin(), names.begin() + at);
    changed[2 + number] = uint8_t(name.size());
    changed.insert(changed.end(), name.begin(), name.end());
    changed.insert(changed.end(), names.begin() + at + length, names.end());
    return with_chunks(model, {{"STRG", changed}});
}

std::vector<uint8_t> mp3::scaled(View model, float size) {
    View list = chunk(model, "OBJ1"), points = chunk(model, "VTX1");
    std::vector<Part> objects = objects_of(list);
    if (objects.empty() || points.size() < 8) return Bytes(model.begin(), model.end());
    auto grow = [&](Bytes& b, size_t at) {
        if (at + 4 > b.size()) return;
        Bytes f;
        put_float(f, get_float(b, at) * size);
        std::copy(f.begin(), f.end(), b.begin() + at);
    };
    Bytes corners(points.begin(), points.end()); // all of them by one scale
    grow(corners, 4);
    Bytes all(list.begin(), list.begin() + 4);
    for (Part& o : objects) {
        for (int k = 0; o.kind == JOINT && k < 3; k++) grow(o.bytes, 7 + 2 * size_t(get16(o.bytes, 5)) + 4 * k); // its place
        all.insert(all.end(), o.bytes.begin(), o.bytes.end());
    }
    return with_chunks(model, {{"OBJ1", all}, {"VTX1", corners}});
}

std::vector<uint8_t> mp3::dyed(View model, const Dye& dye) {
    Bytes out(model.begin(), model.end());
    auto change = [&](size_t at) {
        uint32_t c = dye_colour(get32(model, at), dye);
        set16(out, at, c >> 16);
        set16(out, at + 2, c);
    };
    for (Chunk p : chunks(model, "PAL1")) {
        for (size_t at = p.at + 4; at + 4 <= p.at + p.size; at += 4) change(at);
    }
    for (Chunk c : chunks(model, "COL1")) {
        for (size_t at = c.at + 2; at + 4 <= c.at + c.size; at += 4) change(at);
    }
    return out;
}

void mp3::dye(Picture& p, const Dye& dye) {
    for (uint32_t& c : p.rgba) c = dye_colour(c, dye);
}

mp3::Picture mp3::draw_model(View model, const std::vector<Joint>& joints, int top, int w, int h) {
    View faces = chunk(model, "FAC1"), points = chunk(model, "VTX1"), colours = chunk(model, "COL1"),
         materials = chunk(model, "MAT1"), looks = chunk(model, "ATR1");
    std::vector<Part> objects = objects_of(chunk(model, "OBJ1"));
    std::vector<uint32_t> starts = faces_of(faces);
    std::vector<Placed> placed = place(joints);

    // The textures, by the number a face has for it.
    std::map<uint32_t, int> numbers;
    std::vector<Picture> textures;
    for (Chunk c : chunks(model, "BMP1")) {
        numbers[get16(model, c.at)] = int(textures.size());
        textures.push_back(read_texture(model, int(textures.size())));
    }
    std::vector<int> texture_of;
    for (size_t i = 0, at = 2; i < get16(looks, 0) && at < looks.size(); i++) {
        auto it = numbers.find(get16(looks, at + 10));
        texture_of.push_back(it == numbers.end() ? -1 : it->second);
        at += 2 + get16(looks, at);
    }

    // Every face's corners as seen: x to the right, y up, z to who looks.
    struct Corner {
        Vec at;
        float u, v;
    };
    struct Shape {
        std::vector<Corner> corners;
        const Picture* texture;
        uint32_t colour;
    };
    Joint look;
    look.turn = {12, 25, 0};
    const Placed eye = place({look})[0];
    auto turned = [](const Vec& p, const Placed& by) {
        Vec r = by.at;
        for (int j = 0; j < 3; j++) r[j] += p[0] * by.turn[0][j] + p[1] * by.turn[1][j] + p[2] * by.turn[2][j];
        return r;
    };
    std::vector<Shape> shapes;
    const float scale = get_float(points, 4);
    Vec low{1e9f, 1e9f, 0}, high{-1e9f, -1e9f, 0};
    int joint = -1;
    for (const Part& o : objects) {
        if (o.kind != JOINT || ++joint >= int(joints.size())) continue;
        bool shown = top < 0;
        for (int j = joint; j >= 0 && !shown; j = joints[j].parent) shown = j == top;
        if (!shown) continue;
        for (uint32_t child : on(o)) {
            for (const Part& mesh : objects) {
                if (mesh.kind != MESH || mesh.number != child) continue;
                uint32_t first = get16(mesh.bytes, 6);
                uint32_t end = std::min<uint32_t>(first + get16(mesh.bytes, 8), uint32_t(starts.size()));
                for (uint32_t i = first; i < end; i++) {
                    uint32_t count = corners_of(get8(faces, starts[i])), tail = starts[i] + 1 + CORNER * count;
                    if (count == 0) continue;
                    Shape& s = shapes.emplace_back();
                    uint32_t look_of = get16(faces, tail + 2), colour = get16(materials, 2 + 12 * get16(faces, tail));
                    int texture = look_of < texture_of.size() ? texture_of[look_of] : -1;
                    s.texture = texture < 0 || textures[texture].w == 0 ? nullptr : &textures[texture];
                    s.colour = get32(colours, 2 + 4 * colour) | 255;
                    for (uint32_t k = 0; k < count; k++) {
                        uint32_t at = starts[i] + 1 + CORNER * k, p = 8 + 9 * get16(faces, at);
                        Vec v;
                        for (int j = 0; j < 3; j++) v[j] = float(int16_t(get16(points, p + 2 * j))) * scale;
                        v = turned(turned(v, placed[joint]), eye);
                        s.corners.push_back({v, get_float(faces, at + 4), get_float(faces, at + 8)});
                        for (int j = 0; j < 2; j++) low[j] = std::min(low[j], v[j]), high[j] = std::max(high[j], v[j]);
                    }
                }
            }
        }
    }
    if (shapes.empty() || high[0] <= low[0] || high[1] <= low[1]) return {};

    // Drawn three times as big and made smaller, for soft edges.
    constexpr int FINE = 3;
    Picture big(w * FINE, h * FINE);
    std::vector<float> near(big.rgba.size(), -1e9f);
    const float zoom = std::min(big.w / (high[0] - low[0]), big.h / (high[1] - low[1]));
    const float left = (big.w - zoom * (low[0] + high[0])) / 2, foot = (big.h + zoom * (low[1] + high[1])) / 2;
    for (const Shape& s : shapes) {
        for (size_t t = 2; t < s.corners.size(); t++) {
            const Corner* c[3] = {&s.corners[0], &s.corners[t - 1], &s.corners[t]};
            float x[3], y[3];
            for (int k = 0; k < 3; k++) x[k] = left + zoom * c[k]->at[0], y[k] = foot - zoom * c[k]->at[1];
            float all = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
            if (all >= -1e-6f) continue; // its back, or nothing
            Vec a, b;
            for (int k = 0; k < 3; k++) a[k] = c[1]->at[k] - c[0]->at[k], b[k] = c[2]->at[k] - c[0]->at[k];
            Vec n{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
            float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            float light = 0.72f + 0.33f * std::max(0.0f,
                (0.3f * n[0] + 0.6f * n[1] + 0.74f * n[2]) / std::max(length, 1e-6f));
            int x0 = std::max(0, int(*std::min_element(x, x + 3)));
            int x1 = std::min(big.w - 1, int(*std::max_element(x, x + 3)) + 1);
            int y0 = std::max(0, int(*std::min_element(y, y + 3)));
            int y1 = std::min(big.h - 1, int(*std::max_element(y, y + 3)) + 1);
            for (int py = y0; py <= y1; py++) {
                for (int px = x0; px <= x1; px++) {
                    float fx = px + 0.5f - x[0], fy = py + 0.5f - y[0], part[3];
                    part[1] = (fx * (y[2] - y[0]) - (x[2] - x[0]) * fy) / all;
                    part[2] = ((x[1] - x[0]) * fy - fx * (y[1] - y[0])) / all;
                    part[0] = 1 - part[1] - part[2];
                    if (part[0] < -0.001f || part[1] < -0.001f || part[2] < -0.001f) continue;
                    float z = 0, u = 0, v = 0;
                    for (int k = 0; k < 3; k++) z += part[k] * c[k]->at[2], u += part[k] * c[k]->u, v += part[k] * c[k]->v;
                    float& before = near[size_t(py) * big.w + px];
                    if (z <= before) continue;
                    uint32_t colour = s.colour;
                    if (s.texture) {
                        auto texel = [](float f, int size) {
                            return std::clamp(int((f - std::floor(f - 1e-5f)) * size), 0, size - 1);
                        };
                        colour = s.texture->at(texel(u, s.texture->w), texel(v, s.texture->h));
                        if ((colour & 255) < 60) continue;
                    }
                    before = z;
                    uint32_t lit = 255;
                    for (int k = 8; k <= 24; k += 8) lit |= uint32_t(std::min(255.0f, (colour >> k & 255) * light)) << k;
                    big.set(px, py, lit);
                }
            }
        }
    }
    Picture out(w, h);
    draw(out, {0, 0, w, h}, big, {0, 0, big.w, big.h});
    return out;
}
