// The RESULTS after a minigame (mgresultboard) draws the 1st to 4th rank boxes with the models of files 0x180003 and
// 0x180004, whose texture coordinates reach 1.0 at the boxes' bottom edge: filtered above the console's resolution,
// that row blended in the texture's first one, a thin row of coloured specks under each box's bevel. Each model's
// coordinates, from 0x2BE to 0x32E after its "FAC1" block at 0x2B6, are read at 47/48 in place of 1.0, a texel's
// worth inside the edge.
//
// us.toml's hook in DataRead, after it has decoded a file (DataDecode's return, with the file's number in s0), calls
// mp3_rank_boxes_read. DataRead itself is left as the game has it: replacing it with a patch would drop us.toml's hook at
// its start (Character Models), since a patched function's hooks are compiled into the code the patch replaces.

#include <cstdint>

#include "recomp.h"

namespace {
    // DataDirInit's state: the file system's place in ROM, its directories' offsets, and the one a file is read from.
    constexpr gpr DATA_ROM_ADDR = (gpr)(int32_t)0x800ABFC0;
    constexpr gpr DATA_DIR_TBL = (gpr)(int32_t)0x800ABFC8;
    constexpr gpr DATA_FILE_ROM_ADDR = (gpr)(int32_t)0x800ABFCC;

    constexpr uint32_t RESULTS_DIR = 0x18;
    constexpr uint32_t FAC1_MAGIC = 0x46414331; // "FAC1"
    constexpr uint32_t FLOAT_ONE = 0x3F800000; // 1.0f
    constexpr uint32_t UV_INSET = 0x3F7AAAAB; // 47/48

    uint32_t read_u32(uint8_t* rdram, gpr at) {
        return ((uint32_t)MEM_BU(0, at) << 24) | ((uint32_t)MEM_BU(1, at) << 16) | ((uint32_t)MEM_BU(2, at) << 8) |
            (uint32_t)MEM_BU(3, at);
    }

    void write_u32(uint8_t* rdram, gpr at, uint32_t value) {
        MEM_B(0, at) = (int8_t)(value >> 24);
        MEM_B(1, at) = (int8_t)(value >> 16);
        MEM_B(2, at) = (int8_t)(value >> 8);
        MEM_B(3, at) = (int8_t)value;
    }
}

extern "C" void mp3_rank_boxes_read(uint8_t* rdram, gpr data, gpr file) {
    if (data == 0 || ((uint32_t)file != 3 && (uint32_t)file != 4)) {
        return;
    }
    gpr dir = (gpr)(int32_t)MEM_W(0, DATA_DIR_TBL);
    if ((uint32_t)MEM_W(0, DATA_FILE_ROM_ADDR) != (uint32_t)MEM_W(0, DATA_ROM_ADDR) + (uint32_t)MEM_W(RESULTS_DIR * 4, dir)) {
        return;
    }
    if (read_u32(rdram, data + 0x2B6) != FAC1_MAGIC) {
        return;
    }
    for (gpr at = data + 0x2BE; at <= data + 0x32E; at++) {
        if (read_u32(rdram, at) == FLOAT_ONE) {
            write_u32(rdram, at, UV_INSET);
        }
    }
}
