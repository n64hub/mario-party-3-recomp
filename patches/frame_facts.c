// What the game reads from real time, read once a game frame instead. The game asks the sound thread, the CPU's clock
// and the screen's refresh count things whose answers depend on how fast this PC ran, not on the game: whether the
// sound has stopped, whether a song or a sound effect is still playing, which voice a new sound effect got, a random
// seed, and how long ago a cursor sound played. So one run could part from another, and two PCs playing together part
// from each other, a frame early or late. Here those answers come from game frames:
//
// - func_8004D7D8_main, which the main loop (src/main.c) calls at the start of each game frame and nowhere else, counts
//   the frames (frame_now) and takes this frame's facts (facts_here): whether the sound players are busy, which of the
//   song players 0-3 are playing and which sound effects' voices are. The game is given those, not what the sound
//   thread says when it asks later in the frame. Online play puts in place of them every PC's, joined
//   (frame_facts_agreed, called by patches/netplay.c).
// - A screen change waits for the sound (func_80000DF0_main), a song's end (func_800034D8_main, with the frames the
//   game started songs on) and "is this sound effect playing?" (func_800078F8_main) answer from the facts.
// - A song's volume (func_800037C4_main) is the one the game's own thread has given it, not the sound thread's.
// - A new sound effect's voice (func_80007064_main, func_8004AC5C_main) is a stand-in number the game keeps, chosen
//   from the facts by the game's own rule, and the functions that take a voice number translate it back to the one the
//   sound thread gave.
// - Five random helpers seed from the frame count instead of the CPU's clock, and the three copies of the cursor sound's
//   timer count game frames instead of screen refreshes.
//
// Everything a player sees and hears stays as it was: the answers are the same ones a frame earlier at most.
//
// Ported from drwienerful's online play for this game (mods/netplay/src/mod.c, GPL-3.0), whose online play joined the
// same facts. The functions rewritten here are rewritten from their disassembly, as there.

#include "patches.h"
#include "game/audio.h"

// The frame this one is, counted from boot, and the frame the facts are from: this one, or online the one the oldest of
// every PC's reports for this frame was taken on (the facts' age, the same on every PC). The facts and their frame are
// taken anew each frame, and online play compares the game's memory while they are still this PC's own (in
// mp_netplay_flush, before frame_facts_agreed), so they are no state online play compares or repairs: the count is.
NETPLAY_STATE static u32 frame_now;
static u32 facts_from;
static u32 facts;

#define FACT_SOUND_BUSY 1u
#define SONG_PLAYERS 4
#define FACT_SONG(h) (2u << (h))
#define VOICES 24
#define FACT_VOICE(v) (1u << (5 + (v)))
#define FACT_SONG_1_AT_4 (1u << 29) // song player 1 reads 4 (see "Has the song stopped?")
#define NEVER 0xFFFFFFFFu

static u32 facts_here(void);

// src/profiler.c's.
extern s16 D_800B246C_main;
extern s32 D_800B2468_main; // a ProfSampleBuff, whose first word this sets
extern u32 D_800B2574_main;

// @recomp The frame's facts, then the game's.
RECOMP_PATCH void func_8004D7D8_main(void) {
    u32 mask;

    frame_now++;
    facts = facts_here();
    facts_from = frame_now;
    // Online play then puts every PC's facts, joined, in place of these (frame_facts_agreed, from patches/netplay.c's
    // FlushController, which the main loop calls right after this).

    D_800B246C_main = 0;
    mask = osSetIntMask(1);
    D_800B2468_main = D_800B2574_main;
    osSetIntMask(mask);
}

