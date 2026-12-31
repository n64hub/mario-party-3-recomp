// Online play: the game's half of the engine's netplay (lib/mario-party-engine/src/netplay/engine_native.h says how a
// game hooks in; src/game/netplay.cpp is this game's C++ half: the noise list, the dynamic noise, the settings).
//
// Once a game frame the main loop (src/main.c) calls func_8004D7D8_main, which takes the frame's facts
// (patches/frame_facts.c), and then FlushController, which folds the controller readings that came in since the last
// frame into what the game reads. Here FlushController hands this PC's readings and facts to the engine
// (mp_netplay_flush), which agrees on them with the other PCs and gives back every PC's: the controllers by game port,
// and the facts joined. The game then folds those, exactly two readings a frame, so every PC sees the same controllers
// on the same frame. With netplay off the engine gives nothing back and FlushController is the game's.
//
// The controller thread puts one reading of the four ports into the ring D_800ABE40_main[8][4] every screen refresh
// (src/pad.c _ReadController). The game's FlushController (asm in the decomp) runs UpdateController once for each
// reading waiting, usually 2 but as many as came in, and folds them: "just pressed" (D_800D5558_main) and auto-repeat
// presses (D_800D1244_main) OR'd, the sticks added up (D_800D056A_main, D_800D1382_main), each reading's stick in an
// 8-reading history (D_800CE2D0_main, D_800D5418_main) and the count in D_800D5542_main. UpdateController does the rest.
//
// Ported from drwienerful's online play for this game (github.com/drwienerful/mario-party-3-online,
// mods/netplay/src/mod.c: take_local_readings, put_agreed_readings, FlushController, noise_mask), Copyright (C) 2026
// drwienerful, GPL-3.0; the functions of the game rewritten here are from its disassembly, as there.

#include "patches.h"
#include "pad.h"
#include "variables.h"

// The engine's native (engine_native.h) and this game's (src/game/netplay.cpp), syms.ld.
u32 mp_netplay_flush(u32* io);
void mp3_netplay_noise_mask(u32 mask);
u32 mp3_netplay_facts_age(void);
u32 mp3_netplay_test_buttons(void);
// patches/process.c (the engine's): a process about to sleep zeroes its stack below its stack pointer.
extern u32 prc_zero_dead_stack;
// patches/frame_facts.c.
u32 frame_facts_here(void);
void frame_facts_agreed(u32 agreed, u32 age);
// patches/match_party.c.
void match_party_frame(void);

extern u8 D_800CE2D0_main[4 * 8];
extern u8 D_800D5418_main[4 * 8];
extern s16 D_800D5542_main;

#define PORTS 4
#define RING 8
// Readings a frame online: the game's usual two (a game frame is two screen refreshes).
#define READS 2
// mp_netplay_flush's io: the facts, then READS readings for each port, then each port's error byte.
#define IO_FACTS 0
#define IO_READ(p, r) (1 + (p) * READS + (r))
#define IO_ERR(p) (1 + PORTS * READS + (p))
#define IO_WORDS (1 + PORTS * READS + PORTS)
// A port's error with no controller in it.
#define NO_CONTROLLER 8
#define NEVER 0xFFFFFFFFu

// FlushController's calls, from boot: the same on every PC in step.
NETPLAY_STATE static u32 frame;
// This PC's latest reading of each port and its error, used again on a frame no reading came in.
static u32 last_read[PORTS];
static u32 last_err[PORTS] = {NO_CONTROLLER, NO_CONTROLLER, NO_CONTROLLER, NO_CONTROLLER};
// How many of its readings the frame takes: kept here, not on the stack, as it is this PC's and no part of the game (a
// frame run again, the engine's docs/netplay-rollback.md, would come back with another count).
static s32 taken;

// A reading as one word: buttons << 16 | stick x << 8 | stick y.
static u32 pack(const OSContPad* pad) {
    return ((u32)pad->button << 16) | ((u32)(u8)pad->stick_x << 8) | (u8)pad->stick_y;
}

