// Online play: this game's part of the engine's netplay (lib/mario-party-engine/src/netplay/engine_native.h), filled in
// before the first frame (marioparty::init_netplay). patches/netplay.c is the patch half: FlushController hands the
// engine this PC's controllers and the frame's facts and plays every PC's.
//
// - The noise list: the game memory two PCs in step may hold differently without the game differing (the screen
//   buffers, the sound, the threads' stacks and queues), each range with why. The desync checker leaves it out.
// - The dynamic noise, worked out each frame from game memory: background tiles on their way, the drawing lists and
//   sprite matrices a window's shape changes, and the heaps' free blocks.
// - The settings two PCs must share to stay in step: Board Movement, Map Scrolling and Character Models change what
//   the game does, not only what it shows, and Message Box Text writes the boxes' sprite attributes in game memory
//   (a PC whose differ is refused).
// - The natives patches/netplay.c and us.toml's sprite hooks call, and the play widening us.toml's hooks that move
//   or hide what stays in game memory read (mp3_play_widening).
//
// Desktop builds only (online play has no web build); the web build has the natives as stubs that say "off".
//
// Ported from drwienerful's online play for this game (github.com/drwienerful/mario-party-3-online:
// mods/netplay/noise.txt, and mods/netplay/src/mod.c's pic_dyn_noise, gfx_dyn_noise and spr_zero_mtx), Copyright (C)
// 2026 drwienerful, GPL-3.0. The reasons are his findings, from his tests named in them.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "recomp.h"
#include "marioparty3.h"

namespace mp_display_list {
float picture_aspect();  // the engine's src/aspect_ratio.cpp: the window's picture's shape
}

#ifndef __EMSCRIPTEN__

#include "recompui/config.h"
#include "engine_native.h"
#ifdef MP_ROLLBACK_PROOF
#include "rollback_proof.h"
#endif

