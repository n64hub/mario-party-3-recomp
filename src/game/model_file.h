#ifndef __MP3_MODEL_FILE_H__
#define __MP3_MODEL_FILE_H__

#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

// What a model file is made of. "FORM", a u32 length and "HBIN", then chunks: four letters, a u32 length and the bytes, up
// to an even place. MODE, OBJ1 (its joints, meshes and cameras), COL1 (colours), MAT1 (materials), ATR1 (which texture),
// VTX1 (points), FAC1 (faces), BMP1 (a texture each), PAL1 (a palette each), MTN1 (its own movement, one for a joint that
// has any) and STRG (names). A model with no joints has SKL1, its skeleton: a u16, how many parts, and for each of them 56
// bytes: a 1, its mesh's number, where it is, how it is turned and its scale (floats), 12 bytes, how many parts on the next
// one is that hangs where it does (u16, 0 for none), whether the part after it hangs on it (u16), and a byte.
namespace mp3 {
    // Out of range reads as 0, so a file that is cut short gives a wrong picture and never a crash.
    inline uint32_t get8(std::span<const uint8_t> b, size_t at) { return at < b.size() ? b[at] : 0; }
    inline uint32_t get16(std::span<const uint8_t> b, size_t at) { return get8(b, at) << 8 | get8(b, at + 1); }
    inline uint32_t get32(std::span<const uint8_t> b, size_t at) { return get16(b, at) << 16 | get16(b, at + 2); }

    constexpr size_t MODEL_HEADER = 12;

    struct Chunk {
        size_t at, size; // of its bytes
    };

    // The chunks of a kind, in order; every one for "".
    inline std::vector<Chunk> chunks(std::span<const uint8_t> b, const char* kind) {
        std::vector<Chunk> out;
        for (size_t at = MODEL_HEADER; at + 8 <= b.size();) {
            size_t size = get32(b, at + 4);
            if (size > b.size() - at - 8) break;
            if (kind[0] == 0 || std::memcmp(&b[at], kind, 4) == 0) out.push_back({at + 8, size});
            at += 8 + size + (size & 1);
        }
        return out;
    }

    // The first one's bytes.
    inline std::span<const uint8_t> chunk(std::span<const uint8_t> b, const char* kind) {
        std::vector<Chunk> all = chunks(b, kind);
        return all.empty() ? std::span<const uint8_t>() : b.subspan(all[0].at, all[0].size);
    }

    // OBJ1: a u16 count and a 1, then the objects: a u16 size, a type and its number (u16, its name's in STRG).
    // - a joint: a u16 count of what hangs on it and their numbers, then floats: where it is, how it is turned, its scale.
    // - a mesh: 0x36, its first face and how many (u16).
    enum Object : uint8_t { MESH = 0x3A, JOINT = 0x3D, CAMERA = 0x61 };
    // FAC1: a u16 count and 6 bytes, then the faces: how many corners, 12 bytes for each (its point, its normal or colour,
    // and where in the texture it is, two floats), its material and texture (u16, 0xFFFF for none) and a byte.
    enum Face : uint8_t { TRIANGLE = 0x16, QUAD = 0x35 };
    constexpr uint32_t CORNER = 12;

    inline uint32_t corners_of(uint32_t kind) {
        return kind == TRIANGLE ? 3 : kind == QUAD ? 4 : 0;
    }

    // MTN1: a joint's number (u16), how many tracks, how many frames (u16), then the tracks: a u16 size, 0x0D, what it moves,
    // the frames (u32), the axis ('E' to 'G'), "#T" or "IT", how many keys, and for each its frame (u16), its value and,
    // with "#T", its slopes before and after (floats).
    enum Track : uint8_t { TRACK_MOVE = 0x17, TRACK_SCALE = 0x1B, TRACK_TURN = 0x4C };

    // Where each face starts in FAC1.
    inline std::vector<uint32_t> faces_of(std::span<const uint8_t> faces) {
        std::vector<uint32_t> out;
        for (uint32_t i = 0, at = 8; i < get16(faces, 0) && at < faces.size(); i++) {
            uint32_t corners = corners_of(get8(faces, at));
            out.push_back(at);
            at += corners ? 6 + CORNER * corners : 12;
        }
        return out;
    }
}

#endif
