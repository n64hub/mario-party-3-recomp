#ifndef __PATCHES_H__
#define __PATCHES_H__

// What every patch includes: the sections N64Recomp reads a patch's role from, the natives (syms.ld) and the decomp's
// headers.

#define RECOMP_EXPORT __attribute__((section(".recomp_export")))
#define RECOMP_PATCH __attribute__((section(".recomp_patch")))
#define RECOMP_FORCE_PATCH __attribute__((section(".recomp_force_patch")))
// Game state a patch keeps in a static: patches.ld puts it first in the patches' memory, 0x80801000, where online
// play's checker compares it between PCs and a repair mends it with the game's memory (src/game/netplay.cpp, the
// engine's hooks().patch_state). Without it a static that parted came back after every repair. Only what the game's
// own frames decide, the same on every PC; never what is this PC's own (its controllers, its window, its drawing).
#define NETPLAY_STATE __attribute__((section(".netplay_state")))
#define RECOMP_DECLARE_EVENT(func)                                                          \
    _Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \"-Wunused-parameter\"") \
        __attribute__((noinline, weak, used, section(".recomp_event"))) void func {         \
    }                                                                                       \
    _Pragma("GCC diagnostic pop")

// libultra functions the runtime reimplements are called by their _recomp names (syms.ld).
#define osRecvMesg osRecvMesg_recomp
#define osEPiStartDma osEPiStartDma_recomp
#define osDestroyThread osDestroyThread_recomp

#include "common.h"

// The game's natives (src/game/recomp_api.cpp; process.c declares the scheduler's).
void recomp_load_overlays(u32 rom, void* ram, u32 size);

#endif