namespace {

using netplay::NoiseRange;
using netplay::Range;

constexpr uint32_t KSEG0 = 0x80000000u;
constexpr uint32_t RDRAM_END = 0x80800000u;

// A range by its addresses (end excluded), when (-1 always, else the bit of patches/netplay.c's noise mask: 0 a
// board's tile loader runs, 1 a duel board's) and why.
NoiseRange noise(uint32_t start, uint32_t end, int when, const char* reason) {
    NoiseRange r;
    r.range.start = start - KSEG0;
    r.range.end = end - KSEG0;
    r.when = when;
    r.reason = reason;
    return r;
}

std::vector<NoiseRange> noise_list() {
    return {
        // OSThread +0x00..+0x28: links and state saying which thread waits on what (timing), and at +0x20 the
        // runtime's pointer to its own thread context. The game's code never reads them.
        noise(0x800a92f0, 0x800a9318, -1, "gInitThread's links and state (timing; the runtime's context pointer)"),
        noise(0x800a94a0, 0x800a94c8, -1, "gMainThread's links and state"),
        noise(0x800bbb70, 0x800bbb98, -1, "the scheduler thread D_800BBB70_main's links and state"),
        noise(0x800bc120, 0x800bc148, -1, "the scheduler thread D_800BC120_main's links and state"),
        noise(0x800bc6d0, 0x800bc6f8, -1, "the scheduler thread D_800BC6D0_main's links and state"),
        noise(0x800bce00, 0x800bce28, -1, "the controller (SI) thread D_800BCE00_main's links and state"),
        noise(0x800cc4e8, 0x800cc510, -1, "swapChainThread's links and state"),
        // The scheduler and controller threads' stacks: scratch, which real-time code leaves differently.
        noise(0x800bbd20, 0x800bc120, -1, "D_800BBB70_main's stack (InitScheduler)"),
        noise(0x800bc2d0, 0x800bc6d0, -1, "D_800BC120_main's stack"),
        noise(0x800bc880, 0x800bcc80, -1, "D_800BC6D0_main's stack"),
        noise(0x800bcfb0, 0x800bd7b0, -1, "D_800BCE00_main's stack (InitSI)"),
        // Message queues and their buffers fill and empty with the screen's refresh, not with the game.
        noise(0x800ccf38, 0x800ccf50, -1, "D_800CCF38_main, the main loop's refresh queue"),
        noise(0x800cfea0, 0x800d02a0, -1, "the refresh queue's 256 messages, on the main thread's stack"),
        noise(0x800ce300, 0x800cfe88, -1,
              "the main thread's stack below the main loop's frame: scratch each call overwrites, which the refresh "
              "waits leave differently"),
        noise(0x800ad000, 0x800ae000, -1, "the swap-chain thread's stack (func_8000EA10_main)"),
        noise(0x800bbac8, 0x800bbb00, -1, "D_800BBAC8_main, the scheduler's event queue and its buffer"),
        noise(0x800bbb00, 0x800bbb70, -1, "the scheduler's queues D_800BBB00_main, 0x800BBB38 and their buffers"),
        noise(0x800cc3a0, 0x800cc3d8, -1, "the scheduler's sound and graphics task queues"),
        noise(0x800bcc80, 0x800bcc8c, -1, "D_800BCC80_main, the scheduler's current tasks (only it uses them)"),
        noise(0x800bcc90, 0x800bccf8, -1, "the scheduler's queues' buffers"),
        noise(0x800ce1a0, 0x800ce1b8, -1, "D_800CE1A0_main, the controller and EEPROM (SI) queue"),
        noise(0x800bcd00, 0x800bcd80, -1, "the SI queue's buffer"),
        noise(0x800d1220, 0x800d1238, -1, "D_800D1220_main, the SI request queue"),
        noise(0x800b1848, 0x800b1880, -1, "gSwapChainMesgQueue and gSwapChainInitMesg"),
        noise(0x800b1960, 0x800b1998, -1, "gMesgQueue and gMesgQueueInitMesg"),
        noise(0x800bcd80, 0x800bce00, -1, "gMesgQueue's buffer"),
        noise(0x800d2094, 0x800d2098, -1,
              "D_800D2094_main, the refresh count (the cursor sound's timer counts game frames: patches/frame_facts.c)"),
        // The profiler's clock readings, for the debug bars: nothing reads them back.
        noise(0x800b23e0, 0x800b2578, -1, "the profiler's clock readings (only func_8004D814/func_8004D888_main)"),
        noise(0x800b2578, 0x800b2700, -1, "the profiler's state and its own drawing commands (HuProf*)"),
        // The controller thread fills the ring with this PC's controllers every refresh; online, FlushController
        // takes them out and puts every PC's in, and the game sees only those (patches/netplay.c).
        noise(0x800abe40, 0x800abf00, -1, "D_800ABE40_main, the controller ring: 8 readings of 4 ports"),
        noise(0x800abf80, 0x800abf88, -1,
              "the ring's count and read and write places D_800ABF80/82/84_main, which the controller thread moves "
              "(the word's end holds D_800ABF86/87_main, ports 1 and 2's auto-repeat timers)"),
        // Rumble: the controller thread counts each controller's rumble timers down every refresh, real time.
        noise(0x800bda00, 0x800bda30, -1,
              "D_800BDA00_main, the 4 rumble states, counted down in real time; only vibrator.c reads them (found by "
              "a chaos run, 2026-12-07)"),
        // Sound runs on the sound clock; what the game reads of it is the frame's facts (patches/frame_facts.c).
        noise(0x800a97d0, 0x800abe40, -1, "the sound thread's stack, its thread, its queues and the synth's globals"),
        noise(0x802e0000, 0x80360000, -1, "the sound heap (D_800A9730_main): voices and mix commands"),
        // Screen swapping: how far the graphics card is, which only the drawing code reads.
        noise(0x800a12a0, 0x800a12a4, -1, "D_800A12A0_main, frames in flight (the main loop only waits on it)"),
        noise(0x800d1f70, 0x800d1f74, -1, "D_800D1F70_main, frames the graphics card finished"),
        noise(0x800cb89c, 0x800cb8a0, -1, "currFrameBuffer"),
        noise(0x800d2090, 0x800d2094, -1, "nextFrameBuffer"),
        noise(0x800cc0a4, 0x800cc0a8, -1, "D_800CC0A4_main, frames drawn"),
        noise(0x800cc390, 0x800cc3a0, -1, "gTaskDataPointers: the swap-chain thread's buffers"),
        noise(0x800b1800, 0x800b1848, -1, "swapChainTask and D_800B1840_main: the swap-chain thread's task"),
        noise(0x800cc3bc, 0x800cc3c0, -1, "gSwapChainMesgTotal, graphics tasks not yet taken"),
        noise(0x80360000, 0x803d0800, -1, "the 3 screen buffers"),
        noise(0x803d0800, 0x803f6000, -1, "the depth buffer"),
        noise(0x803f6000, 0x80400000, -1, "the graphics chip's work buffers"),
        // Drawing by the window's shape: the lists and matrices themselves are dynamic noise (below).
        noise(0x800d1ff4, 0x800d1ff8, -1, "gMainGfxPos, the drawing list's write place (a window's shape moves it)"),
        noise(0x800a9718, 0x800a9730, -1, "D_800A9718_main, the load-done queue the sound thread also loads through"),
        // A board's background tiles are unpacked on a thread of their own, as far as the PC's speed got.
        noise(0x800be090, 0x800c1560, -1, "the picture decoder's (HVQ) working state, only the decoder's"),
        // The tile loaders' threads, overlay memory other overlays keep real data in: noise only while the loader
        // runs (patches/netplay.c's noise mask). The "running" words D_80104070 / D_80103E50 stay compared.
        noise(0x80103468, 0x80103510, 0, "a board's tile loader: its read queue D_80103468_shared_board"),
        noise(0x801036c0, 0x80103ec0, 0, "a board's tile loader: the loader thread's stack"),
        noise(0x80104074, 0x80104880, 0, "a board's tile loader: the decoder thread's stack"),
        noise(0x80104880, 0x801049d0, 0, "a board's tile loader: its decompress and done queues"),
        noise(0x80102dd0, 0x80102dd4, 0, "a board's tile loader: the decoder's current request"),
        noise(0x80103210, 0x801032f0, 1, "a duel board's tile loader: its request queue D_80103210_name_81"),
        noise(0x801034a0, 0x80103ca0, 1, "a duel board's tile loader: the loader thread's stack"),
        noise(0x80103e54, 0x80104660, 1, "a duel board's tile loader: the decoder thread's stack"),
        noise(0x80104660, 0x80104820, 1, "a duel board's tile loader: its loaded and done queues"),
        noise(0x80102d40, 0x80102d44, 1, "a duel board's tile loader: the decoder's current request"),
        // Their four thread headers, always: they stay different after the loader stops, until another overlay.
        noise(0x80103510, 0x80103538, -1, "a board's tile loader thread's links and state"),
        noise(0x80103ec0, 0x80103ee8, -1, "a board's tile decoder thread's links and state"),
        noise(0x801032f0, 0x80103318, -1, "a duel board's tile loader thread's links and state"),
        noise(0x80103ca0, 0x80103cc8, -1, "a duel board's tile decoder thread's links and state"),
        // The HUD at the window's sides (us.toml's hooks on func_800579E4_main) draws by the window's shape.
        noise(0x800bd810, 0x800bd830, -1,
              "D_800BD810_main, a sprite's 4 corners, written and read only by the sprite drawing (sprput.c)"),
        // Found on this card's run (np_test frame 9146, a board's opening, 16:9 Expand against 4:3): the one word a
        // repair couldn't settle, so the match ended.
        noise(0x800bd800, 0x800bd804, -1,
              "D_800BD800_main, where a model's display list starts: func_80054218_main zeroes it and sets it, and "
              "func_80054658_main only tests it and puts it in a G_DL command; the lists' lengths go by the window's "
              "shape"),
        // Found by np_test (seat 1 apart at frames 34158-34170 in overlay 0x07, and back in step by the repair's frame,
        // which found nothing to mend): D_800BD844_main alone differed outside the list.
        noise(0x800bd83c, 0x800bd854, -1,
              "D_800BD83C_main to D_800BD850_main, the sprite drawing's scratch: func_800579E4_main sets them for each "
              "sprite it draws before func_800589F4_main (called only from it) reads them, so after a frame they hold "
              "the last sprite drawn's, and which sprites are drawn goes by the window's shape (us.toml's hook at "
              "0x80057AA8)"),
        noise(0x800cbb80, 0x800cc080, -1,
              "gMesgRingBuffer, the drawing lists' messages to the swap-chain thread, which only it reads"),
    };
}

// Game memory as the game sees it (RDRAM's words are the host's byte order, so a halfword or byte is the word's).
struct Mem {
    const uint8_t* rdram;
    bool in(uint32_t addr, uint32_t size) const { return addr >= KSEG0 && addr < RDRAM_END && RDRAM_END - addr >= size; }
    uint32_t w(uint32_t addr) const {
        uint32_t v;
        std::memcpy(&v, rdram + (addr - KSEG0), 4);
        return v;
    }
    uint16_t h(uint32_t addr) const {
        uint16_t v;
        std::memcpy(&v, rdram + ((addr ^ 2) - KSEG0), 2);
        return v;
    }
    uint8_t b(uint32_t addr) const { return rdram[(addr ^ 3) - KSEG0]; }
};

void add(std::vector<Range>& dynamic, uint32_t addr, uint32_t size) {
    uint32_t start = (addr - KSEG0) & ~3u;
    uint32_t end = ((addr - KSEG0) + size + 3) & ~3u;
    if (addr < KSEG0 || addr >= RDRAM_END || end > RDRAM_END - KSEG0 || end <= start) {
        return;
    }
    dynamic.push_back(Range{start, end});
}

uint32_t frame_mask;

// A tile on its way fills its slot's packed bytes (the loader thread, from the ROM) and then its pixels (the decoder
// thread) at real-time moments, so a while one PC has them and another not yet; they end the same everywhere, and the
// game only takes the tile at the drain, which waits for every tile sent (patches/background.c). So while a slot's tile
// is on its way (its packed bytes still held, on the game's heap) both buffers are left out. The slots (0x14 bytes:
// the pixels at 0x4, 0x1800 bytes; the packed bytes at 0x8 and their size at 0xC) are a board's 36 at 0x80102DD8 and
// a duel board's 50 at 0x80102D48, read only while that loader runs, as other overlays use that memory; the slots past
// those are patch memory, outside what is compared. Also the decoder's 0x300-byte work buffer, from the heap (its
// pointer at 0x80102DCC, a duel board's at 0x80102D3C), which only the decoder uses until the board closes.
// (drwienerful's took the size from 0x10, the slot's ROM address; the size is at 0xC.)
void tiles_on_their_way(const Mem& m, std::vector<Range>& dynamic) {
    struct Loader {
        uint32_t slots, count, work;
    };
    static constexpr Loader loaders[2] = {{0x80102DD8, 36, 0x80102DCC}, {0x80102D48, 50, 0x80102D3C}};
    for (int l = 0; l < 2; l++) {
        if (!(frame_mask & (1u << l))) {
            continue;
        }
        const Loader& loader = loaders[l];
        uint32_t work = m.w(loader.work);
        if (m.in(work, 0x300)) {
            add(dynamic, work, 0x300);
        }
        for (uint32_t i = 0; i < loader.count; i++) {
            uint32_t e = loader.slots + i * 0x14;
            uint32_t pixels = m.w(e + 0x4), packed = m.w(e + 0x8), size = m.w(e + 0xC);
            if (packed == 0 || !m.in(packed, size) || size > 0x10000) {
                continue;
            }
            add(dynamic, packed, size);
            if (m.in(pixels, 0x1800)) {
                add(dynamic, pixels, 0x1800);
            }
        }
    }
}

constexpr uint32_t SPRITE_GROUPS = 0x800CDD70;  // HuSprGrpData[256]
constexpr uint32_t MAX_SPRITE_RANGES = 1024;

// Drawing: the game's 3 drawing lists (pointers at D_800D1F38_main) and 3 matrix blocks (D_800CD1B8_main), one of each
// a frame in flight, from the perm heap at the start. The widescreen patches fill them by the window's shape
// (mp_aspect_ratio), so PCs with different windows draw the same game with different commands; only the graphics card
// reads them. A block's length is its heap header's size (the word 0x10 bytes before it) less the header.
// Every sprite's three matrices (HuSprite's 0x140..0x200, of the 0x210 bytes HuSprGrpCreate takes for each), which
// the sprite drawing builds each frame and the HUD's placement shifts by the window's shape (np_test, 854x480 against
// 640x480: a board sprite's matrix x 84 against 138). The game keeps a sprite's place in its floats, still compared.
// Two ways, as a sprite may outlive its group (a screen change can empty HuSprGrpData while the old sprites' blocks
// stay, np_test frame 8214): the perm heap's blocks of a sprite's size (0x240) with its 0x208 and 0x20A at 320 and 240
// (sprman.c sets them), and the groups' members (a group's count at 0xA, its sprites from 0x10).
// And every free heap block's bytes (perm and temp heaps): leftovers of what was there, the sprites' matrices among
// them (np_test frame 15782). A new owner writes them before use; anything read unwritten would show once the block
// is in use again, where it is compared. (A heap block: its size at 0, 0xA5 at 4, in use at 5, the next at 0xC.)
void drawing(const Mem& m, std::vector<Range>& dynamic) {
    for (uint32_t table : {0x800D1F38u, 0x800CD1B8u}) {
        for (uint32_t i = 0; i < 3; i++) {
            uint32_t p = m.w(table + i * 4);
            if (p < KSEG0 + 0x10 || p >= RDRAM_END) {
                continue;
            }
            uint32_t size = m.w(p - 0x10);
            if (size <= 0x10 || size > 0x20000) {
                continue;
            }
            add(dynamic, p, size - 0x10);
        }
    }
    uint32_t sprites = 0;
    for (uint32_t heap_at : {0x800B1A10u, 0x800B1A20u}) {  // perm_heap_addr, the temp heap's
        uint32_t node = m.w(heap_at);
        for (uint32_t steps = 0; m.in(node, 0x240) && steps < 8192 && sprites < MAX_SPRITE_RANGES / 2; steps++) {
            uint32_t next = m.w(node + 0xC), size = m.w(node);
            if (m.b(node + 4) != 0xA5) {
                break;  // not a block's header: this heap's walk ends
            }
            if (m.b(node + 5) == 0) {
                if (size > 0x10 && m.in(node, size)) {
                    add(dynamic, node + 0x10, size - 0x10);
                    sprites++;
                }
            } else if (size == 0x240 && m.h(node + 0x10 + 0x208) == 0x140 && m.h(node + 0x10 + 0x20A) == 0xF0) {
                add(dynamic, node + 0x10 + 0x140, 0xC0);
                sprites++;
            }
            if (next <= node) {
                break;
            }
            node = next;
        }
    }
    for (uint32_t i = 0; i < 256 && sprites < MAX_SPRITE_RANGES; i++) {
        uint32_t g = m.w(SPRITE_GROUPS + i * 4);
        if (!m.in(g, 0x100)) {
            continue;
        }
        uint32_t count = m.h(g + 0xA);
        for (uint32_t k = 0; k < count && k < 64 && sprites < MAX_SPRITE_RANGES; k++) {
            uint32_t s = m.w(g + 0x10 + k * 4);
            if (!m.in(s, 0x210)) {
                continue;
            }
            add(dynamic, s + 0x140, 0xC0);
            sprites++;
        }
    }
}

constexpr uint32_t OMOVL = 0x800CE200;

// Game Guy's Magic Boxes (overlay 0x44) cuts its spotlights into a 320x240 CI4 mask the HUD stretches over the window,
// and patches/game_guys_magic_boxes.c cuts them by the window's shape (mp_aspect_ratio), so each player's spotlights sit
// on the boxes their own window shows. Only the drawing reads the mask, so its three buffers (pointers at 0x8010C9F4,
// 0x8010C9F8 and 0x8010C9FC, perm heap blocks) are noise while the minigame runs: np3 (16:9, 4:3 and 21:9 windows)
// parted at frame 28871 on them alone, 353 frames into the minigame, and needed 10 repairs until it ended.
void spotlights(const Mem& m, std::vector<Range>& dynamic) {
    if (m.w(OMOVL) != 0x44) {
        return;
    }
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t p = m.w(0x8010C9F4 + i * 4);
        if (!m.in(p - 0x10, 0x10) || m.b(p - 0x10 + 4) != 0xA5 || m.b(p - 0x10 + 5) == 0) {
            continue;  // not a heap block in use
        }
        uint32_t size = m.w(p - 0x10);
        if (size > 0x10 && size <= 0x10000) {
            add(dynamic, p, size - 0x10);
        }
    }
}

