// What a picture wider than 4:3 needs besides RT64's Aspect Ratio Expand, which widens the 3D: a camera's view drawn to
// the window's edges, its 3D moving with the board under it. The engine's patches/camera_view.c says how; here are
// Mario Party 3's two functions that start a camera's view, src/camera.c's func_80012640_main (its viewport and
// projection) and func_800127C4_main (its scissor). A board pans its 3D by moving its camera's viewport
// (src/overlays/ovl_80_shared_board/FA250.c, beside MBBackOffsetSet). A scene that splits the screen between players
// (split_scenes) has each piece widened to the window's side (split_piece), its 3D on the engine's split screen's
// projection and its scissor the engine's split screen's (camera_view_split_scissor, a pass of RT64's own with its edges
// as origins, or from the window's centre where RT64 fits the pass to 4:3, as it does a half's and a quarter's, so that
// Motor Rooter's and Fowl Play's halves and Frigid Bridges' quarters reach the window's sides under the HUD placement
// 16:9 too), so an edge short of the screen's middle (Motor Rooter's halves, 8 pixels short of it) is drawn where the
// piece's widened 3D ends; any other split screen stays inside 4:3, as camera_view.c keeps it.

#include "patches.h"
#include "game/camera.h"
#include "../lib/mario-party-engine/patches/camera_view.h"
#include "../lib/mario-party-engine/patches/board_back.h"

extern s16 D_800D418E_main;
extern Gfx D_800A09C8_main[];
extern Gfx* gMainGfxPos;
extern u8 D_800CC0A8_main;
extern s32 D_800A0AE8_main[][2];

s32 recomp_camera_list_ends(void);
f32 mp_aspect_ratio(void);
f32 mp_hud_share(void);
s32 recomp_bg_zoom_2d(void);
void recomp_hud_scene_zoom(f32 widest);

// The widest the scene playing is zoomed to fill, its width over its height (zoomed_scenes, below), 0 for none.
static f32 scene_zoomed = 0.0f;

// How much the zoomed scene is zoomed: as much as the window is wider than 4:3, up to its widest (zoomed_scenes).
static f32 scene_zoom(void) {
    f32 widest = mp_aspect_ratio();

    if (scene_zoomed <= 0.0f) {
        return 1.0f;
    }
    if (widest > scene_zoomed) {
        widest = scene_zoomed;
    }
    return (widest > 4.0f / 3.0f) ? widest / (4.0f / 3.0f) : 1.0f;
}

// Whether the scene playing draws its screen split between players with each piece widened to the window's side
// (split_scenes, widescreen_overlay).
static s32 split_scene = FALSE;

// The screen's width in whole pixels (macros.h's SCREEN_WIDTH is a float).
#define SPLIT_W 320

// A camera's left and right edges in whole pixels, and whether they are those of a scene of split_scenes drawn wider
// than 4:3, where an edge within 2 pixels of the screen's side is at it: the game draws Frigid Bridges' quarters 1 pixel
// inside the screen, x 1 to 159 and 161 to 319, End of the Line's finish shot from x 1 to 320, which drawn from x 1
// left a black column at 4:3's left edge, and Aces High's winner's view, its edge a pixel short of the line at the
// screen's side, from x 0 to 318 or 2 to 320, which left a column of the clear colour at the window's side once
// us.toml's hook takes the line away there. A picture no wider than 4:3 (Original, or a window of 4:3) keeps the game's
// edges, as a TV showed them, and so does a scene drawn at 4:3 (board_back_4x3).
static s32 split_edges(HuCamera* camera, s32* left, s32* right) {
    *left = (s32)camera->screenLeft;
    *right = (s32)camera->screenRight;
    if (!split_scene || board_back_4x3() || (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f)) {
        return FALSE;
    }
    if (*left <= 2) {
        *left = 0;
    }
    if (*right >= SPLIT_W - 2) {
        *right = SPLIT_W;
    }
    return TRUE;
}