// This PC's waiting readings in io, left in the ring (offline the game takes them as ever): its last READS (the last
// one again, or last frame's, when fewer came in), with the buttons of any older ones OR'd into the first, so a quick
// press isn't lost. Gives how many there were, for take_local_readings. The controller thread only adds readings
// while fewer than RING wait (src/pad.c _ReadController), so those stay where they are until taken.
static s32 look_at_local_readings(u32* io) {
    u32 got[RING][PORTS];
    s32 n, k, p, start;

    osRecvMesg(&D_800ABFA0_main, NULL, OS_MESG_BLOCK);
    n = D_800ABF80_main;
    if (n > RING) {
        n = RING;
    }
    for (k = 0; k < n; k++) {
        OSContPad* pads = &D_800ABE40_main[((D_800ABF82_main + k) & (RING - 1)) * PORTS];
        for (p = 0; p < PORTS; p++) {
            got[k][p] = pack(&pads[p]);
            if (k == n - 1) {
                last_err[p] = pads[p].errno;
            }
        }
    }
    osSendMesg(&D_800ABFA0_main, NULL, OS_MESG_BLOCK);

    start = n - READS;
    for (p = 0; p < PORTS; p++) {
        for (k = 0; k < READS; k++) {
            if (start + k >= 0) {
                last_read[p] = got[start + k][p];
            }
            io[IO_READ(p, k)] = last_read[p];
        }
        for (k = 0; k < start; k++) {
            io[IO_READ(p, 0)] |= got[k][p] & 0xFFFF0000u;
        }
        io[IO_ERR(p)] = last_err[p];
    }
    return n;
}

// Online: takes the `taken` readings look_at_local_readings gave out of the ring, and puts the agreed readings in
// front of whatever came in since, so the next READS UpdateController calls take them.
static void take_local_readings(const u32* io) {
    s32 k, p, slot;

    osRecvMesg(&D_800ABFA0_main, NULL, OS_MESG_BLOCK);
    D_800ABF82_main = (D_800ABF82_main + taken) & (RING - 1);
    D_800ABF80_main -= taken;
    if (D_800ABF80_main > RING - READS) {
        // Too many came in while waiting for the other PCs: the oldest go (they are only this PC's).
        s32 drop = D_800ABF80_main - (RING - READS);
        D_800ABF82_main = (D_800ABF82_main + drop) & (RING - 1);
        D_800ABF80_main -= drop;
    }
    slot = (D_800ABF82_main - READS) & (RING - 1);
    D_800ABF82_main = slot;
    D_800ABF80_main += READS;
    for (k = 0; k < READS; k++) {
        OSContPad* pads = &D_800ABE40_main[((slot + k) & (RING - 1)) * PORTS];
        for (p = 0; p < PORTS; p++) {
            u32 r = io[IO_READ(p, k)];
            pads[p].button = (u16)(r >> 16);
            pads[p].stick_x = (s8)(r >> 8);
            pads[p].stick_y = (s8)r;
            pads[p].errno = (u8)io[IO_ERR(p)];
        }
    }
    osSendMesg(&D_800ABFA0_main, NULL, OS_MESG_BLOCK);
}

// Online: the match's count of controllers, the ports a player plays (the agreed errors), counted as _InitController
// (src/pad.c) counts the ports at boot. The game keeps the boot's count in gNumOfControllers, and the party's setup
// offers a player for each: a PC that booted with one controller offered one player in a match of four (np_test, four
// seats: every other player the computer's), and PCs that booted with different counts would differ from the first
// frame. Set every agreed frame, so it follows the match (a player who leaves, a seat taken).
static s16 match_controllers(const u32* io) {
    s16 count = 0;
    s32 p, k;

    for (p = 0; p < PORTS; p++) {
        if ((io[IO_ERR(p)] & NO_CONTROLLER) == 0) {
            count++;
        }
    }
    return count;
}

