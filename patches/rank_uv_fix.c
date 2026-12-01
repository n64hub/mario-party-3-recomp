#include "patches.h"
#include "game/data.h"

#define FAC1_MAGIC 0x46414331u // "FAC1"
#define FLOAT_ONE  0x3F800000u // 1.0f
#define UV_INSET   0x3F7AAAABu // 47/48 (~0.9792f)

static void write_be_u32(u8* dst, u32 val) {
    dst[0] = (u8)(val >> 24);
    dst[1] = (u8)(val >> 16);
    dst[2] = (u8)(val >> 8);
    dst[3] = (u8)(val);
}

static u32 read_be_u32(const u8* src) {
    return ((u32)src[0] << 24) | ((u32)src[1] << 16) | ((u32)src[2] << 8) | (u32)src[3];
}

RECOMP_PATCH void* DataRead(s32 dirAndFile) {
    u32 dir = (u32)dirAndFile >> 16;
    u32 file = (u32)dirAndFile & 0xFFFF;

    if (dir < DataDirMax) {
        DataDirInit(ARCHIVE_DIRECT, dir);

        if (file < DataFileMax) {
            void* ret = DataDecode(ARCHIVE_CACHED, file);

            // Fix bottom-edge UV wrap bleeding on the mgresultboard Rank boxes (0x180003, 0x180004).
            // Pulling 1.0f UVs slightly inward prevents bilinear filtering from sampling row 0.
            if ((dirAndFile == 0x180003 || dirAndFile == 0x180004) && ret != NULL) {
                u8* buf = (u8*)ret;
                if (read_be_u32(buf + 0x2B6) == FAC1_MAGIC) {
                    for (u32 off = 0x2BE; off <= 0x32E; off++) {
                        if (read_be_u32(buf + off) == FLOAT_ONE) {
                            write_be_u32(buf + off, UV_INSET);
                        }
                    }
                }
            }

            return ret;
        }
    }

    return NULL;
}
