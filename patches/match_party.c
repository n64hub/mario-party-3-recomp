// Online play: a match that a player returns to goes on from the start of its party's latest turn (the engine's
// docs/netplay.md, A player's return). Every PC's game boots again; here the party is handed to the engine at the
// start of each turn, and a boot in such a match goes straight to its board with it.
//
// The party is packed as the game packs one for its save, and taken up as the mode select takes up a saved one. It is
// not in the save itself: what the players chose about saving stays as it was.
//
// With it goes what the game's save leaves out and a board's start wipes: the minigames played last of each kind, which
// the roulette keeps off its list (MBMgCallListCreate). The one a turn lands on is added to that turn's party at once
// (GWMgNoSet, below): when the turn is played anew, the roulette doesn't land on it a second time
// (n64hub/mario-party-trinity-recomp#1140). Mario Party Trinity's own roulette keeps the same list.

#include "patches.h"
#include "variables.h"
#include "game/object.h"

// The engine's natives (engine_native.h), syms.ld.
void mp_netplay_turn_saved(const void* party, u32 size);
void mp_netplay_turn_add(u32 at, const void* bytes, u32 size);
u32 mp_netplay_go_on(void* party, u32 size);

// The game's packing: each gives how many bytes it put in gEncodedSaveBuffer.
extern u8 gEncodedSaveBuffer[];
u16 func_8004F564_main(void* common);
u16 func_8004F504_main(void* system);
u16 func_8004F524_main(void* system); // a duel's
u16 SavePlayerStruct(void* player);
// and the other way, from the bytes to the struct
void func_8004F9AC_main(const u8* packed, void* common);
void func_8004F8BC_main(const u8* packed, void* system);
void func_8004F90C_main(const u8* packed, void* system); // a duel's
void func_8004F95C_main(const u8* packed, void* player);
void func_80050E84_main(void); // a duel: the two characters nobody plays
extern s8 D_800A1E81_main;     // the save file in use
extern s32 omovl; // the overlay the game is in or on its way to

// The minigames played last (F2910.c's): each kind's, -1 for none, and where its next goes.
#define KINDS 6
#define RECENT 10
typedef struct {
    s8 unk_00[8];
    s8 played[KINDS][RECENT];
} Played;
extern Played D_800CC4A0_main;
extern s8 D_800CC3E0_main[];

#define PLAYERS 4
#define PLAY_NORMAL 1
#define PLAY_DUEL 2
#define PLAY_STORY 4
#define CONTINUED 1  // the board flag of a party taken up from a save
#define CONTINUE 0   // the flag that asks the board's start for it

typedef struct {
    s8 played[KINDS][RECENT];
    s8 next[KINDS];
    s8 unused[2];
} Recent;

typedef struct {
    s8 duel, box, unused[2];
    u8 common[sizeof(GW_COMMON)];
    u8 system[0x80];
    u8 players[PLAYERS][0x40];
    Recent recent;
} Party;

// The same on every PC: a party is with the engine.
NETPLAY_STATE static u32 party_kept;
// and the minigames played last, of a party taken up, until its board starts.
NETPLAY_STATE static u32 recent_waits;
NETPLAY_STATE static Recent recent_back;

static void get_recent(Recent* to) {
    s32 kind, i;

    for (kind = 0; kind < KINDS; kind++) {
        for (i = 0; i < RECENT; i++) {
            to->played[kind][i] = D_800CC4A0_main.played[kind][i];
        }
        to->next[kind] = D_800CC3E0_main[kind];
    }
    to->unused[0] = to->unused[1] = 0;
}

static void put(u8* to, u32 room, u16 size) {
    u32 i;

    for (i = 0; i < room; i++) {
        to[i] = (i < size) ? gEncodedSaveBuffer[i] : 0;
    }
}