std::string value_text(const recomp::config::ConfigValueVariant& value) {
    return std::visit(
        [](const auto& v) -> std::string {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, std::string>) {
                return v;
            } else if constexpr (std::is_arithmetic_v<T>) {
                return std::to_string(v);
            } else {
                return "?";
            }
        },
        value);
}

// A sprite's matrices differ between PCs with different window shapes (drawing above), and when the game lets a
// sprite go its bytes stay in the heap and can end up inside another block that its new owner doesn't write
// (np_test frame 6553: a 0x450 block holding an old sprite's matrices), where they are compared. So as the game kills
// a group (HuSprGrpKill) or starts the sprites over (func_80052330_main, which forgets every group), its sprites'
// matrices are zeroed, alike on every PC. Only the drawing reads them, and a sprite made again gets fresh ones.
void zero_matrices(uint8_t* rdram, uint32_t group) {
    Mem m{rdram};
    if (!m.in(group - 0x10, 0x110) || m.b(group - 0x10 + 4) != 0xA5) {  // a heap block's bytes, or none
        return;
    }
    uint32_t count = m.h(group + 0xA);
    for (uint32_t k = 0; k < count && k < 64; k++) {
        uint32_t s = m.w(group + 0x10 + k * 4);
        // only a sprite's own heap block (HuMemAlloc(0x210): a 0x240 block)
        if (!m.in(s - 0x10, 0x240) || m.w(s - 0x10) != 0x240 || m.b(s - 0x10 + 4) != 0xA5) {
            continue;
        }
        std::memset(rdram + (s + 0x140 - KSEG0), 0, 0xC0);
    }
}