// The sound players. func_800025B4_main's has the song players and a busy byte; func_8000704C_main's is the sound
// effects' manager: +0x8 its voices (0xFC bytes each: +0x4 their state, 0 free, 1 ending, 2 and up playing; +0xE the
// sound's number; +0x10 which start this is, from the count at +0x1C that each start on the game's thread adds to),
// +0x14 how many, +0x18 a busy word and +0x34 a flag it holds while it stops voices.
extern u8* func_800025B4_main(void);
extern u8* func_8000704C_main(void);
extern void func_80006FC4_main(void);
extern void func_80002528_main(void);
extern s32 func_80000E9C_main(void);
extern void func_8000870C_main(s32);
extern void func_800025C0_main(void);
extern void func_80007058_main(void);
extern void func_80006CD4_main(s32 voice, s32 code, s32 value);
extern s32 func_80007080_main(s32 id, void* options);
extern s32 func_8000793C_main(s32 id);
extern s16 D_800A1910_main; // how many voices the game uses (14)

#define VOICE(m, i) (*(u8**)((m) + 0x8) + (i) * 0xFC)
#define VOICE_STATE(m, i) (*(s32*)(VOICE(m, i) + 0x4))
#define VOICE_START(m, i) (*(u32*)(VOICE(m, i) + 0x10))

static u32 sound_busy_here(void) {
    u8* a = func_800025B4_main();
    u8* b = func_8000704C_main();
    return (a != NULL && *(s8*)(a + 0x19) != 0) || (b != NULL && *(s32*)(b + 0x18) != 0);
}

// Song player h's state: 0 stopped, other values playing or paused.
static u32 song_state_here(s32 h) {
    u8* a = func_800025B4_main();
    if (a == NULL) {
        return 0;
    }
    return *(u32*)(*(u8**)a + h * 0x34 + 0x20);
}

// ---- Screen changes wait for the sound ----
// omMain asks this once a frame through a screen change, and waits while it says 1: while either sound player is busy,
// which the sound thread clears when it gets to it. Otherwise it shuts both down and says 0. Here "busy" is the
// frame's fact; the rest is the game's.
// @recomp
RECOMP_PATCH s32 func_80000DF0_main(void) {
    u8* a;
    u8* b;

    if (facts & FACT_SOUND_BUSY) {
        return 1;
    }
    a = func_800025B4_main();
    b = func_8000704C_main();
    if (b != NULL) {
        func_80006FC4_main();
    }
    if (a != NULL) {
        func_80002528_main();
    }
    func_8000870C_main(func_80000E9C_main());
    if (a != NULL) {
        func_800025C0_main();
    }
    if (b != NULL) {
        func_80007058_main();
    }
    return 0;
}

// ---- Has the song stopped? ----
// Song player h's state: 0 stopped, 3 as the game starts a song (func_8000332C_main, on the game's thread), then what
// the sound thread sets while it plays it, and 0 when it has ended; the game's stop (func_80003A70_main) sets one at 3
// or more to 2. The per-frame func_8004AE28_main marks the music stopped when it reads 0 (D_800A1906_main's bit 0, which
// minigames wait on), and two of the game's functions (func_800499B0_main and func_80048EE8_main) pause song player 1
// when it reads 4, noting it in D_800A1785_main, so a song's end came a frame early or late as the sound thread got to
// it. Here the answer is the facts', with what the game itself did since their frame (us.toml's hooks in
// func_8000332C_main and func_80003A70_main note the frames, through frame_facts_song_started and _stopped):
// - started since: 3, as the game set it, whatever the sound thread has done with it since;
// - stopped since: 2 if it was playing at the facts' frame or started since, as the game set it, else 0;
// - else playing at the facts' frame: 4 for song player 1 if it read 4 then (FACT_SONG_1_AT_4), 3 otherwise; else 0.
// So every PC answers the same. Online, the facts are from the facts' age back, and a song started or stopped inside it
// that the sound thread had got to on one PC and not another read differently: four of Eatsa Pizza's frames parted that
// way, and a minigame's results its music's end (D_800A1906_main), in tests of four PCs on a bad network.
NETPLAY_STATE static u32 song_started[SONG_PLAYERS] = { NEVER, NEVER, NEVER, NEVER };
NETPLAY_STATE static u32 song_stopped[SONG_PLAYERS] = { NEVER, NEVER, NEVER, NEVER };
NETPLAY_STATE static u8 song_stopped_last[SONG_PLAYERS]; // the later of the two is the stop (both can be one frame's)
NETPLAY_STATE static s8 song_volume[SONG_PLAYERS] = { 127, 127, 127, 127 }; // see "How loud is the song?"

