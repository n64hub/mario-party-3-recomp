#ifndef ENGINE_NAMES_H
#define ENGINE_NAMES_H

// Mario Party 3's names for what lib/mario-party-engine's patches use (its README lists them).

#include "game/process.h"
#include "malloc.h"

// The game's static UnlinkProcess (src/process.c), named in syms/ by its ROM address as N64Recomp names a static.
void UnlinkProcess_0004F7C8(Process** root, Process* process);

extern Process* top_process;
extern Process* current_process;
extern s16 process_count;
extern u32 sPrcSleepLoc;

#define PRC_SYS_INIT HuPrcSysInit
#define PRC_CHILD_WAIT HuPrcChildWait
#define PRC_END HuPrcExit
#define PRC_UNLINK UnlinkProcess_0004F7C8
#define PRC_HEAP_FREE HuMemMemoryFreePerm
#define PRC_TOP top_process
#define PRC_CURRENT current_process
#define PRC_COUNT process_count
#define PRC_SLEEP_LOC sPrcSleepLoc

// The controllers' setup and what it uses.
#include "pad.h"
void SetAutoReadController(void);

#define PAD_INIT InitController
#define PAD_INIT_SI _InitController
#define PAD_REQUEST RequestSIFunction
#define PAD_REQUEST_T unkMesg
#define PAD_AUTO_READ SetAutoReadController
#define PAD_AUTO_READING D_800ABF9C_main
#define PAD_STICK_LIMIT SetStickValueLimit
#define PAD_LOCK D_800ABFA0_main
#define PAD_LOCK_MESG D_800ABFB8_main
#define PAD_CONTROLLERS gNumOfControllers

// The swap-chain thread's tasks (src/graphics.c), and the microcodes in the table main.c gives it (D_800A125C_main):
// 0 F3DEX2, 1 F3DEX2.NoN and 2 F3DLX2.Rej, the 3D's, then S2DEX2 and L3DEX2. Of the 3D's, only F3DEX2 clips at the
// near plane: a Rej microcode's reject box has no near plane (RT64_REJ_WITHOUT_NEAR_CLIP in CMakeLists.txt).
extern OSMesgQueue gSwapChainMesgQueue;
extern s16 gSwapChainMesgTotal;
void* func_8000EF10_main(void); // the ring's next graphicsMessage (src/graphics.c)

#define GFX_TASK_SEND func_8000EF64_main
#define GFX_TASK_NEXT func_8000EF10_main
#define GFX_TASK_QUEUE gSwapChainMesgQueue
#define GFX_TASK_COUNT gSwapChainMesgTotal
#define GFX_TASK_3D(ucode) ((ucode) <= 2)
#define GFX_TASK_NEAR_CLIP(ucode) ((ucode) == 0)

#endif