// A camera's top and bottom edges, and in a scene of split_scenes drawn wider than 4:3 (split_edges) whose camera is
// the whole width, an edge within 2 lines of the screen's top or bottom at it: Aces High's winner's view, its edge a
// pixel short of the line at the screen's top or bottom, y 0 to 238 or 2 to 240, left a band of the clear colour along
// the window's edge once us.toml's hook takes the line away there.
#define SPLIT_H 240
static void split_rows(HuCamera* camera, s32 split, s32 left, s32 right, s32* top, s32* bottom) {
    *top = (s32)camera->screenTop;
    *bottom = (s32)camera->screenBottom;
    if (!split || (left != 0) || (right != SPLIT_W)) {
        return;
    }
    if (*top <= 2) {
        *top = 0;
    }
    if (*bottom >= SPLIT_H - 2) {
        *bottom = SPLIT_H;
    }
}

// Whether a camera of a scene of split_scenes, by its edges (split_edges), is a piece of the split screen widened to the
// window's side: one edge at the screen's side and the other inside it. The engine's camera_view_split takes only an
// edge at the side itself or on the screen's middle, which takes Frigid Bridges' right quarters alone.
static s32 split_piece(s32 left, s32 right) {
    return (left < right) && ((left == 0) != (right == SPLIT_W));
}

// The viewports a zoomed scene's cameras are drawn with (func_80012640_main), one for each of the 3 frames in flight as
// the game keeps its own in each camera. They are patch memory: the game's viewport keeps the game's numbers whatever
// the window's shape, so PCs playing together with different windows hold the same game memory (online play compares
// it; np_test with a 4:3 window beside a 16:9 one parted in Toadstool Titan on that viewport alone).
#define ZOOMED_CAMERAS 16
static Vp zoomed_viewports[3][ZOOMED_CAMERAS];

RECOMP_PATCH void func_80012640_main(s16 camIndex, Gfx** dispList) {
    HuCamera* camera = &gCameraList[camIndex];
    HuCamMtxs* camMtx = &camera->mtxs[D_800D418E_main];
    Vp* viewport = &camera->viewports[D_800D418E_main];
    s32 view, split, left, right;
    f32 zoom = scene_zoom();

    viewport->vp.vscale[0] = (s16)camera->screenScale.x;
    viewport->vp.vscale[1] = (s16)camera->screenScale.y;
    viewport->vp.vscale[2] = (s16)camera->screenScale.z;
    viewport->vp.vtrans[0] = (s16)camera->screenPos.x;
    viewport->vp.vtrans[1] = (s16)camera->screenPos.y;
    viewport->vp.vtrans[2] = (s16)camera->screenPos.z;

    // @recomp A scene of zoomed_scenes' 3D zoomed as its picture is (scene_zoom), about the screen's centre: its
    // viewport's middle too, which Toadstool Titan's zoom on its winner moves, so the window shows what the game shows
    // at 4:3 and no more. Drawn with a copy (zoomed_viewports).
    if ((zoom != 1.0f) && (camIndex >= 0) && (camIndex < ZOOMED_CAMERAS) && (D_800D418E_main >= 0) &&
        (D_800D418E_main < 3)) {
        Vp* zoomed = &zoomed_viewports[D_800D418E_main][camIndex];

        *zoomed = *viewport;
        zoomed->vp.vscale[0] = (s16)(camera->screenScale.x * zoom);
        zoomed->vp.vscale[1] = (s16)(camera->screenScale.y * zoom);
        zoomed->vp.vtrans[0] = (s16)(SPLIT_W * 2 + (camera->screenPos.x - SPLIT_W * 2) * zoom);
        zoomed->vp.vtrans[1] = (s16)(SPLIT_H * 2 + (camera->screenPos.y - SPLIT_H * 2) * zoom);
        viewport = zoomed;
    }

    // @recomp A widened camera's viewport in the middle, what it was moved by in its projection; a piece of a split
    // screen widened to the window's side (split_piece) on the engine's split screen's viewport from the window's centre.
    // A scene of split_scenes' whole screen 1 pixel short of its side (split_edges) widened as the whole screen.
    split = split_edges(camera, &left, &right);
    view = camera_view_widened(left, right);
    if (!view && split && split_piece(left, right)) {
        view = CAMERA_VIEW_SPLIT;
    }
    camera_view_projection(dispList, camIndex, viewport, camera->perspNorm, &camMtx->perspMtx, view);
    gSPMatrix((*dispList)++, OS_PHYSICAL_TO_K0(&camMtx->lookAtMtx), G_MTX_LOAD);
}