// From us.toml's hook in func_8000332C_main, once it has set player h's state to 3.
void frame_facts_song_started(s32 h) {
    if (h >= 0 && h < SONG_PLAYERS) {
        song_started[h] = frame_now;
        song_stopped_last[h] = 0;
        song_volume[h] = 127;
    }
}

// From us.toml's hook at func_80003A70_main's start: player h stopped, every player with h < 0.
void frame_facts_song_stopped(s32 h) {
    s32 i;
    for (i = 0; i < SONG_PLAYERS; i++) {
        if (h < 0 || h == i) {
            song_stopped[i] = frame_now;
            song_stopped_last[i] = 1;
        }
    }
}

static s32 since_facts(u32 frame) {
    return frame != NEVER && frame >= facts_from;
}

// @recomp
RECOMP_PATCH u32 func_800034D8_main(s32 h) {
    if (h < 0 || h >= SONG_PLAYERS) {
        return song_state_here(h);
    }
    if (since_facts(song_stopped[h]) && song_stopped_last[h]) {
        return ((facts & FACT_SONG(h)) || since_facts(song_started[h])) ? 2 : 0;
    }
    if (since_facts(song_started[h])) {
        return 3;
    }
    if (facts & FACT_SONG(h)) {
        return (h == 1 && (facts & FACT_SONG_1_AT_4)) ? 4 : 3;
    }
    return 0;
}

// ---- How loud is the song? ----
// Song player h's volume, 0 to 127. The game sets it (func_800036E8_main), but the sound thread sets it too: to 127 as it
// comes to load a song the game started, unless the game has set one since. Until then the game read the volume of the
// song before. A board's start runs its song's fade in only when it reads less than 127, and the fades in and out start
// from what they read, so the game went on differently by how soon this PC's sound thread got to the song. Here the
// volume is what it comes to once the sound thread has: 127 from the song's start (us.toml's hook in
// func_8000332C_main), then what the game sets (its hook in func_800036E8_main, every player with h < 0).

// From us.toml's hook in func_800036E8_main.
void frame_facts_song_volume(s32 h, s32 volume) {
    s32 i;
    for (i = 0; i < SONG_PLAYERS; i++) {
        if (h < 0 || h == i) {
            song_volume[i] = volume;
        }
    }
}

// @recomp
RECOMP_PATCH s32 func_800037C4_main(s16 h) {
    u8* a = func_800025B4_main();
    if (a == NULL) {
        return 0;
    }
    if (h < 0 || h >= SONG_PLAYERS) {
        return *(s8*)(*(u8**)a + h * 0x34 + 0x2F);
    }
    return song_volume[h];
}

// ---- Random helpers ----
// Five copies of one Park-Miller step (a minigame's, msetup's, the opening's, the staff roll's and the story results'):
// seed 0 asks for a new seed, which they made from rand8, the CPU's clock (osGetCount) and a constant. Here the frame
// count stands in for the clock, spread over the word.
static u32 random_step(u32 seed) {
    u32 hi, lo;
    if (seed == 0) {
        u32 r = rand8() & 0xFF;
        seed = r ^ (frame_now * 0x9E3779B9u) ^ 0xD826BC89u;
    }
    hi = seed / 127773u;
    lo = seed - hi * 127773u;
    return lo * 16807u - hi * 2836u;
}

// @recomp
RECOMP_PATCH u32 func_800E5D40_minigame(u32 seed) { return random_step(seed); }
// @recomp
RECOMP_PATCH u32 func_8010610C_msetup(u32 seed) { return random_step(seed); }
// @recomp
RECOMP_PATCH u32 func_80111B34_opening(u32 seed) { return random_step(seed); }
// @recomp
RECOMP_PATCH u32 func_80105F48_staff(u32 seed) { return random_step(seed); }
// @recomp
RECOMP_PATCH u32 func_80105F7C_storyresult(u32 seed) { return random_step(seed); }