bool in_match() { return mp_netplay::playing(); }

// The overlay log, for tests (np_test.py's runs, whose copies have MPNET_LOG): each change of the overlay playing
// (omovl, the one omOvlGotoEx last went to: the menus, the boards 0x48-0x4E, a minigame's instructions 0x70, the
// minigames 0x01-0x46), and in the mode select (0x77) of its glove's x (0 until the greeting ends; x alone doesn't tell
// the lifts apart: 0x90 was Battle Royale's in one file and Story Mode's in a new one), as "<frame> <overlay> <glove>"
// lines in MPNET_LOG/overlays.txt, a mode select's line with its words 0x8010F710-0x8010F76F after. A run's pads can be
// timed by it, and its report can say what the match went through.
constexpr uint32_t MODE_SELECT_GLOVE_X = 0x8010F730;

void log_overlay(const uint8_t* rdram) {
    static FILE* file = nullptr;
    static bool opened = false;
    static uint32_t last_overlay = ~0u, last_glove = ~0u;
    netplay::Session* s = mp_netplay::session();
    if (s == nullptr) {
        return;
    }
    if (!opened) {
        opened = true;
        const char* dir = std::getenv("MPNET_LOG");
        if (dir != nullptr && *dir != '\0') {
            file = std::fopen((std::string(dir) + "/overlays.txt").c_str(), "w");
        }
    }
    if (file == nullptr) {
        return;
    }
    Mem m{rdram};
    uint32_t overlay = m.w(OMOVL);
    uint32_t glove = overlay == 0x77 ? m.w(MODE_SELECT_GLOVE_X) : 0;
    if (overlay != last_overlay || glove != last_glove) {
        last_overlay = overlay;
        last_glove = glove;
        std::fprintf(file, "%u 0x%02x 0x%02x", s->frame_number(), overlay, glove);
        if (overlay == 0x77) {
            // the mode select's words about the glove (its y, the lift it is on), to tell the lifts apart by
            for (uint32_t at = MODE_SELECT_GLOVE_X - 0x20; at < MODE_SELECT_GLOVE_X + 0x40; at += 4) {
                std::fprintf(file, " %08x", m.w(at));
            }
        }
        std::fprintf(file, "\n");
        std::fflush(file);
    }
}

