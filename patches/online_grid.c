// ONLINE PLAY. Online on the mode select: the red grid on the ground beside the castle, which is the hatch over the
// game's cannon. Choosing it opens online play's screen over the game (the engine's src/netplay/room_overlay.h). It is
// so only in Party Mode, and only while mp_online_on() says so: without Online the mode select is the game's own.
//
// The mode select (overlay 0x77, modesel) is one loop, func_8010BA70_modesel, over the place the glove is at: 3 the
// castle, 5 the cannon, 7 to 9 the red, blue and yellow lifts, 10 the Millennium Star. The game's cannon comes up through
// the hatch only when there is a saved party (its flags 0x16 and 0x17, a board's and a Duel's), and only then does its
// glove go to place 5; it goes on with that party. Here the glove can always go there, by the game's own moves (from the
// castle and the yellow lift to the right, from the red one up), and with the cannon up the player says which of the two
// it is. The steps that change have a hook in us.toml that calls a function here:
// - func_8010D8DC, a direction pressed: mp3_online_grid, whether place 5 is there to go to;
// - func_8010DC6C, a place's message, and the loop's start, which gives the cannon's itself: mp3_online_grid_message;
// - func_8010E000, where the glove goes: mp3_online_grid_glove, lower over the closed hatch;
// - func_8010CD00, A pressed: mp3_online_grid_chosen.
//
// Over the grid is a badge, NEW!, a light sweeping over it now and then (src/game/select_labels.cpp draws it):
// mp3_online_badge_load, when func_8010AF90 has loaded the scene, and mp3_online_badge_here, each turn of the loop. It goes
// once online play is no longer news.

#include "patches.h"
#include "mallocblock.h"
#include "game/audio.h"
#include "game/object.h"
#include "game/util.h"
#include "game/window.h"

#define GRID 5

// The hatch in the scene, how far over it the glove points (as with the lifts, 20), and where on the screen from it, in
// the game's pixels: the badge over it, so that it shows, and the glove beside the badge.
#define GRID_X 325.0f
#define GRID_Y 9.5f
#define GRID_Z 45.0f
#define GLOVE_OVER 20.0f
#define GLOVE_X 5
#define BADGE_X -4
#define BADGE_Y -14

#define PARTY_MODE 1
#define SAVED_BOARD 0x16
#define SAVED_DUEL 0x17
#define SFX_CHOSEN 3

#define PICTURE 0x140012 // the game's file that a label (mp3_label) is read in place of
#define NEW_BADGE 15 // mp3_label's kind
#define HIDDEN 0x8000
#define BADGE_FRAMES 8 // the first without the light
#define BADGE_TICKS 3 // each is shown for
#define BADGE_REST 75 // between two sweeps
#define BADGE_SCALE 0.4f

// A message window of the mode select's: the window, and the text it was given from memory, freed with the next.
typedef struct {
    s16 window;
    void* text;
    s32 unk8;
} ModeselWindow;

extern ModeselWindow D_80110998_modesel[];

s32 func_800465D0_main(void);                       // PARTY_MODE, or 0 in Story Mode
void func_80105F84_modesel(s32 glove);              // shows the glove
void func_80105FB4_modesel(s32 glove);              // hides it
void func_801076D0_modesel(s32 window);             // shows a message window
void func_80107700_modesel(s32 window);             // hides it
void func_8010788C_modesel(s32 window);             // waits for its message
s32 func_80107838_modesel(s32 window, s32 first, s32 stays);  // the choice in it: 0, 1, or -1 for B, unless it stays
void func_8010DC6C_modesel(s32 place);              // a place's message
void func_8010EBF8_modesel(void);                   // shows the plate with the mode's name
void func_8010EC40_modesel(void);                   // hides it

// The engine's (lib/mario-party-engine/src/netplay/room_natives.cpp): online play's screen over the game.
u32 mp_online_on(void);       // there is online play, and this isn't a match
u32 mp_online_show(void);     // opens it; 0 when it can't
u32 mp_online_showing(void);  // until the player leaves it
s32 mp_online_sound(void);    // the next sound for the game to play: online_sounds' places, from 1, 0 for none

s32 mp3_label(s32 kind, s32 chr);

// The messages, in the game's own character codes: 0xB starts one, the place's name is in the outlined green the others'
// have (5 and 0xF, then 0x16 and 0x19 back), 0x1A a gap, 0xC and 0xD around each choice, and 0xC2 and 0xC3 for "!" and
// "?". "Experimental", in yellow, goes once online play is well tested.
#define ONLINE_PLAY "\x05\x0FOnline Play\x16\x19\xC2  \x07\x0F" "Experimental\x16\x19"
static const u8 grid_message[] = "\x0BThis hatch leads to\n" ONLINE_PLAY;
static const u8 cannon_message[] = "\x0BThis\x05\x0F cannon\x16\x19 takes you to your party\nor to " ONLINE_PLAY;
static const u8 cannon_question[] =
    "\x0BWhere will the cannon shoot you\xC3\n\x1A\x1A\x0CYour Party\x1A\x1A\x0D\x0COnline Play\x0D";

static struct {
    s32 on; // it has its pictures
    s16 group;
    s16 pictures[BADGE_FRAMES];
    s32 frame;
    s32 tick;
    s32 here; // the frames it still shows for, as the loop goes on
} badge;