// ---- The cursor sound ----
// Three copies of one function (a board's, a duel board's and Koopa's) play cursor sound 0x104 unless it played in the
// last 4 screen refreshes, which they count with D_800D2094_main. Here the count is game frames x 2 (a game frame is
// 2 refreshes), in the same word.
extern u32 D_80100EE8_shared_board;
extern u32 D_80100F38_name_81;
extern u32 D_80109414_koopa;

static void cursor_sound(u32* last) {
    u32 now = frame_now * 2;
    if (now < *last + 4) {
        return;
    }
    HuAudFXPlay(0x104);
    *last = now;
}

// @recomp
RECOMP_PATCH void MBMgCallCursorFXPlay_000F2910(void) { cursor_sound(&D_80100EE8_shared_board); }
// @recomp
RECOMP_PATCH void func_800DD9A0_name_81(void) { cursor_sound(&D_80100F38_name_81); }
// @recomp
RECOMP_PATCH void func_80105A8C_koopa(void) { cursor_sound(&D_80109414_koopa); }

// ---- Sound effects' voices ----
// Starting a sound effect (func_80007080_main, through func_80007064_main or func_8004AC5C_main) gives the number of
// the voice it got, which the game keeps to change or stop it, and indexes its own tables by (a volume in
// D_800CE218_main, the fades func_8004D094_main runs each frame while func_800078F8_main says it plays). Which voice
// is free depends on which sounds the sound thread has already ended. Here the game gets a stand-in number from 0 to
// D_800A1910_main-1, chosen as the game chooses the voice (voice_choose) but by what is in use by the facts: playing at
// the frame's start, or started since. The real voice is kept with it, and each function that takes a voice number
// gives the real one to the sound thread. A stand-in whose sound has ended, or never got a voice, is passed over; -1
// still means every voice. These are all the game's functions that take one.
//
// The choice is the game's own because the game counts on it. Each sound may only have some of the voices, so a number
// kept after its sound has ended is safe as long as no sound that shares its voices starts. Motor Rooter keeps the
// number of each player's motor and sets its volume every frame, by how far the player is from a ring, long after the
// race's end has faded the motors out. A duel's motors have voices 7 and 9, the winner's line voice 3. When a new sound
// got the lowest number not in use, the line got the one a motor had left, and "I'm the best!" played at the loser's
// distance: faint, or not at all.
//
// A sound started again while it plays starts again in the same voice: the console gave the game that voice's number
// once more, and here the same stand-in, or a new one if the sound may have more voices. The older stand-ins still
// reach the voice, as the console's numbers did, but are no longer in use: only the latest start on a voice counts in
// the facts. Were they all in use, a sound started each frame would fill every stand-in, and the next taken in turn
// would be one the game still keeps. Game Guy's Roulette starts its shell's spin five frames running and keeps the last
// stand-in, and starts the tick each time the shell passes a space: the ticks filled the stand-ins a second into the
// spin, the game's was handed to a tick, and its pitch bends and its stop as the shell rests went to the tick while the
// spin played on through the results.
//
// The real voice and its start are this PC's own: its sound thread gave them, and another PC's may have given others.
// They only reach this PC's voices and make its own facts, so online play neither compares nor repairs them (a repair
// that copied another PC's onto this one sent its stops and fades to the wrong voices). The rest is the game's: the
// same stand-ins, sounds and starts on every PC.
static s16 real_of[VOICES] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                               -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static u32 start_of[VOICES]; // the voice's start (VOICE_START) the stand-in was given for
NETPLAY_STATE static s16 sound_of[VOICES];
NETPLAY_STATE static u32 started[VOICES] = { NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER,
                                             NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER,
                                             NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER };
// With no stand-in to choose, the next is taken in turn.
NETPLAY_STATE static s32 next_taken;

static s32 voice_count(void) {
    s32 n = D_800A1910_main;
    return n < 0 ? 0 : n > VOICES ? VOICES : n;
}