RECOMP_PATCH void func_800127C4_main(s16 camIndex, Gfx** dispList) {
    HuCamera* camera = &gCameraList[camIndex];
    s32 split, left, right, top, bottom;

    // @recomp A piece of a split screen (split_piece) to the window's side, its edges by the screen's middle where the
    // game has them, and its edges inside the screen where they land whether RT64 fits its pass or not, for the HUD
    // placement (camera_view_hud_share): Aces High's winner's quarter, as it grew, ran past the line beside it (#413).
    split = split_edges(camera, &left, &right);
    if (split && split_piece(left, right)) {
        camera_view_hud_share(mp_hud_share());
        camera_view_split_scissor(dispList, left, (s32)camera->screenTop, right, (s32)camera->screenBottom);
        return;
    }
    // @recomp The whole screen, or the border (in the board's sideways wipe between turns too), to the window's edges;
    // a scene of split_scenes' whole screen 2 pixels short of its side or its top or bottom (split_edges, split_rows)
    // as the whole screen.
    split_rows(camera, split, left, right, &top, &bottom);
    camera_view_scissor(dispList, left, top, right, bottom);
    // @recomp The camera's list func_8001B0B4_main writes for the models on a board, which each model calls before it
    // is drawn, ends with a call of D_800A09C8_main after this scissor, a list that sets the clip ratio
    // (gSPClipRatio(FRUSTRATIO_2)) among the RSP's and RDP's modes, and RT64 counts a clip ratio set as a new viewport:
    // under a sideways wipe the characters and the things on the board were squeezed into 4:3. The list called here,
    // the wipe's triangle of no area after it, and the list's end (camera_view_span_after). Each of a board's layers,
    // which the game sends the RSP as a task of its own (func_800250D4_main), calls this list first, and RT64 skips a
    // task that draws nothing inside 4:3: the View Map's characters, panned past 4:3's right edge together, went from
    // the window while their shadows stayed. So a widened camera's list has a triangle of no area by the screen's middle
    // after that list too.
    if (recomp_camera_list_ends()) {
        camera_view_span_after(dispList, D_800A09C8_main);
    }
}

// The clip ratio the models on a board are drawn under, which func_800250D4_main sets in the main list before it draws
// them, D_800CC0A8_main picking it from D_800A0AE8_main (gSPClipRatio).
RECOMP_PATCH void func_8002AF40_main(void) {
    s32* ratio = D_800A0AE8_main[D_800CC0A8_main];

    gMoveWd(gMainGfxPos++, G_MW_CLIP, G_MWO_CLIP_RNX, ratio[0]);
    gMoveWd(gMainGfxPos++, G_MW_CLIP, G_MWO_CLIP_RNY, ratio[0]);
    gMoveWd(gMainGfxPos++, G_MW_CLIP, G_MWO_CLIP_RPX, ratio[1]);
    gMoveWd(gMainGfxPos++, G_MW_CLIP, G_MWO_CLIP_RPY, ratio[1]);
    // @recomp RT64 counts a clip ratio set as a new viewport, so the characters drawn after it took 4:3 under a sideways
    // wipe: the wipe's triangle of no area again (camera_view_span).
    camera_view_span(&gMainGfxPos);
}