static s32 cannon_up(void) {
    return _CheckFlag(SAVED_BOARD) || _CheckFlag(SAVED_DUEL);
}

// Whether the grid is the way to online play now.
s32 mp3_online_grid(void) {
    return (func_800465D0_main() == PARTY_MODE) && mp_online_on();
}

static void place_on_screen(f32 over, s32* x, s32* y) {
    Vec at = { GRID_X, GRID_Y + over, GRID_Z };
    Vec2f screen;

    Hu3DCam3DToScreen(0, &at, &screen);
    *x = screen.x;
    *y = screen.y;
}

// Each frame.
static void badge_step(omObjData* object) {
    s32 x, y, frame;

    if (badge.here == 0) {
        HuSprAttrSet(badge.group, 0, HIDDEN);
        return;
    }
    badge.here--;
    badge.tick++;
    if (badge.tick >= BADGE_REST + BADGE_FRAMES * BADGE_TICKS) {
        badge.tick = 0;
    }
    frame = (badge.tick < BADGE_REST) ? 0 : (badge.tick - BADGE_REST) / BADGE_TICKS;
    if (frame != badge.frame) {
        badge.frame = frame;
        func_80055024_main(badge.group, 0, badge.pictures[frame], 0);
    }
    place_on_screen(0.0f, &x, &y);
    func_80054904_main(badge.group, 0, x + BADGE_X, y + BADGE_Y);
    HuSprAttrReset(badge.group, 0, HIDDEN);
}

// The mode select's models are loaded: the badge with them.
void mp3_online_badge_load(void) {
    s32 i;

    badge.on = FALSE;
    if (!mp3_online_grid()) {
        return;
    }
    for (i = 0; i < BADGE_FRAMES; i++) {
        s32 width = mp3_label(NEW_BADGE, i);

        if (width > 0) {
            badge.pictures[i] = func_8000B838_main(PICTURE);
        }
        mp3_label(-1, 0);
        if (width <= 0) {
            return;
        }
    }
    badge.group = HuSprGrpCreate(1, 0);
    func_80055024_main(badge.group, 0, badge.pictures[0], 0);
    HuSprPriSet(badge.group, 0, 0x4000);
    HuSprAttrSet(badge.group, 0, 0x1000 | HIDDEN);
    HuSprScaleSet(badge.group, 0, BADGE_SCALE, BADGE_SCALE);
    func_80055458_main(badge.group, 0, 0x100);
    badge.frame = 0;
    badge.tick = 0;
    badge.here = 0;
    omAddObj(6, 0, 0, -1, badge_step);
    badge.on = TRUE;
}

// The mode select waits for a press.
void mp3_online_badge_here(void) {
    if (badge.on) {
        badge.here = mp3_online_grid() ? 2 : 0;
    }
}

// Where the glove is at the closed hatch, on the screen. FALSE for the game's own place.
s32 mp3_online_grid_glove(s32 place, s32* x, s32* y) {
    if ((place != GRID) || !mp3_online_grid() || cannon_up()) {
        return FALSE;
    }
    place_on_screen(GLOVE_OVER, x, y);
    *x += GLOVE_X;
    return TRUE;
}

// A message, put up as func_80107730_modesel does one of the game's, whose way for one from memory takes two-byte
// characters.
static void message(const u8* text) {
    ModeselWindow* window = &D_80110998_modesel[0];

    func_8005D294_main(window->window);
    if (window->text != NULL) {
        func_80019C00_main(window->text);
        window->text = NULL;
    }
    func_8005B43C_main(window->window, (s32)text, -1, -1);
}

// The grid's message. FALSE for another place, whose message is the game's.
s32 mp3_online_grid_message(s32 place) {
    if ((place != GRID) || !mp3_online_grid()) {
        return FALSE;
    }
    message(cannon_up() ? cannon_message : grid_message);
    return TRUE;
}

// The room, over the mode select without its glove, plate and message, until the player leaves it. A match started in it
// starts the game again, and this never returns.
static void room(void) {
    static const u16 online_sounds[] = { 0x11D, 0x137, 1, 3, 4 };  // opened, closed, moved, chosen, back
    s32 sound;

    if (!mp_online_show()) {
        return;
    }
    func_80105FB4_modesel(1);
    func_80107700_modesel(0);
    func_8010EC40_modesel();
    while (mp_online_showing()) {
        HuPrcVSleep();
        sound = mp_online_sound();
        if (sound != 0) {
            HuAudFXPlay(online_sounds[sound - 1]);
        }
    }
    func_801076D0_modesel(0);
    func_8010EBF8_modesel();
}

// A pressed. FALSE when the game goes on with it: at another place, or for the player's party.
s32 mp3_online_grid_chosen(s32 place) {
    s32 chosen = 1;

    if ((place != GRID) || !mp3_online_grid()) {
        return FALSE;
    }
    HuAudFXPlay(SFX_CHOSEN);
    if (cannon_up()) {
        func_80105FB4_modesel(1);
        message(cannon_question);
        func_8010788C_modesel(0);
        chosen = func_80107838_modesel(0, 0, FALSE);
        if (chosen == 0) {
            func_80105F84_modesel(1);
            return FALSE;
        }
    }
    if (chosen == 1) {
        room();
    }
    func_8010DC6C_modesel(GRID);
    func_80105F84_modesel(1);
    return TRUE;
}