#define NO_VOICE (-2)
// A stand-in's real voice; -1 (every voice) stays -1, and NO_VOICE is one with nothing playing.
static s32 real_voice(s32 v) {
    u8* m = func_8000704C_main();
    s32 r;
    if (v < 0) {
        return -1;
    }
    if (v >= VOICES || m == NULL || (r = real_of[v]) < 0 || r >= *(s32*)(m + 0x14)) {
        return NO_VOICE;
    }
    if (VOICE_STATE(m, r) == 0 || *(s16*)(VOICE(m, r) + 0xE) != sound_of[v]) {
        return NO_VOICE; // ended, or the voice has gone to another sound
    }
    return r;
}

static u32 facts_here(void) {
    u32 f = sound_busy_here() ? FACT_SOUND_BUSY : 0;
    u8* m = func_8000704C_main();
    s32 i, n = voice_count();
    for (i = 0; i < SONG_PLAYERS; i++) {
        if (song_state_here(i) != 0) {
            f |= FACT_SONG(i);
        }
    }
    if (song_state_here(1) == 4) {
        f |= FACT_SONG_1_AT_4;
    }
    for (i = 0; i < n; i++) {
        s32 r = real_voice(i);
        if (r >= 0 && VOICE_START(m, r) == start_of[i]) { // a stand-in for its voice's latest start
            f |= FACT_VOICE(i);
        }
    }
    return f;
}

// Playing at the facts' frame, or started since or the frame before (a sound the sound thread is slow to take shows in
// the facts a frame late).
static s32 voice_in_use(s32 v) {
    return (facts & FACT_VOICE(v)) || (started[v] != NEVER && facts_from <= started[v] + 1);
}

// Sound id's entry in the sound effects' table, NULL for none: +0x1 its rank, +0x9 how many voices on each player's are
// from the last player's (the low four bits), +0xA the voices it may have, a bit each. The table is the ROM's.
static u8* sound_entry(s32 id) {
    u8* m = func_8000704C_main();
    return m == NULL || id < 0 || id >= *(s16*)(m + 0x28) ? NULL : (*(u8***)(m + 0xC))[id];
}

// The stand-in for sound id, started for player (from 1, 0 for none), as func_800072A4_main chooses a voice: of those
// the sound may have, the lowest not in use, else the one of another sound no higher in rank that started first, else
// the one of the same sound that started first. When the game would find none, any stand-in not in use, else the next
// in turn: the facts can be a frame late, and the sound may have got a voice after all.
static s32 voice_choose(s32 id, s32 player, s32 n) {
    u8* sound = sound_entry(id);
    u32 may = 0;
    s32 v, other = -1, same = -1;

    if (sound != NULL) {
        may = *(u16*)(sound + 0xA);
        if (player != 0) {
            may <<= ((player - 1) * (sound[0x9] & 0xF)) & 31;
        }
    }
    for (v = 0; v < n; v++) {
        if (!(may & (1u << v))) {
            continue;
        }
        if (!voice_in_use(v)) {
            return v;
        }
        if (sound_of[v] == id) {
            if (same < 0 || started[v] < started[same]) {
                same = v;
            }
        } else {
            u8* playing = sound_entry(sound_of[v]);
            if ((playing == NULL || sound[0x1] >= playing[0x1]) && (other < 0 || started[v] < started[other])) {
                other = v;
            }
        }
    }
    if (other >= 0) {
        return other;
    }
    if (same >= 0) {
        return same;
    }
    for (v = 0; v < n; v++) {
        if (!voice_in_use(v)) {
            return v;
        }
    }
    v = next_taken;
    next_taken = (next_taken + 1) % n;
    return v;
}

static s32 voice_new(s32 real, s32 id, s32 player) {
    u8* m = func_8000704C_main();
    s32 v, n = voice_count();

    if (n == 0) {
        return real;
    }
    v = voice_choose(id, player, n);
    // A sound that got no voice as it was already playing in this one leaves the stand-in to the one that plays.
    if (real >= 0 || sound_of[v] != id) {
        real_of[v] = real;
        start_of[v] = real >= 0 && m != NULL ? VOICE_START(m, real) : 0;
    }
    sound_of[v] = id;
    started[v] = frame_now;
    return v;
}