// For tests: np_test.py's emulated pads never press Start (a pause menu would end a run's play), and a minigame's
// instructions (0x70) begin it only on Start: with Z or A they only practise it, again and again, so a run's board
// never went past its first minigame. MP3_NP_TEST_START lists overlays ("0x70", or several, "0x70,0x71") on whose
// screens every port taps Start: once the overlay has played 30 frames, for 4 frames in every 60, and nothing else.
// The tap replaces the readings the engine agreed on (patches/netplay.c), not this PC's own: those play an input delay
// later, and a random Z sent just before the instructions came up still started a practice on them. The overlay is
// the game's, the same on every copy the same frame, so every copy replaces alike. Unset, nothing.
// test_start_buttons's word: set while a listed overlay runs, when patches/netplay.c replaces every port's agreed
// readings (buttons and stick) with the test's buttons alone.
constexpr uint32_t TEST_ALONE = 0x80000000u;

struct {
    uint32_t last = ~0u, played = 0;
} test_overlay;

uint32_t test_start_buttons(const uint8_t* rdram) {
    static std::vector<uint32_t> overlays;
    static bool read = false;
    if (!read) {
        read = true;
        if (const char* list = std::getenv("MP3_NP_TEST_START")) {
            for (const char* p = list; *p != '\0';) {
                char* end = nullptr;
                unsigned long v = std::strtoul(p, &end, 0);
                if (end == p) {
                    break;
                }
                overlays.push_back(uint32_t(v));
                p = (*end == ',') ? end + 1 : end;
            }
        }
    }
    if (overlays.empty() || !in_match()) {
        return 0;
    }
    uint32_t overlay = Mem{rdram}.w(OMOVL);
    uint32_t played = test_overlay.played = (overlay == test_overlay.last) ? test_overlay.played + 1 : 0;
    test_overlay.last = overlay;
    bool listed = std::find(overlays.begin(), overlays.end(), overlay) != overlays.end();
    if (!listed) {
        return 0;
    }
    // On a listed screen the pads are replaced (TEST_ALONE): a random A or Z there starts a practice, whose R quits back
    // to the instructions, and a run practised its first minigame for hours.
    return TEST_ALONE | ((played >= 30 && played % 60 < 4) ? 0x1000u : 0u);  // START (pad.h)
}

}  // namespace

