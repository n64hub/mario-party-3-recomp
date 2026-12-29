// Character mods (src/game/character_mods.cpp loads them and says what one is): where the game reads a file of its
// main file system or a group of its text, a character mod that is on can give its own in the game's one's place.
//
// - DataInfoRead tells where a file is and how big. For a file a mod gives, it tells a place past the game's file's
//   end, the mod's data uncompressed (DECODE_NONE). The directory is the one whose table DataDirInit read last.
// - func_80036448_main does the same for a group of the text of the language the game reads (D_800B1A40_main, the
//   place of that language's text in the game's file).
// - DecodeData, which reads every file and every text group, copies from the mod where the place is past the game's
//   file's end, and otherwise decodes as the game does.
#include "patches.h"
#include "game/data.h"
#include "decode.h"
#include "rom.h"
#include "malloc.h"

#define MOD_DATA 0x10000000 // past any place in a game's file, and past other games' that a program this one is part of
                            // puts after this one's (Mario Party Trinity: up to 0x08000000)

u32 mp3_mod_file(u32 dir, u32 file); // 0: the game's own
u32 mp3_mod_text(u32 strings, u32 group);
s32 mp3_mod_size(u32 place);
void mp3_mod_copy(u32 place, void* dest, s32 len);
void mp3_sign_names(char (*names)[16], s32 type);
s32 mp3_wide_text(const char* text, char* named);

extern u32 D_800B1A40_main; // the text's place in the game's file
extern u32* D_800B1A48_main; // its groups' places

static char wide_line[64];
static char sign_names[8][16]; // the extra characters' names for the game's signs, by the character each one plays as

struct TextGroup {
    u32 bytes;
    s32 size;
    s32 compType;
};

static s32 dir_read_last(void) {
    u32 d;

    for (d = 0; d < DataDirMax; d++) {
        if (DataRomAddr + DataDirTbl[d] == DataFileRomAddr) {
            return d;
        }
    }
    return -1;
}

RECOMP_PATCH void DataInfoRead(EArchiveType type, s32 index, HuFileInfo* info) {
    HuArchive* archiveHeader = &gArchive;
    s32 dir;
    u32 mod;

    if (type == ARCHIVE_CACHED && (dir = dir_read_last()) >= 0 && (mod = mp3_mod_file(dir, index)) != 0) {
        info->bytes = mod;
        info->size = mp3_mod_size(mod);
        info->compType = DECODE_NONE;
        return;
    }
    switch (type) {
        case ARCHIVE_DIRECT:
            info->bytes = DataRomAddr + DataDirTbl[index];
            break;
        case ARCHIVE_CACHED:
            info->bytes = DataFileRomAddr + DataFileTbl[index];
            break;
    }
    dmaRead(info->bytes, (u8*)archiveHeader, 16);
    info->bytes += 8;
    info->size = archiveHeader->count;
    info->compType = archiveHeader->offsets[0];
}

RECOMP_PATCH void func_80036448_main(s32 group, struct TextGroup* out) {
    struct TextGroup* header;
    u32 mod = mp3_mod_text(D_800B1A40_main, group);

    if (mod != 0) {
        out->bytes = mod;
        out->size = mp3_mod_size(mod);
        out->compType = DECODE_NONE;
        return;
    }
    header = HuMemMemoryAllocPerm(16);
    out->bytes = D_800B1A40_main + D_800B1A48_main[group];
    dmaRead(out->bytes, (u8*)header, 16);
    out->bytes += 8;
    out->size = header->bytes; // the group's first word is its size, the second its compression
    out->compType = header->size;
    HuMemMemoryFreePerm(header);
}

RECOMP_PATCH void DecodeData(u32 src, void* dest, s32 len, EDecodeType decodeType) {
    DecodeStruct decodeStruct;
    DecodeStruct* decodePtr = &decodeStruct;

    if (src >= MOD_DATA) {
        mp3_mod_copy(src, dest, len);
        return;
    }
    decodeStruct.src = src;
    decodeStruct.dest = (u8*)dest;
    decodeStruct.len = len;
    decodeStruct.chunkLen = 1024;
    switch (decodeType) {
        case DECODE_NONE:
            HuDecodeNone(decodePtr);
            break;
        case DECODE_LZ:
            HuDecodeLZ(decodePtr);
            break;
        case DECODE_SLIDE:
            HuDecodeSlide(decodePtr);
            break;
        case DECODE_FSLIDE:
        case DECODE_FSLIDE_2:
            HuDecodeFslide(decodePtr);
            break;
        case DECODE_RLE:
            HuDecodeRLE(decodePtr);
            break;
        default:
            break;
    }
}

// us.toml's hook as the game makes a sign of a type, "LUIGI WON!" as well: the names it can have on it.
void signs_name(s32 type) {
    mp3_sign_names(sign_names, type);
}

// us.toml's hooks where the game reads a text of its own in wide letters: the text, with an extra character's name where
// it begins with the name of the one they play as ("LUIGI LOST!" after Game Guy's games).
const char* wide_text(const char* text) {
    return mp3_wide_text(text, wide_line) ? wide_line : text;
}