// The game's functions that start a sound, find one or send the sound thread a message keep real voices in their stack
// frames, and leave them there. The next function on that stack may never write those words, and a process asleep in it
// then holds values that are this PC's own: online play's check read two PCs in step as apart until the function
// returned (the Koopa Bank's talk, which held the lists func_800072A4_main had made of the voices with ended sounds and
// with playing ones, as a sound had ended on one PC and not yet on the other). So in a match (the engine's
// prc_zero_dead_stack, on when patches/netplay.c is in one) the stack those calls use is set to 0 as the patch is done
// with them, and no deeper than they went, a process's stack being small: 0xE0 bytes for func_80007080_main (0x50, and
// 0x90 for func_800072A4_main or for func_800076B8_main with func_8000810C_main and func_80006CD4_main), 0x28 for
// func_80006CD4_main and func_8000793C_main. Neither may be inlined: their own frame is the stack they clear.
// Nor may voice_started, which holds the real voice.
extern u32 prc_zero_dead_stack;

#define CLEAR_STACK_BELOW(name, size)                 \
    static __attribute__((noinline)) void name(void) { \
        volatile u32 below[(size) / 4];               \
        u32 i;                                        \
        for (i = 0; i < (size) / 4; i++) {            \
            below[i] = 0;                             \
        }                                             \
    }
// voice_started's own frame too (0x48 bytes), which keeps the voice across voice_new.
CLEAR_STACK_BELOW(clear_below_start, 0x48 + 0xE0)
CLEAR_STACK_BELOW(clear_below_message, 0x28)

// How a sound effect starts, the decomp's UnkAudStruct (src/audio.c): flags say which of the others hold.
typedef struct {
    u32 flags;
    s32 unk4;
    s32 player;
    s32 volume;
    s32 pitch;
} StartOptions;
#define START_PITCH 4
#define START_PLAYER 0x200

// The sound played for sound id, and in pitch one of its own where it has one (0 as it comes, the sound's). Weak: a
// program this one is part of (Mario Party Trinity) has its own.
__attribute__((weak)) s32 voice_for(s32 id, s32* pitch) {
    return id;
}

static __attribute__((noinline)) s32 voice_started(s32 id, StartOptions* options) {
    return voice_new(func_80007080_main(id, options->flags != 0 ? options : NULL), id,
                     (options->flags & START_PLAYER) ? options->player : 0);
}

static s32 voice_start(s32 id, StartOptions* options) {
    s32 v;
    options->pitch = 0;
    id = voice_for(id, &options->pitch);
    if (options->pitch != 0) {
        options->flags |= START_PITCH;
    }
    v = voice_started(id, options);
    if (prc_zero_dead_stack) {
        clear_below_start();
    }
    return v;
}

// On every way out of a function that may send a message: the voice may have ended on one PC and not yet on another, and
// only one of them then sends it.
static void message_done(void) {
    if (prc_zero_dead_stack) {
        clear_below_message();
    }
}

// @recomp The stand-in for the voice it got.
RECOMP_PATCH s32 func_80007064_main(s32 id) {
    StartOptions options;
    options.flags = 0;
    return voice_start(id, &options);
}

// @recomp The stand-in for the voice it got.
RECOMP_PATCH s32 func_8004AC5C_main(s16 id, s16 player) {
    StartOptions options;
    options.flags = START_PLAYER;
    options.player = player + 1;
    return voice_start(id, &options);
}

// @recomp Whether the stand-in plays, from the facts. The game's gave the real voice's state; its callers only test it
// against 0.
RECOMP_PATCH s32 func_800078F8_main(s32 v) {
    if (v < 0 || v >= voice_count()) {
        return 0;
    }
    return voice_in_use(v) ? 2 : 0;
}