// u32 mp3_netplay_test_buttons(void): buttons for patches/netplay.c to give every port's agreed readings this frame,
// in the low half, and TEST_ALONE when they replace them (test_start_buttons); 0 outside a test.
extern "C" void mp3_netplay_test_buttons(uint8_t* rdram, recomp_context* ctx) {
    // Sign-extended, as a MIPS register holds a 32-bit word: the patch tests TEST_ALONE (bit 31) with bgez, which on
    // 0x0000000080000000 found it clear, and the pads were never replaced.
    ctx->r2 = gpr(int32_t(test_start_buttons(rdram)));
}

#ifdef MP_ROLLBACK_PROOF
// What the engine's rollback proof needs to know of this game (its rollback_proof.h).
void rollback_rules() {
    mp_rollback::Rules& r = mp_rollback::rules();
    // The scheduler's and the refresh's queues the main thread waits on: the refresh (0x800CCF38), the reset button
    // (0x800CCF60), the controller readings' lock (0x800ABFA0), a ROM read's end (0x800B29F0), and a board's and a duel
    // board's finished tiles (patches/background.c).
    // Words other threads write that the main thread reads: the refresh count, the frames in flight and finished and the
    // graphics tasks not yet taken (the drawing waits on them), and how far round its ring the queue of the ROM reads'
    // ends is, which the tile loaders' reads share.
    r.outside_words = {0x800D2094, 0x800A12A0, 0x800D1F70, 0x800CC3BC, 0x800B29FC};
    r.own_queues = {0x800CCF38, 0x800CCF60, 0x800ABFA0, 0x800B29F0, 0x80104928, 0x80104740};
    r.host_state = {{&frame_mask, sizeof frame_mask}, {&test_overlay, sizeof test_overlay}};
    r.filling = [](const uint8_t* rdram, std::vector<Range>& out) { tiles_on_their_way(Mem{rdram}, out); };
    // A finished tile's slot is the message: its pixels at 0x4 (tiles_on_their_way).
    r.filled = [](const uint8_t* rdram, uint32_t queue, uint32_t message, std::vector<Range>& out) {
        Mem m{rdram};
        if ((queue == 0x80104928 || queue == 0x80104740) && message != 0 && m.in(m.w(message + 0x4), 0x1800)) {
            add(out, m.w(message + 0x4), 0x1800);
        }
    };
    r.memory_end = 0x00B00000;  // the patches, with their statics, end at 0x80AE9300
    // patches/netplay.c's FlushController saves s0 to s7, fp and ra there, as the compiler laid it out (the patches'
    // listing says); those registers hold nothing of its own across the flush.
    r.saved_from = 0xD0;
    r.saved_to = 0xF8;
    r.scene = [](const uint8_t* rdram) { return Mem{rdram}.w(OMOVL); };
}
#endif