// ---- The board backgrounds' tile loaders ----
// A board (shared_board) and a duel board (name_81) unpack their background's tiles on two threads of their own
// (patches/background.c, patches/duel_background.c), whose stacks, queues and slots are overlay memory the threads
// write at real-time moments: noise while a loader runs, real data of other overlays otherwise. The desync checker's
// noise mask says which loader runs (bit 0 a board's, bit 1 a duel board's: noise.txt's when=0 and when=1 ranges, in
// src/game/netplay.cpp): from its start until it is stopped, and 60 frames past its last drain or its stop (the game
// can stop drawing the background a while, an event scene over the board, while the threads still finish tiles).
// The game's code starts, drains and stops them, so the mask is the same on every PC.
NETPLAY_STATE static u32 loader_alive[2];
NETPLAY_STATE static u32 loader_seen[2] = {NEVER, NEVER};

void netplay_loader_started(s32 loader) {
    loader_alive[loader] = 1;
    loader_seen[loader] = frame;
}

void netplay_loader_drained(s32 loader) {
    loader_seen[loader] = frame;
}

void netplay_loader_stopped(s32 loader) {
    loader_alive[loader] = 0;
    loader_seen[loader] = frame;
}

static u32 noise_mask(void) {
    u32 mask = 0;
    s32 i;

    for (i = 0; i < 2; i++) {
        if (loader_alive[i] || (loader_seen[i] != NEVER && frame - loader_seen[i] <= 60)) {
            mask |= 1u << i;
        }
    }
    return mask;
}

// @recomp This PC's readings and facts to the engine, and every PC's back, online; then the game's folding of them.
RECOMP_PATCH s16 FlushController(void) {
    u32 io[IO_WORDS];
    u16 pressed[PORTS], repeat[PORTS];
    s32 most = RING;
    s16 n = 0;
    s32 p, k;
    u32 test;

    taken = look_at_local_readings(io);
    io[IO_FACTS] = frame_facts_here();
    mp3_netplay_noise_mask(noise_mask());
    if (mp_netplay_flush(io) != 0) {
        prc_zero_dead_stack = 1;
        // A test's Start on a minigame's instructions (src/game/netplay.cpp, test_start_buttons): every port's agreed
        // readings replaced, alone (bit 31) so the emulated pads' other buttons don't start a practice. The agreed
        // ones, not this PC's: those play an input delay later, and a random A or Z sent in the frames before the
        // instructions came up started a practice on them. The screen is the game's, the same on every PC this
        // frame, so every PC replaces the same readings.
        test = mp3_netplay_test_buttons();
        if (test & 0x80000000u) {
            for (p = 0; p < PORTS; p++) {
                for (k = 0; k < READS; k++) {
                    io[IO_READ(p, k)] = (test & 0xFFFFu) << 16;
                }
            }
        }
        frame_facts_agreed(io[IO_FACTS], mp3_netplay_facts_age());
        take_local_readings(io);
        gNumOfControllers = match_controllers(io);
        most = READS;
        match_party_frame();
    }
    frame++;

    // The game's from here, but online it stops after READS readings (newer ones wait in the ring for the next frame,
    // where they are this PC's).
    if (UpdateController() > 0) {
        for (p = 0; p < PORTS; p++) {
            pressed[p] = D_800D5558_main[p];
            repeat[p] = D_800D1244_main[p];
            D_800D056A_main[p] = D_800CBB6E_main[p];
            D_800D1382_main[p] = D_800D20A1_main[p];
            D_800CE2D0_main[p * 8 + n] = (u8)D_800CBB6E_main[p];
            D_800D5418_main[p * 8 + n] = (u8)D_800D20A1_main[p];
        }
        n++;
        while (n < most && UpdateController() != 0) {
            for (p = 0; p < PORTS; p++) {
                pressed[p] |= D_800D5558_main[p];
                repeat[p] |= D_800D1244_main[p];
                D_800D056A_main[p] += D_800CBB6E_main[p];
                D_800D1382_main[p] += D_800D20A1_main[p];
                D_800CE2D0_main[p * 8 + n] = (u8)D_800CBB6E_main[p];
                D_800D5418_main[p * 8 + n] = (u8)D_800D20A1_main[p];
            }
            n++;
        }
        for (p = 0; p < PORTS; p++) {
            D_800D5558_main[p] = pressed[p];
            D_800D1244_main[p] = repeat[p];
        }
    }
    D_800D5542_main = n;
    return n;
}