// The scenes the game draws at 4:3 whatever the window's width, by their overlay (OvlLoad, overlays.c, calls
// widescreen_overlay as each loads): the engine keeps black at the window's sides while one plays (board_back.h's
// board_back_scene_widest, at 4:3), its src/wipe.cpp drawing it over whatever the scene's 3D reaches past 4:3 at the end of each
// frame (us.toml's hook at func_8001B0B4_main's gDPFullSync), and the camera's view and the HUD stay inside 4:3.
// - 0x05, Crazy Cogs: the wooden floor with its screws and broken planks, the gears on it and the panel the lone player
//   turns them from fill the screen. Stretched over a wide window, the big gear was a wide ellipse and the panel sat away
//   from it.
// - 0x06, Hide and Sneak: the forest and the path past the stage's curtains are a 2D picture of the screen's size, and
//   so is the tray the players' buttons sit in. Stretched over a wide window, the path's hiding places moved out from
//   the stump, the rock and the house standing on them, and the tray from its buttons.
// - 0x07, Ridiculous Relay: a 2D course of the screen's size, and the Bullet Bills and the hang glider past it.
// - 0x08, Thwomp Pull: two halves side by side, the pole between them, and the Thwomps past 4:3. Each half widened to
//   the window's side (split_scenes) showed white past where its blue sky, a 2D picture, ends at 4:3's edge, and under
//   it the backs of the course's snow walls, a dark grid, and a snow mound up against the camera.
// - 0x09, River Raiders: the riverbanks' far edge is narrower than 4:3, and past 4:3 the river's near part went on
//   beside black corners as wide as the window.
// - 0x0B, Eatsa Pizza: the plate, the table and the cutlery around the 3D pizza are a 2D picture of the screen's size.
//   Stretched over a wide window, the plate was nearly three times the pizza's width.
// - 0x0F, Picking Panic: a team's half above the other's, and past 4:3 the tree's branches and the players' lines.
//   Each half widened to the window's side showed black past 4:3: the tree, the clouds and the sky behind it end at
//   4:3's edges, and only the stripe between the halves went on.
// - 0x11, Puddle Paddle: the sand board is built about as wide as 4:3, and past it only a strip of water at its sides.
// - 0x12, Etch 'n' Catch: the notebook is a 2D picture of the screen's size, and the lines the players draw are drawn
//   into it. Stretched over a wide window, each line showed further from the middle than the player drawing it.
// - 0x13, Log Jam: its ground and the logs on it a 2D picture of the screen's size, under a sky drawn across the
//   window.
// - 0x14, Slot Synch: a stage of the screen's size, and the slot machines' reels past it.
// - 0x1D, Messy Memory: the room, its shelves and their posts, is a 2D picture of the screen's size, and the things
//   on the shelves are 3D. Stretched over a wide window, the posts stood far out past the things between them.
// - 0x1E, Picture Imperfect: a picture of the screen's size, and past it the stage, the players cut in two at 4:3's
//   edge and their stars.
// - 0x25, Awful Tower: four quarters, each a player's tower, and the ground under them past 4:3.
// - 0x27, Pipe Cleaners: the wall behind the pipes, with the A and B pads by each pipe's opening, is a 2D picture of
//   the screen's size. Stretched over a wide window, the pads moved out from the 3D openings they belong to.
// - 0x2A, Stacked Deck: the carpet the 3D cards lie on and the toy blocks at its corners are a 2D picture of the
//   screen's size. Stretched over a wide window, the carpet went on far past the cards. It is drawn in perspective, its
//   pattern's rows narrowing to the back: drawn on from its edges, mirrored, they would fold back into themselves.
// - 0x2B, Three Door Monty: the castle's wall and its three doors are a 2D picture of the screen's size. Stretched
//   over a wide window, the Z and A doors stood out past where the players run to them.
// - 0x31, Vine With Me: a team's view above the other's, and past 4:3 the window's sides white with its leaves. Each
//   view widened to the window's side showed black past 4:3: the jungle's layers, its trees, plants and Piranha
//   Plants, end at 4:3's edges, and only the vines went on past them.
// - 0x34, Bowser Toss: a player's half above the other's, and the wall between them past 4:3. Each half widened to
//   the window's side fills it in the flight and where Bowser lands, but at the throw showed black past the gate tower
//   the course starts at, on the left, and past where the castle's wall is drawn, on the right.
// - 0x38, Crowd Cover: the desk, the paper and the paints are a 2D picture of the screen's size, the players at the
//   paper's corners. Stretched over a wide window, the paper went on far past them. The desk around the paper is drawn
//   in perspective: drawn on from its edges, mirrored, it would fold back into itself.
// - 0x39, Tick Tock Hop: the clock's face is a 2D picture of the screen's size, and its hand and the players on it
//   are 3D. Stretched over a wide window, the 3 and the 9 moved out past the hand's reach.
// - 0x3B, Winner's Wheel: a black stage of the screen's size, and past 4:3 rows of Piranha Plants and a player seen
//   close, cut off at its edge.
// - 0x42, Game Guy's Roulette, 0x43, Game Guy's Lucky 7, and 0x45, Game Guy's Sweet Surprise: the room, with the
//   roulette's stand, Lucky 7's numbered blocks or Sweet Surprise's table, is a 2D picture of the screen's size, and
//   Game Guy, the roulette's wheel and the Chain Chomps are 3D. Stretched over a wide window, what they stand on
//   moved out from under them.
// - 0x4F, a board's results on the star stage, while its curtain and cannon play: the curtain is a 2D picture of the
//   screen's size with black at its sides, and past 4:3 a player waiting for the cannon stood at the window's right
//   edge. The cloud ceremony after them fills the window (us.toml's hook at func_80109754_boardresult widens it).
// - 0x58, the boot logos: the Nintendo 64, Nintendo and Hudson Soft logos before the opening are each a 2D picture of
//   the screen's size, drawn in its middle over black. Stretched over a wide window, each logo was drawn as much wider
//   as the window is.
// - 0x6C-0x6F, Story Mode's star stamp card: the card and its background are a 2D picture of the screen's size, with the
//   stamps and characters drawn over it. Stretched over a wide window, the card stretched wider than its stamps.
// - 0x7A, the opening and the title: the story's pictures and the title's, its logo and the characters, are 2D pictures
//   of the screen's size. Stretched over a wide window, the title's logo and characters were drawn as much wider as the
//   window is.
static const u8 overlays_4x3[] = { 0x05, 0x06, 0x07, 0x08, 0x09, 0x0B, 0x0F, 0x11, 0x12, 0x13, 0x14, 0x1D,
                                   0x1E, 0x25, 0x27, 0x2A, 0x2B, 0x31, 0x34, 0x38, 0x39, 0x3B, 0x42,
                                   0x43, 0x45, 0x4F, 0x58, 0x6C, 0x6D, 0x6E, 0x6F, 0x7A };