void marioparty::init_netplay() {
#ifdef MP_ROLLBACK_PROOF
    rollback_rules();
#endif
    mp_netplay::Hooks& h = mp_netplay::hooks();
    h.noise = noise_list();
    // The patches' statics that are game state (NETPLAY_STATE: frame_facts.c's sound stand-ins and frame counts,
    // netplay.c's frame and tile loaders), at 0x80801000: patches.ld's NETPLAY_STATE_SIZE.
    h.patch_state = 0x7000;
    h.dynamic_noise = [](const uint8_t* rdram, std::vector<Range>& dynamic, uint32_t& noise_mask) {
        Mem m{rdram};
        noise_mask = frame_mask;
        tiles_on_their_way(m, dynamic);
        drawing(m, dynamic);
        spotlights(m, dynamic);
    };
    h.settings = []() {
        std::vector<std::pair<std::string, std::string>> out;
        auto& general = recompui::config::get_general_config();
        for (const char* key : {"board_movement", "map_scrolling", "character_detail", "window_text"}) {
            out.emplace_back(key, value_text(general.get_option_value(key)));
        }
        return out;
    };
    // The start menu's Online (main.cpp's on_launcher_init) shows for a game that has registered.
    mp_netplay::register_game();
}

// void mp3_netplay_noise_mask(u32 mask): this frame's noise mask, from patches/netplay.c's FlushController, once a
// frame just before the flush (which is why the overlay log is kept here).
extern "C" void mp3_netplay_noise_mask(uint8_t* rdram, recomp_context* ctx) {
    log_overlay(rdram);
    frame_mask = uint32_t(ctx->r4);
}