// The four setters: a voice's byte or halfword, and a message to the sound thread; -1 sets every voice's.
static void voice_set(s32 v, s32 value, s32 offset, s32 size, s32 code_one, s32 code_all) {
    u8* m = func_8000704C_main();
    s32 r = real_voice(v), i;
    if (m == NULL || r == NO_VOICE) {
        message_done();
        return;
    }
    if (r < 0) {
        for (i = 0; i < *(s32*)(m + 0x14); i++) {
            if (size == 2) {
                *(s16*)(VOICE(m, i) + offset) = value;
            } else {
                *(VOICE(m, i) + offset) = value;
            }
        }
        func_80006CD4_main(0, code_all, value);
        message_done();
        return;
    }
    if (size == 2) {
        *(s16*)(VOICE(m, r) + offset) = value;
    } else {
        *(VOICE(m, r) + offset) = value;
    }
    func_80006CD4_main(r, code_one, value);
    message_done();
}

// @recomp Through the stand-in (the volume).
RECOMP_PATCH void func_80007B28_main(s32 v, s32 value) { voice_set(v, value, 0x1A, 1, 2, 4); }
// @recomp Through the stand-in (the pitch).
RECOMP_PATCH void func_80007BD4_main(s32 v, s32 value) { voice_set(v, value, 0x18, 2, 5, 6); }
// @recomp Through the stand-in.
RECOMP_PATCH void func_80007C80_main(s32 v, s32 value) { voice_set(v, value, 0x1B, 1, 7, 8); }
// @recomp Through the stand-in.
RECOMP_PATCH void func_80007D2C_main(s32 v, s32 value) { voice_set(v, value, 0x1C, 1, 9, 10); }

// Ends real voice r (-1 every voice) as the game's func_80007DD8_main did.
static void voice_stop_real(u8* m, s32 r) {
    s32 i;
    *(s16*)(m + 0x34) = 1;
    if (r < 0) {
        func_80006CD4_main(0, 0xC, 0);
        for (i = 0; i < *(s32*)(m + 0x14); i++) {
            if (VOICE_STATE(m, i) >= 2) {
                VOICE_STATE(m, i) = 1;
            }
        }
    } else if (VOICE_STATE(m, r) >= 2) {
        func_80006CD4_main(r, 0xB, 0);
        VOICE_STATE(m, r) = 1;
    }
    *(s16*)(m + 0x34) = 0;
}

// @recomp Through the stand-in, which a stopped sound no longer holds.
RECOMP_PATCH void func_80007DD8_main(s32 v) {
    u8* m = func_8000704C_main();
    s32 r = real_voice(v);
    // Freed whether this PC's sound had ended already or not, as the game stops it on every PC. Freed only where the
    // sound still played, a stand-in stopped within the facts' delay of its start stayed in use on the PCs whose sound
    // had ended and not on the others, and the next sound effect got another stand-in on each: a minigame player's
    // voice (func_800E19FC_minigame keeps it at 0xC5 of the player's data) parted PCs in np_test's Awful Tower and Slot
    // Synch over a bad network.
    if (v >= 0 && v < VOICES) {
        started[v] = NEVER;
    }
    if (m != NULL && r != NO_VOICE) {
        voice_stop_real(m, r);
    }
    message_done();
}

// @recomp Stops sound id wherever it plays (func_8000793C_main finds its real voice), stopping the real voice rather
// than through a stand-in. Its two callers don't use what it gives.
RECOMP_PATCH s32 func_8004AD8C_main(s16 id) {
    u8* m = func_8000704C_main();
    s32 pitch;
    s32 r = func_8000793C_main(voice_for(id, &pitch));
    if (r != -1 && m != NULL) {
        voice_stop_real(m, r);
    }
    message_done();
    return (s16)r;
}

// ---- Online play (patches/netplay.c) ----
// This frame's facts, which FlushController reports, and in their place every PC's joined (busy or playing on one PC
// is busy or playing on all), taken `age` frames back (the oldest PC's): the same on every PC.
u32 frame_facts_here(void) {
    return facts;
}

void frame_facts_agreed(u32 agreed, u32 age) {
    facts = agreed;
    facts_from = (frame_now > age) ? frame_now - age : 0;
}