// The minigames whose 3D ends short of a wide window's edges, and the widest each is drawn, its width over its height:
// where its stage ends at its narrowest across the minigame's play, at a 32:9 window. The engine draws one to the
// window's edges up to that width and black past it (board_back_scene_widest), the camera's view stopping there, so a
// window no wider shows it as before, and a wider one shows black bars rather than the frame's clear around the stage.
// None has its stage made wider in x past its cap, as Mario Party and Mario Party 2 do with a few seas: Hand, Line and
// Sinker's grass, Spotlight Swim's floor and The Beat Goes On's water are each one model with the pond, the pool or
// the island in it, which stretched as much, and the others are rooms, backdrops or courses with something at their
// edges. Curtain Call (0x22) was here at 1.44, where its outer red curtains end, past them the wings where the Boos,
// Koopas and Goombas wait to walk on, which a wider picture showed and so spoiled the count; those curtains are drawn
// out past a 32:9 window's sides as their model loads (backdrops.c) instead.
// - 0x01, Hand, Line and Sinker: the grass platform's far edge, 2.05, past it the clear's blue.
// - 0x03, Spotlight Swim: the brick floor's far edge, 1.55, and past it the spotlights drawn out over the clear.
// - 0x15, Treadmill Grill: the floor's far corner, off the middle, 1.6 on its left.
// - 0x1A, Locked Out: the room's walls, 1.45.
// - 0x20, The Beat Goes On: the water's far edge under the sky, 1.8.
// - 0x26, Cheep Cheep Chase: the corridor's blocks, drawn as far as the camera sees from the middle, 1.8, so that they
//   don't come and go at a wider window's sides.
// - 0x37, Silly Screws: each half's checkered wall (model 0x580001) with its pipes and screws, 1.78: wider, the black
//   below the wall's inner edge between the screws, a little of which 4:3 shows at its corner, grows into the half,
//   and at 32:9 the black past the wall's edges fills each half's outer corners. The wall's end left of the first
//   screws goes on past what 1.78 shows as its model loads (backdrops.c).
// - 0x3E, Dorrie Dip: the grass ring's near corners, drawn out past 4:3 as its model loads (backdrops.c), 2.55; past
//   them, black.
// - 0x3F, Swinging with Sharks: the cliffs and the water's edge in the play's view, 1.65, past them the clear's green.
//   The opening's close shot of the swing, whose cliff and water end at 4:3's left edge, fills 1.65 by the cliff and
//   water drawn on past it as their models load (backdrops.c).
// - 0x41, Stardust Battle: the backdrop's bottom corners, 3.25.
// - 0x46, Dizzy Dinghies: the outer water's far corners, 2.4, past them the clear's blue.
typedef struct {
    u8 overlay;
    f32 widest;
} ShortScene;