static void keep_party(void) {
    Party party;
    s32 i;

    party.duel = (GwSystem.playMode & PLAY_DUEL) != 0;
    party.box = D_800A1E81_main;
    party.unused[0] = party.unused[1] = 0;
    put(party.common, sizeof party.common, func_8004F564_main(&GwCommon));
    put(party.system, sizeof party.system,
        party.duel ? func_8004F524_main(&GwSystem) : func_8004F504_main(&GwSystem));
    for (i = 0; i < PLAYERS; i++) {
        put(party.players[i], sizeof party.players[i], SavePlayerStruct(&GwPlayer[i]));
    }
    get_recent(&party.recent);
    mp_netplay_turn_saved(&party, sizeof party);
    party_kept = 1;
}

// Every game frame (patches/netplay.c): a match back in the menus has no party to go on with.
void match_party_frame(void) {
    if (party_kept && (omovl == modesel || omovl == filesel || omovl == opening)) {
        mp_netplay_turn_saved(NULL, 0);
        party_kept = 0;
        recent_waits = 0;
    }
}

// @recomp The roulette sets the minigame it landed on here, once it has added it to the ones played last.
RECOMP_PATCH void GWMgNoSet(s8 no) {
    GwSystem.minigame_index = no;
    if (party_kept) {
        Recent recent;

        get_recent(&recent);
        mp_netplay_turn_add((u32)&((Party*)0)->recent, &recent, sizeof recent);
    }
}

// @recomp A board's start wipes the minigames played last, and so does the pause menu when it changes the set they are
// drawn from. A party taken up gets its own back after the first.
RECOMP_PATCH void MBMgCallHisInit(void) {
    s32 kind, i;

    for (kind = 0; kind < KINDS; kind++) {
        for (i = 0; i < RECENT; i++) {
            D_800CC4A0_main.played[kind][i] = recent_waits ? recent_back.played[kind][i] : -1;
        }
        D_800CC3E0_main[kind] = recent_waits ? recent_back.next[kind] : 0;
    }
    recent_waits = 0;
}

// @recomp Both kinds of board clear this flag once a turn, before its first player moves and after the game's own save
// (MBMain, func_800FD6F4_name_81), and the board's start does for a new party. It is still set on the turn a party
// was taken up in: the engine has that one already when the party came from it, not when it came from a save.
RECOMP_PATCH void GWBoardFlagClear(s32 flag) {
    if (flag == CONTINUED && omovl != boardcall && omovl != duelcall && !(GwSystem.playMode & PLAY_STORY) &&
        (GWBoardFlagCheck(CONTINUED) == 0 || !party_kept)) {
        keep_party();
    }
    GwSystem.data_flags[flag / 8] &= ~(1 << flag % 8);
}

void func_801059D0_ovl_boot(void);
extern s32 D_80105F00_ovl_boot;

// @recomp The first logos, at boot: a match that goes on goes to its board, as the mode select does with a saved party
// (func_80107CEC_modesel), and leaves the mode select to come back to.
RECOMP_PATCH void func_80105AAC_ovl_boot(void) {
    Party party;
    s32 i;

    if (mp_netplay_go_on(&party, sizeof party) != 0) {
        SLCurBoxNoSet(party.box);
        func_8004F9AC_main(party.common, &GwCommon);
        if (party.duel) {
            func_8004F90C_main(party.system, &GwSystem);
        } else {
            func_8004F8BC_main(party.system, &GwSystem);
        }
        for (i = 0; i < PLAYERS; i++) {
            func_8004F95C_main(party.players[i], &GwPlayer[i]);
        }
        if (party.duel) {
            func_80050E84_main();
        }
        GwSystem.playMode = party.duel ? PLAY_DUEL : PLAY_NORMAL;
        _SetFlag(CONTINUE);
        party_kept = 1;
        recent_back = party.recent;
        recent_waits = 1;

        omInitObjMan(0x10, 4);
        omovlhis[0].overlayID = opening;
        omovlhis[0].event = 0;
        omovlhis[0].stat = 0x92;
        omovlhis[1].overlayID = modesel;
        omovlhis[1].event = 0;
        omovlhis[1].stat = 0x91;
        omovlhisidx = 1;
        if (party.duel) {
            omOvlCallEx(duelcall, 0, 0x4090);
        } else {
            omOvlCallEx(boardcall, 0, 0x92);
        }
        return;
    }
    D_80105F00_ovl_boot = 0;
    func_801059D0_ovl_boot();
}
