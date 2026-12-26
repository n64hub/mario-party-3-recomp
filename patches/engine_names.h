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

// The message boxes (src/window.c's TextWindow) for patches/window_text.c's: WINDOWS_MAX slots at D_800CC69C_main, a
// box's slot free at -1 in unk5E (its sprite group, unk_6C, left there when it ends), the array there while the window
// system is (D_800A2150_main, set as func_8005A6B0_main makes it). Its text is member 1 of the group; HuSprAttrReset and
// HuSprAttrSet show and hide a sprite (patches/window_text.c's).
#include "game/window.h"
#include "game/sprite.h"
extern u8 D_800A2150_main;

#define WINDOW_TEXT_WINDOWS WINDOWS_MAX
#define WINDOW_TEXT_READY (D_800A2150_main != 0 && D_800CC69C_main != NULL)
#define WINDOW_TEXT_LIVE(i) (D_800CC69C_main[i].unk5E != -1)
#define WINDOW_TEXT_GROUP(i) (D_800CC69C_main[i].unk_6C)
#define WINDOW_TEXT_FIRST 1
#define WINDOW_TEXT_LAST 1
#define WINDOW_TEXT_ATTR(g, m) (HuSprGrpData[g]->members[m]->unk_5C)
#define WINDOW_TEXT_HEIGHT(g, m) (HuSprGrpData[g]->members[m]->unk_54)
#define WINDOW_TEXT_SHOW(g, m) HuSprAttrReset(g, m, 0x8000)
#define WINDOW_TEXT_HIDE(g, m) HuSprAttrSet(g, m, 0x8000)

// The sound's end at a scene change, for patches/sound_end.c: the game's sound thread, the queue its tasks are answered
// on, its synthesizer (libaudio's ALGlobals) and what closes it, and what puts the sound on and off the scheduler's
// list for retraces, with the scheduler at 0x64 in the sound's setup.
extern OSThread D_800AB7F0_main;
extern OSMesgQueue D_800AB9D8_main;
extern u8 D_800ABA10_main[];
void func_8006B764_main(void* synth);
void func_80008CC0_main(void* scheduler, s32 off);

#define SOUND_END func_8000870C_main
#define SOUND_THREAD D_800AB7F0_main
#define SOUND_DONE D_800AB9D8_main
#define SOUND_SYNTH D_800ABA10_main
#define SOUND_SYNTH_CLOSE func_8006B764_main
#define SOUND_RETRACES func_80008CC0_main
#define SOUND_SCHEDULER 0x64

#endif