// The minigames the game draws at 4:3 whose picture is a 2D picture of the screen's size, the players' 3D placed on it,
// and whose sides don't go on from each other: carried past 4:3 it would take art the game doesn't have, and the 3D past
// it shows what the game keeps off its screen. At 2D Backgrounds' Zoom to Fill the picture and the 3D are zoomed
// together about the screen's centre until they reach the window's sides, the top and bottom cut, up to the widest each
// is drawn, past which the window is black beside it (board_back_scene_widest): the picture by lib/mario-party-engine's
// recomp_hud_scene_zoom, and what a function draws in its own rectangles by the engine's mp_hud_zoomed_picture_start and
// mp_hud_zoomed_picture_end around it (us.toml's hooks), the 3D by the camera's viewport (func_80012640_main), as Mario
// Party 2 zooms its held minigames. At Original each is drawn at 4:3, as overlays_4x3's are. The widest is where what
// must stay in view (the HUD, the scores, the players at the edges of their play) is still in view at the top and
// bottom:
// - 0x16, Toadstool Titan: its room, a picture of the screen's size func_8010AD8C_toadstool_titan draws in rectangles of
//   its own, and past 4:3 the crowd of Marios coming into it, which the zoom keeps out of view as 4:3 does. At 1.78 the
//   room's middle three quarters of its height show (rows 30-210 of 240): the top of the back wall and the floor's front
//   border are cut, and the players at the front corners, where they start, still stand whole above the window's
//   bottom (measured at 16:9); wider would cut them.
static const ShortScene zoomed_scenes[] = {
    { 0x16, 1.78f },
};

static const ShortScene short_scenes[] = {
    { 0x01, 2.05f }, { 0x03, 1.55f }, { 0x15, 1.6f }, { 0x1A, 1.45f },  { 0x20, 1.8f },
    { 0x26, 1.8f },  { 0x37, 1.78f }, { 0x3E, 2.55f }, { 0x3F, 1.65f },
    { 0x41, 3.25f }, { 0x46, 2.4f },
};

// The scenes drawn at 4:3 that show something wrong in the screen's outermost lines or columns, which a TV's overscan
// hid, and how many of each the engine draws black with the picture's sides (recomp_picture_overscan): top, bottom,
// left, right.
// - 0x0F, Picking Panic: the red and yellow stripe between the teams' halves goes up to the screen's top line and down
//   to its bottom one as the halves join for the winners, and stays on the last two lines under them. While the
//   winners' half grows, the screen's last column is a thin pale blue line down the shrinking half's trees.
// - 0x25, Awful Tower: the rightmost quarter (the fourth player's) shows another picture in the screen's last two
//   columns, beside its tower's backdrop.
typedef struct {
    u8 overlay;
    u8 edges[4];
} OverscanScene;

static const OverscanScene overscan_scenes[] = {
    { 0x0F, { 2, 2, 0, 1 } },
    { 0x25, { 0, 0, 0, 2 } },
};