// u32 mp3_netplay_facts_age(void): how many frames back the facts mp_netplay_flush just gave were taken (the engine's
// mp_netplay::facts_age, the same on every PC; 0 out of a match). Not this PC's input delay: each PC reports with its
// own, which differ and move, and counting back by it parted PCs on what the game started or stopped in between.
extern "C" void mp3_netplay_facts_age(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = mp_netplay::facts_age();
}

// us.toml's hooks on HuSprGrpKill (the group's address) and func_80052330_main.
extern "C" void mp3_netplay_group_killed(uint8_t* rdram, gpr group) {
    if (in_match()) {
        zero_matrices(rdram, uint32_t(group));
    }
}

extern "C" void mp3_netplay_sprites_reset(uint8_t* rdram) {
    if (in_match()) {
        for (uint32_t i = 0; i < 256; i++) {
            zero_matrices(rdram, Mem{rdram}.w(SPRITE_GROUPS + i * 4));
        }
    }
}

// float mp3_play_widening(void): how many times wider than 4:3 the game plays, for us.toml's hooks whose result stays
// in the game's memory (a reach that shows or hides a model, a wall's radius, a place a sprite or a model starts at).
// In a match the shape every copy agreed at connect (the engine's Session::play_aspect, the widest window in the room),
// so copies with windows of different shapes keep the same game; out of one, the window's own, as
// mp_picture_widening. The patches read the same through the engine's native mp_play_aspect_ratio. A hook that only
// draws keeps mp_picture_widening (the engine's docs/netplay.md, Window shapes in a match).
extern "C" float mp3_play_widening() {
    netplay::Session* s = mp_netplay::session();
    float aspect = (s != nullptr && s->play_aspect() > 0.0f) ? s->play_aspect() : mp_display_list::picture_aspect();
    return aspect > 4.0f / 3.0f ? aspect / (4.0f / 3.0f) : 1.0f;
}

#else  // __EMSCRIPTEN__: no online play.

void marioparty::init_netplay() {}

extern "C" void mp_netplay_flush(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" void mp3_netplay_noise_mask(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    (void)ctx;
}

extern "C" void mp3_netplay_facts_age(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" void mp3_netplay_group_killed(uint8_t* rdram, gpr group) {
    (void)rdram;
    (void)group;
}

extern "C" void mp3_netplay_sprites_reset(uint8_t* rdram) { (void)rdram; }

// The engine's native (src/netplay/engine_native.cpp, not in the web build): the window's shape, with no match.
extern "C" void mp_play_aspect_ratio(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->f0.fl = mp_display_list::picture_aspect();
}

extern "C" void mp3_netplay_test_buttons(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" float mp3_play_widening() {
    float aspect = mp_display_list::picture_aspect();
    return aspect > 4.0f / 3.0f ? aspect / (4.0f / 3.0f) : 1.0f;
}

#endif