// The scenes that split the screen between players whose pieces reach a wide window's sides (split_piece), each
// piece's 3D seeing further to its outer side and the lines between them the game's, rather than drawn inside 4:3 with
// black at the window's sides.
// - 0x0E, Hyper Hydrants: its two halves side by side, the striped pole the game draws between them kept in the
//   window's middle. Each half's room, its tiled floor, the pipes along it and the wall behind, is 3D and goes on past
//   4:3 to the window's side.
// - 0x10, Cosmic Coaster: its two tracks side by side, the strip of track the game draws between them kept in the
//   window's middle. Each track's space, its stars, rocks and the Bowser panels, is 3D and goes on past 4:3.
// - 0x17, Aces High: its four players' quarters, the black lines between them and the radar where they meet kept in
//   the window's middle. Each quarter's sky and its bank of cloud are 3D and go on past 4:3. Once a player wins, the
//   point where the quarters meet moves to the screen's far corner of theirs, the line down the screen moved with
//   their widened quarter's edge and not drawn once it is at the side, nor the line across once it is at the top or
//   bottom (us.toml's hook in func_8010D1D8_aces_high), the winner's view, x 0 to 318 or 2 to 320 by y 0 to 238 or 2
//   to 240, then widened as the whole screen (split_edges, split_rows).
// - 0x24, Frigid Bridges: its four players' quarters, x 1 to 159 and 161 to 319, y 1 to 119 and 121 to 239.
// - 0x30, Eye Sore: its four players' views, the brick strips between them kept in the window's middle. Each view's
//   room is 3D and drawn whole in its widened view, the dark the game shows past its walls at 4:3's corners beside it.
// - 0x33, End of the Line: its two views side by side, x 0 to 159 and 161 to 320, the line the game draws between them
//   kept in the window's middle; then its finish shot, the winner's view slid out to the whole screen, a camera from x
//   1 to 320 widened as the whole screen (split_edges), the line, slid to the screen's side with it, not drawn there
//   (us.toml's hook in func_8010B640_end_of_the_line). Drawn from x 1, and with the line at x 0, it left a black
//   column at 4:3's left edge. Its right view draws no triangle of no area in its pass (the engine's
//   camera_view_split_right_bare): with one, its lane sign, the 1 on its post by the tunnels, was a square of the
//   screen's own colours in specks.
// - 0x36, Motor Rooter: the solo player's half, x 0 to 152, and the team's, 168 to 320, the lightning strip the game
//   draws in the 16 pixels between them kept in the window's middle.
// - 0x37, Silly Screws: its two halves, x 0 to 159 and 161 to 320, the rope the game draws between them (a sprite at
//   the screen's middle) kept in the window's middle. Each half's wall, a checkered model (0x580001) with its pipes, is
//   3D, and drawn up to 1.78 (short_scenes).
// - 0x3A, Fowl Play: its two halves, x 0 to 160 and 160 to 320, and the wooden post the game draws over where they
//   meet, in the window's middle.
static const u8 split_scenes[] = { 0x0E, 0x10, 0x17, 0x24, 0x30, 0x33, 0x36, 0x37, 0x3A };

void widescreen_overlay(s32 overlay) {
    static const u8 none[4] = { 0, 0, 0, 0 };
    const u8* edges = none;
    f32 widest = 0.0f;
    u32 i;

    for (i = 0; i < sizeof(overlays_4x3); i++) {
        if (overlays_4x3[i] == overlay) {
            widest = 4.0f / 3.0f;
        }
    }
    for (i = 0; i < sizeof(short_scenes) / sizeof(short_scenes[0]); i++) {
        if (short_scenes[i].overlay == overlay) {
            widest = short_scenes[i].widest;
        }
    }
    scene_zoomed = 0.0f;
    for (i = 0; i < sizeof(zoomed_scenes) / sizeof(zoomed_scenes[0]); i++) {
        if (zoomed_scenes[i].overlay == overlay) {
            scene_zoomed = recomp_bg_zoom_2d() ? zoomed_scenes[i].widest : 0.0f;
            widest = recomp_bg_zoom_2d() ? zoomed_scenes[i].widest : 4.0f / 3.0f;
        }
    }
    recomp_hud_scene_zoom(scene_zoomed);
    for (i = 0; i < sizeof(overscan_scenes) / sizeof(overscan_scenes[0]); i++) {
        if (overscan_scenes[i].overlay == overlay) {
            edges = overscan_scenes[i].edges;
        }
    }
    split_scene = FALSE;
    for (i = 0; i < sizeof(split_scenes); i++) {
        if (split_scenes[i] == overlay) {
            split_scene = TRUE;
        }
    }
    camera_view_split_right_bare(overlay == 0x33);
    board_back_scene_widest(widest);
    recomp_picture_overscan(edges[0], edges[1], edges[2], edges[3]);
}
