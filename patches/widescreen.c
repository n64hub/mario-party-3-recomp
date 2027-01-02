// What a picture wider than 4:3 needs besides RT64's Aspect Ratio Expand, which widens the 3D: a camera's view drawn to
// the window's edges, its 3D moving with the board under it. The engine's patches/camera_view.c says how; here are
// Mario Party 3's two functions that start a camera's view, src/camera.c's func_80012640_main (its viewport and
// projection) and func_800127C4_main (its scissor). A board pans its 3D by moving its camera's viewport
// (src/overlays/ovl_80_shared_board/FA250.c, beside MBBackOffsetSet). A scene that splits the screen between players
// (split_scenes) has each piece widened to the window's side (split_piece), its 3D on the engine's split screen's
// projection and its scissor the engine's split screen's (camera_view_split_scissor, a pass of RT64's own with its edges
// as origins, or from the window's centre where RT64 fits the pass to 4:3, as it does a half's and a quarter's, so that
// Motor Rooter's and Fowl Play's halves and Frigid Bridges' quarters reach the window's sides under the HUD placement
// 16:9 too), so an edge short of the screen's middle is drawn where the piece's widened 3D ends, but for Motor Rooter's
// halves, 8 pixels short of it, which end at the bar between them (split_strip); any other split screen stays inside
// 4:3, as camera_view.c keeps it.

#include "patches.h"
#include "game/board.h"
#include "game/camera.h"
#include "rt64_extended_gbi.h"
#include "../lib/mario-party-engine/patches/camera_view.h"
#include "../lib/mario-party-engine/patches/board_back.h"
#include "overlays/ovl_80_shared_board/FA250.h"
#include "slot_synch.h"

extern s16 D_800D418E_main;
extern Gfx D_800A09C8_main[];
extern Gfx* gMainGfxPos;
extern u8 D_800CC0A8_main;
extern s32 D_800A0AE8_main[][2];

s32 recomp_camera_list_ends(void);
f32 mp_aspect_ratio(void);
f32 mp_play_aspect_ratio(void);
f32 mp_hud_share(void);
s32 recomp_bg_zoom_2d(void);
void recomp_hud_scene_zoom(f32 widest);
void recomp_hud_scene_centre(s32 line);
void recomp_hud_scene_pattern(s32 width);
void recomp_hud_scene_pieces(s32 on);
void recomp_hud_picture_sides(s32 sides);
void scene_patches_overlay(s32 overlay);
void mp3_map_view(s32 marks, s32 top, s32 bottom, s16* places);
s32 mp3_map_line(void);
void mp3_scene_sides(u16* textures, s32 widest, s32 line);
void crowd_cover_sides(void);
// game_guy_curtains.c's: the scene that starts has the curtains at a wide window's sides, or not, and whether they
// are over the sprites in front of its 3D.
void game_guy_curtains_hang(s32 overlay, s32 curtains, s32 in_front);

// What a 4:3 scene has at the window's sides (the engine's recomp_hud_picture_sides): black, or a picture as wide as
// the screen with its edges carried out to the window's.
#define SIDES_BLACK 0
#define SIDES_CARRIED 1

// The widest the scene playing is zoomed to fill, its width over its height (zoomed_scenes, below), 0 for none.
static f32 scene_zoomed = 0.0f;

// The line of the 4:3 screen the zoomed scene is zoomed about (zoom_centres, below), in quarter pixels as a viewport's
// are: the screen's middle unless the scene names another.
static s32 scene_centre_y = 240 * 2;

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

// How far from the screen's middle those pieces' inner edges are, in pixels, where the game draws a bar between them
// (widescreen_overlay), 0 in any other scene: Motor Rooter's 8, its halves x 0 to 152 and 168 to 320. The engine draws
// an inner edge as much further from the window's centre as the window is wider than 4:3, and the bar stays the game's
// width, so from about 8:3 on a strip of the frame's clear, white, stood between it and each half, 16 pixels wide at
// 2560x720.
#define MOTOR_ROOTER_STRIP 8
static s32 split_strip = 0;

// Whether those pieces meet under a line the game draws 2 pixels wide, each ending a pixel short of its middle
// (widescreen_overlay): End of the Line's, x 0 to 159 and 161 to 320. Drawn further out with the window's width, those
// edges left strips of the frame's clear, sky blue, beside the line, 2 and 7 pixels wide at 2560x720.
static s32 split_line = FALSE;

// Whether those pieces meet under lines the game draws through one moving point, each piece's inner edge a pixel short
// of it (widescreen_overlay): Aces High's quarters, whose point starts at the screen's middle and moves to the far
// corner of the winner's once a player wins. Drawn further out with the window's width, those edges left strips of the
// frame's clear, sky blue, beside the line down the screen.
static s32 split_point = FALSE;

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
    // An edge beside a bar as far from the middle as is drawn where the game has it, or less than a pixel nearer.
    if (split_strip > 0) {
        s32 strip = (s32)(split_strip / (1.0f + camera_view_split_x(SPLIT_W / 2 + 1, 0.0f)));

        if (*right == SPLIT_W / 2 - split_strip) {
            *right = SPLIT_W / 2 - strip;
        }
        if (*left == SPLIT_W / 2 + split_strip) {
            *left = SPLIT_W / 2 + strip;
        }
    }
    // An edge a pixel short of a line's middle is drawn at it. The line is always at an even x, 160 and then 4 pixels
    // further each frame as it slides to the screen's side, when the loser's view already ends at it and the winner's
    // alone is a pixel short: an odd edge is the one short of it.
    if (split_line) {
        if (*right & 1) {
            *right += 1;
        }
        if (*left & 1) {
            *left -= 1;
        }
    }
    // An inner edge a pixel short of the point the pieces meet at is drawn at it, under the line there. The point's x
    // isn't whole as it moves, and the edges and the line are each cut to a whole pixel, the edges still a pixel short.
    // A piece the winner's has left no room, its edge at the screen's side itself, stays there.
    if (split_point) {
        if ((*right > 0) && (*right < SPLIT_W)) {
            *right += 1;
        }
        if ((*left > 0) && (*left < SPLIT_W)) {
            *left -= 1;
        }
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

// Whether the scene playing is one of zoomed_split_scenes (widescreen_overlay).
static s32 zoomed_split = FALSE;

// The zoomed split scenes whose pole between their halves the game draws as a picture of its own, left out of the zoom:
// 0x08, Thwomp Pull, the pole that carries the flag and the players' heads (us.toml's comment on
// func_801089B4_thwomp_pull), from x 140 to 180. unzoomed_pole: whether the scene playing is one (widescreen_overlay).
#define POLE_HALF 20
static const u8 unzoomed_poles[] = { 0x08 };
static s32 unzoomed_pole = FALSE;

// How far that pole slides from the screen's middle as the winners' half grows over the screen, as it is drawn, in the
// console's pixels. The game slides it 178 pixels (POLE_SLIDE quarters), at 4:3 all but its last 2 past the screen's
// side, where a TV hid them; a zoomed scene's side is further out, where the pole stopped short of it, a purple line
// down the window beside the winners (mario-party-trinity-recomp#371). It slides until the players' heads are past that
// side instead: they are drawn on the pole's sides, up to 3 pixels out from them, POLE_HEADS with room for a wider one
// (2 pixels past the side left a strip of Donkey Kong's head there, mario-party-trinity-recomp#996).
#define POLE_SLIDE (178 * 4)
#define POLE_HEADS 8
static f32 pole_travel(void) {
    return SPLIT_W / 2 * scene_zoom() + POLE_HALF + POLE_HEADS;
}

// A half's edge at its pole's side, side -1 for the left half's right edge and 1 for the right half's left edge,
// moved toward the middle as far as the zoom moves it out (camera_view_split_scissor draws an edge as far from the
// window's centre as zoomed from the screen's middle), so that it lands under the pole, 1 to 3 pixels in from its side:
// at the side itself (15 pixels zoomed 1.33 times, 20) RT64 rounded the left half's edge down to a window's pixel short
// of the pole, a flickering black line down the pole's left side (mario-party-trinity-recomp#996); an edge at the
// screen's side as it is. Once a half has won, the pole slides over the other (at t from
// 0 to 1): the game takes that half's edge from the pole's outer side to the screen's side (138 pixels on), under the
// pole from one side of it to the other, and the winners' edge after the pole to the other side of the screen (180 on).
// Each is as far along under the pole as it is drawn (pole_travel), the losing half's closed at the screen's side:
// zoomed from the game's edges, a gap opened between the pole and the winners' half and a strip of the losing one
// stayed.
#define LOSER_SLIDE 138.0f
#define WINNER_SLIDE 180.0f
static s32 pole_edge(s32 edge, s32 side) {
    s32 rest = SPLIT_W / 2 + side * POLE_HALF;
    f32 out = (f32)((edge - rest) * side); // how far the edge is out from the middle past its place at rest
    f32 zoom = scene_zoom();
    f32 at;
    s32 lost;

    if ((edge <= 0) || (edge >= SPLIT_W)) {
        return edge;
    }
    if (out == 0.0f) {
        return SPLIT_W / 2 + side * ((s32)(POLE_HALF / zoom) - 1);
    }
    // How far out from the middle, toward the half's own side, the edge is drawn, and where that is before the zoom.
    lost = out > 0.0f;
    if (lost) {
        f32 t = out / LOSER_SLIDE;
        at = pole_travel() * t + POLE_HALF - 2 * POLE_HALF * t;
    } else {
        f32 t = -out / WINNER_SLIDE;
        at = -pole_travel() * t + POLE_HALF - 2.0f * t;
    }
    edge = SPLIT_W / 2 + side * (s32)(at / zoom + ((at < 0.0f) ? -0.99f : 0.0f));
    if (lost) {
        return (edge <= 0) ? 0 : ((edge >= SPLIT_W) ? SPLIT_W : edge);
    }
    return (edge < 1) ? 1 : ((edge > SPLIT_W - 1) ? SPLIT_W - 1 : edge);
}

// Thwomp Pull's pole, from us.toml's hooks in func_801089B4_thwomp_pull, which draws it in rectangles from slide, how
// far it has slid from the screen's middle in quarter pixels: where the scene is zoomed, drawn as at rest (0 returned,
// the slide the game then draws with) and moved as far as pole_travel takes it by RT64's rectangle alignment, under a
// scissor of the whole window, as the rectangles' own places and the game's scissor end at 4:3's sides. The end puts
// both back. Only what is drawn differs, not the game's memory.
static s32 pole_moved = FALSE;

s32 widescreen_thwomp_pole_start(s32 slide) {
    s32 offset;

    pole_moved = FALSE;
    if ((slide == 0) || (scene_zoom() <= 1.0f)) {
        return slide;
    }
    pole_moved = TRUE;
    offset = (s32)(pole_travel() * 4.0f * slide / POLE_SLIDE);
    gEXEnable(gMainGfxPos++);
    gEXPushScissor(gMainGfxPos++);
    gEXSetScissor(gMainGfxPos++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT, 0, 0, 0, SPLIT_H);
    gEXSetRectAlign(gMainGfxPos++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, offset, 0, offset, 0);
    return 0;
}

void widescreen_thwomp_pole_end(void) {
    if (pole_moved) {
        pole_moved = FALSE;
        gEXSetRectAlign(gMainGfxPos++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, 0, 0, 0);
        gEXPopScissor(gMainGfxPos++);
    }
}

// Whether the scene playing is one of zoomed_piece_scenes (widescreen_overlay).
static s32 zoomed_pieces = FALSE;

// The line a zoomed scene's camera is zoomed about, in quarter pixels: in a scene of zoomed_piece_scenes a line of the
// rows its scissor keeps, the piece of the screen it draws (that piece's top and bottom kept where the game has them,
// func_800127C4_main), else the scene's (scene_centre_y). The piece's middle while it is half the screen or less, its
// top once it is the whole screen, and between them as it grows, the line the engine zooms that piece's picture about
// (hud.cpp's piece_centre): the winners' piece, grown to the whole screen, keeps 4:3's top, where Picking Panic's
// winners jump (#477).
static s32 camera_centre_y(HuCamera* camera) {
    s32 top, height, past;
    if (!zoomed_pieces) {
        return scene_centre_y;
    }
    top = (s32)camera->screenTop * 4;
    height = (s32)camera->screenBottom * 4 - top;
    past = 960 - height; // quarter pixels: 960 the screen's 240 lines, 480 half of them
    past = (past < 0) ? 0 : ((past > 480) ? 480 : past);
    return top + (height * past) / 960;
}

// Whether each camera's piece was drawn as a widened split screen's (func_800127C4_main) the last time its projection was
// set, by camera; -1 for not known (widescreen_overlay).
#define SPLIT_CAMERAS 16
static s8 drawn_split[SPLIT_CAMERAS] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };

// The viewports a zoomed scene's cameras are drawn with (func_80012640_main), one for each of the 3 frames in flight as
// the game keeps its own in each camera. They are patch memory: the game's viewport keeps the game's numbers whatever
// the window's shape, so PCs playing together with different windows hold the same game memory (online play compares
// it; np_test with a 4:3 window beside a 16:9 one parted in Toadstool Titan on that viewport alone).
#define ZOOMED_CAMERAS 16
static Vp zoomed_viewports[3][ZOOMED_CAMERAS];

// An edge of a zoomed scene's scissor as far from the screen's middle (middle) as its zoom takes it, kept to the
// screen, 0 to end.
static s32 zoomed_edge(s32 edge, s32 middle, s32 end, f32 zoom) {
    f32 at = middle + (edge - middle) * zoom;

    if (at <= 0.0f) {
        return 0;
    }
    if (at >= (f32)end) {
        return end;
    }
    return (s32)at;
}

RECOMP_PATCH void func_80012640_main(s16 camIndex, Gfx** dispList) {
    HuCamera* camera = &gCameraList[camIndex];
    HuCamMtxs* camMtx = &camera->mtxs[D_800D418E_main];
    Vp* viewport = &camera->viewports[D_800D418E_main];
    s32 view, split, left, right;
    f32 zoom = scene_zoom();
    s32 centre = camera_centre_y(camera);

    viewport->vp.vscale[0] = (s16)camera->screenScale.x;
    viewport->vp.vscale[1] = (s16)camera->screenScale.y;
    viewport->vp.vscale[2] = (s16)camera->screenScale.z;
    viewport->vp.vtrans[0] = (s16)camera->screenPos.x;
    viewport->vp.vtrans[1] = (s16)camera->screenPos.y;
    viewport->vp.vtrans[2] = (s16)camera->screenPos.z;

    // @recomp A scene of zoomed_scenes' 3D zoomed as its picture is (scene_zoom), about the screen's centre, or about
    // the line zoom_centres names, as the engine zooms its picture (recomp_hud_scene_centre): its viewport's middle
    // too, which Toadstool Titan's zoom on its winner moves, so the window shows what the game shows
    // at 4:3 and no more. Drawn with a copy (zoomed_viewports).
    if ((zoom != 1.0f) && (camIndex >= 0) && (camIndex < ZOOMED_CAMERAS) && (D_800D418E_main >= 0) &&
        (D_800D418E_main < 3)) {
        Vp* zoomed = &zoomed_viewports[D_800D418E_main][camIndex];

        *zoomed = *viewport;
        zoomed->vp.vscale[0] = (s16)(camera->screenScale.x * zoom);
        zoomed->vp.vscale[1] = (s16)(camera->screenScale.y * zoom);
        zoomed->vp.vtrans[0] = (s16)(SPLIT_W * 2 + (camera->screenPos.x - SPLIT_W * 2) * zoom);
        zoomed->vp.vtrans[1] = (s16)(centre + (camera->screenPos.y - centre) * zoom);
        viewport = zoomed;
    } else {
        zoom = 1.0f;
    }
    // @recomp The engine told how the viewport was zoomed (camera_view_zoom), so a camera on less than the zoomed screen
    // (Thwomp Pull's halves) has its own viewport in its projection, as at 4:3, the zoomed screen's as its viewport. The
    // line this camera was zoomed about (camera_centre_y), so that a piece of zoomed_piece_scenes on the whole screen is
    // the zoomed screen's own.
    camera_view_zoom(zoom, centre);

    // @recomp A widened camera's viewport in the middle, what it was moved by in its projection; a piece of a split
    // screen widened to the window's side (split_piece) on the engine's split screen's viewport from the window's centre.
    // A scene of split_scenes' whole screen 1 pixel short of its side (split_edges) widened as the whole screen.
    split = split_edges(camera, &left, &right);
    view = camera_view_widened(left, right);
    // @recomp A 4:3 picture keeps the border's scissor as the game has it (camera_view_scissor), so RT64 narrows the
    // camera's viewport to 4:3 itself, and a projection narrowed for the window too was narrowed twice: with 2D
    // Backgrounds at 4:3 the spaces on a board's map view stood beside its paths, drawn 0.75 times as wide at 16:9.
    if (view && (left != 0) && board_back_4x3()) {
        view = FALSE;
    }
    if (!view && split && split_piece(left, right)) {
        view = CAMERA_VIEW_SPLIT;
    }
    // @recomp A camera of a scene of zoomed_split_scenes whose piece is drawn as a widened split screen's where it wasn't
    // the frame before, or no more where it was (func_800127C4_main), starts a new shot (camera_view_cut): Thwomp Pull's
    // winning half, leaving the split screen to slide over the screen, was drawn an eighth smaller in the frame between.
    if (zoomed_split && (camIndex >= 0) && (camIndex < SPLIT_CAMERAS)) {
        s8 drawn = (split && split_piece(left, right)) ||
                   ((scene_zoom() > 1.0f) && !camera_view_widened(left, right) && camera_view_split(left, right));

        if ((drawn_split[camIndex] >= 0) && (drawn_split[camIndex] != drawn)) {
            camera_view_cut();
        }
        drawn_split[camIndex] = drawn;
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
    // @recomp A piece of a split screen (camera_view_split: one at the screen's side, or with an edge on its middle) of
    // a zoomed scene of zoomed_split_scenes as a widened split screen's: its edges as far from the window's centre as
    // zoomed from the screen's middle (the pieces are drawn as many times wider as the scene is zoomed, both the
    // window's over 4:3 up to the scene's widest), and an edge at the screen's side at the window's. Zoomed and kept to
    // the screen (zoomed_edge), Thwomp Pull's halves and Awful Tower's quarters stopped at 4:3's sides, the zoomed
    // picture past them. A scene of unzoomed_poles has a half's edge at its pole's side (POLE_HALF from the middle)
    // as far from the middle as zoomed lands it under the pole's side, which is drawn at 4:3's size (pole_edge): zoomed
    // from 4:3's edge, Thwomp Pull's halves stopped short of its pole, with black between them at 16:9 and 32:9.
    if (zoomed_split && (scene_zoom() > 1.0f) && !camera_view_widened(left, right) && camera_view_split(left, right)) {
        if (unzoomed_pole) {
            right = pole_edge(right, -1);
            left = pole_edge(left, 1);
        }
        camera_view_split_scissor(dispList, left, top, right, bottom);
        return;
    }
    // @recomp A zoomed scene's scissor zoomed as its viewport is (func_80012640_main), about the same middle, an edge
    // zoomed past the screen's side at it: the opening's, 8 pixels inside the screen (the engine's INSET_*, widened only
    // while the opening was held at 4:3), cut its zoomed 3D at 4:3 short of those 8 pixels, Luigi and Peach cut off
    // straight across the castle's lawn with the lighter grass of the zoomed picture past them.
    if ((scene_zoom() > 1.0f) && !camera_view_widened(left, right)) {
        left = zoomed_edge(left, SPLIT_W / 2, SPLIT_W, scene_zoom());
        right = zoomed_edge(right, SPLIT_W / 2, SPLIT_W, scene_zoom());
        // @recomp A piece of a scene of zoomed_piece_scenes zoomed about its own middle (camera_centre_y), its top and
        // bottom where the game has them: Picking Panic's halves were zoomed about the line between them, the top
        // half's canopy and the bottom half's basket pushed out at the screen's top and bottom (#477).
        if (!zoomed_pieces) {
            top = zoomed_edge(top, scene_centre_y / 4, SPLIT_H, scene_zoom());
            bottom = zoomed_edge(bottom, scene_centre_y / 4, SPLIT_H, scene_zoom());
        }
    }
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

// The scenes not widened yet, by their overlay (OvlLoad, overlays.c, calls widescreen_overlay as each loads): the game
// draws them at 4:3 whatever the window's width, and the engine keeps black at the window's sides while one plays
// (board_back.h's board_back_scene_widest, at 4:3), its src/wipe.cpp drawing it over whatever the scene's 3D reaches
// past 4:3 at the end of each frame (us.toml's hook at func_8001B0B4_main's gDPFullSync), and the camera's view and the
// HUD stay inside 4:3. Each one's reason is what widening it has to solve, and what was tried.
// - 0x58, the boot logos: the Nintendo 64, Nintendo and Hudson Soft logos before the opening are each a 2D picture of
//   the screen's size, drawn in its middle over black. Stretched over a wide window, each logo was drawn as much wider
//   as the window is. Held, the black past 4:3 goes on from the black around the logos, so a wide window shows the
//   logos as the console does on a black screen; zoomed, they would only grow.
static const u8 overlays_4x3[] = { 0x58 };

// The minigames whose 3D ends short of a wide window's edges, and the widest each is drawn, its width over its height:
// where its stage ends at its narrowest across the minigame's play, at a 32:9 window. The engine draws one to the
// window's edges up to that width and black past it (board_back_scene_widest), the camera's view stopping there, so a
// window no wider shows it as before, and a wider one shows black bars rather than the frame's clear around the stage.
// None has its stage made wider in x past its cap, as Mario Party and Mario Party 2 do with a few seas: Hand, Line and
// Sinker's grass and The Beat Goes On's water are each one model with the pond or the island in it, which stretched
// as much, and the others are rooms, backdrops or courses with something at their edges. Spotlight Swim (0x03) was
// here at 1.55, where its brick floor ends; that floor's outer edge is drawn out past a 32:9 window's sides as its
// model loads (backdrops.c), the pool in its middle kept. Treadmill Grill (0x15) was here at 1.6, where its checkered
// floor's far left corner ends; that floor is drawn out past a 32:9 window's sides the same way. Curtain Call (0x22) was here at 1.44, where its outer red curtains end, past them the wings where the Boos,
// Koopas and Goombas wait to walk on, which a wider picture showed and so spoiled the count; those curtains are drawn
// out past a 32:9 window's sides as their model loads (backdrops.c) instead.
// - 0x01, Hand, Line and Sinker: the grass platform's far edge, 2.05, past it the clear's blue.
// - 0x20, The Beat Goes On: the water's far edge under the sky, 1.8.
// - 0x26, Cheep Cheep Chase: the corridor's blocks, drawn as far as the camera sees from the middle, 1.8, so that they
//   don't come and go at a wider window's sides.
// - 0x37, Silly Screws: each half's checkered wall (model 0x580001) with its pipes and screws, 1.78: wider, the black
//   below the wall's inner edge between the screws, a little of which 4:3 shows at its corner, grows into the half,
//   and at 32:9 the black past the wall's edges fills each half's outer corners. The wall's end left of the first
//   screws goes on past what 1.78 shows as its model loads (backdrops.c), and the wall's pieces, pipes, screws and
//   nuts are shown as far to each side as the half is drawn (silly_screws.c).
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
// must stay in view (the players at the edges of their play, the pads and cards they play with) is still in view at
// the top and bottom; the HUD drawn over the 3D (timers, coin counts, scores, text windows) is not zoomed and stays
// where the game puts it. Zoomed about the screen's middle, 1.78 shows lines 30 to 210 of 240, 1.62 lines 21 to 219,
// 1.55 lines 17 to 223, 1.5 lines 13 to 227 and 1.45 lines 10 to 230 (zoom_centres, below, for those zoomed about
// another line). Each was played at 16:9 and 32:9 against the build before it:
// - 0x07, Ridiculous Relay, 1.5: the blue band at the course's top and the waves at its bottom; the racers in the sky,
//   the Bullet Bill and the Paratroopa, fly in the band 1.78 would cut. At its highest, the glider's wingtip leaves the
//   top.
// - 0x08, Thwomp Pull, 1.78: the sky over each half's course and the snow at its front; the pole between the halves and
//   its score stay in view. Each half's sky (us.toml's hooks on func_80107FF4_thwomp_pull) is zoomed with its 3D, and
//   each half's 3D cut at the window's side and the screen's middle as a widened split screen's (func_800127C4_main):
//   its sky had stayed at 4:3's size, and its 3D stopped at 4:3's sides. The pole with the flag and the players' heads
//   on it (func_801089B4_thwomp_pull) is the score and stays at 4:3's size, as the countdown over it does: zoomed, the
//   heads started under the window's bottom (#476) and the flag rose under the countdown.
// - 0x09, River Raiders, 1.78: the river's banks at the top and bottom.
// - 0x0F, Picking Panic, 1.78: a strip off the top and bottom of each team's half, each half zoomed about its own
//   middle (zoomed_piece_scenes). The halves' scenes are zoomed by the hooks on func_80107A48_picking_panic and
//   func_80109C00_picking_panic, but for each team's fruit counter (us.toml), which stays at 4:3's size: zoomed, the
//   upper half's went up past the window's top, cut in half. In a window wider than 4:3 each counter is drawn at the
//   window's left edge, over its half's trees, as far in as it is from 4:3's right (mp_hud_side_span_start, #477).
// - 0x12, Etch 'n' Catch, 1.78: the crayons over the notebook and the desk under it, and the Toad outlines with them
//   (us.toml's hook on func_800579E4_main, #461).
// - 0x13, Log Jam, 1.78: the sky's top and the grass's front. The hills and the grass are pictures the screen's width
//   drawn in triangles, which the engine zooms by their own place and scales (us.toml's sprite hook,
//   mp_hud_sprite_zoom_fields): left at 4:3's size, black corners showed under the zoomed sky.
// - 0x14, Slot Synch, 1.45 about its top line (zoom_centres): all of the house's roof, which the game's own picture cuts
//   just under its peak at line 0, and the stage's front under the players' feet, to line 221. At 1.78 about the middle both
//   were cut or at the window's edges (mario-party-trinity-recomp#1038); past 1.45 its stage goes on to the window's sides
//   (sided_scenes) instead of black. The stage's wall is drawn in triangles, zoomed as Log Jam's hills are.
// - 0x16, Toadstool Titan: its room, a picture of the screen's size func_8010AD8C_toadstool_titan draws in rectangles of
//   its own, and past 4:3 the crowd of Marios coming into it, which the zoom keeps out of view as 4:3 does. At 1.78 the
//   room's middle three quarters of its height show (rows 30-210 of 240): the top of the back wall and the floor's front
//   border are cut, and the players at the front corners, where they start, still stand whole above the window's
//   bottom (measured at 16:9); wider would cut them.
// - 0x25, Awful Tower, 1.78 about line 208 (zoom_centres): the tops of the quarters' towers, and a strip of the ground
//   under the players. The players at the towers' feet stay whole: about the middle they were cut at the window's
//   bottom. Each quarter's trees (us.toml's hooks on func_80107858_awful_tower) are zoomed with its 3D, and its 3D cut
//   as a widened split screen's, as Thwomp Pull's halves are.
// - 0x31, Vine With Me, 1.55: the top of the upper team's jungle and the bottom of the lower team's; the band between
//   the views, its players' heads and the goal stay in view, and each view's vines and Piranha Plants are zoomed with
//   it. The upper team swings as high as line 26; 1.55 shows lines 17 to 223, 1.78 showed 30 to 210 and cut them at
//   the window's top.
// - 0x4F, a board's results on the star stage, 1.78, while its curtain and cannon play: the star over the cannon's
//   top point at its highest. The curtain and the spotlight, 2D, are drawn on to the cap's sides, not zoomed, and the
//   scene's centre stays the screen's, which keeps the cannon on the spotlight's floor. Held at 4:3, a player waiting
//   for the cannon stood at the window's right edge. The cloud ceremony after them is not zoomed and fills the window
//   (widescreen_board_ceremony, below): zoomed, its 3D was cut.
// - 0x62, a duel's results on the star stage, 1.78, while its curtain and cannon play: the same scene as 0x4F's, in an
//   overlay of its own (the decomp's duelresult). Drawn unzoomed past 4:3, its curtain, a 2D picture of 4:3's size,
//   showed black at its sides and the player waiting for the cannon at the window's edge while it opened, and was gone
//   before it reached the window's edges. Its cloud ceremony is not zoomed either (widescreen_board_ceremony).
// - 0x6B to 0x6F, Story Mode's scenes at the castle (a duel's start, its stamp, a loss), 2.2 about line 60
//   (zoom_centres): the grass's front, and the sky over the castle's roofs. A window of 16:9 or the 1.9 #485 was
//   played in is filled, no pillarboxes; the Millennium Star at its highest and the players' feet stay in view. At
//   1.55 the window had pillarboxes three times as wide as the opening's. Their castle, a sprite 320 by 240, is zoomed
//   with the 3D, its doors on the doorway; 0x6B was in none of these lists, and the castle stretched over the window
//   stood wider than the doors. The Stamp Card is held at 4:3 (us.toml's hook on func_800579E4_main), its stamps on
//   their slots (#485).
// - 0x7A, the opening, 2.0 about line 108 (zoom_centres): the sky over the castle and the lawn's front. At 1.78 a
//   wider window kept black at its sides, then the title (unzoomed, filling the window) widened the picture at the cut
//   to it (#471); 2.39 cut Lakitu's head as he flies in. Its scissor, 8 pixels inside the screen's edges, is zoomed with
//   it (zoomed_edge), or it cut the zoomed 3D at 4:3's sides. The title, the same overlay's other entry, is not zoomed
//   (widescreen_title, below).
// Bowser Toss (0x34) was here at 1.78, which cut the top half's sky with Bowser spun in it and the bottom half's pipe
// (#474). Its picture is no picture of the screen's size but layers of sky and clouds two sprites wide that scroll as
// the camera flies, with the castle's 3D in front: they are drawn on past 4:3 instead (src/game/recomp_api.cpp,
// mp_bowser_toss_sky_start and mp_bowser_toss_sky_end), and its wall stands past the gate's tower from the start
// (us.toml's hook on func_8010A908_bowser_toss).
static const ShortScene zoomed_scenes[] = {
    { 0x07, 1.5f },  { 0x08, 1.78f }, { 0x09, 1.78f },
    { 0x0F, 1.78f }, { 0x12, 1.78f }, { 0x13, 1.78f }, { 0x14, 1.45f }, { 0x16, 1.78f },
    { 0x25, 1.78f }, { 0x31, 1.55f }, { 0x4F, 1.78f }, { 0x62, 1.78f },
    { 0x6B, 2.2f },  { 0x6C, 2.2f },  { 0x6D, 2.2f },  { 0x6E, 2.2f },  { 0x6F, 2.2f },  { 0x7A, 2.0f },
};

// The scenes of zoomed_scenes zoomed about a line of the 4:3 screen other than its middle (0 to 239), where what must
// stay in view is nearer one edge than the other: that line stays where it is, and the zoom cuts less off the side
// it is nearer, more off the other (recomp_hud_scene_centre). Zoomed by z (the widest over 4:3) about line c, the
// window shows lines c - c / z to c + (240 - c) / z; to show lines a to b, c is a * z / (z - 1), b following from it.
// - 0x14, Slot Synch: the house's roof from line 0, and the players' feet down to about 207. About line 1, 1.45 shows
//   lines 0 to 221; about the middle 1.78 showed 30 to 210.
// - 0x25, Awful Tower: the players at the towers' feet, on lines 199 to 224, the ground under them to 240. About line
//   208, 1.78 shows lines 52 to 232; about the middle it showed 30 to 210, the players cut off at the window's bottom.
// - 0x6B to 0x6F, Story Mode's scenes at the castle: the Millennium Star at its highest from about line 25, the
//   players' feet down to about 165. About line 60, 2.2 shows lines 24 to 169 and 1.78 lines 15 to 195; about the
//   middle 1.78 showed 30 to 210, the star's points cut.
// - 0x7A, the opening: the Millennium Star's top point over its stage from about line 41, the story's text boxes and
//   the characters' feet down to about 189. About line 108, 2.0 shows lines 36 to 196; about the middle it showed 40
//   to 200, the star's point cut at the window's top.
typedef struct {
    u8 overlay;
    u8 line;
} SceneCentre;

static const SceneCentre zoom_centres[] = {
    { 0x14, 1 },  { 0x25, 208 }, { 0x6B, 60 }, { 0x6C, 60 }, { 0x6D, 60 }, { 0x6E, 60 }, { 0x6F, 60 },
    { 0x7A, 108 },
};

// The minigames whose picture, a 2D picture of the screen's size, is held at its 4:3 size while their 3D goes to the
// window's sides at its own, the picture's pattern drawn again past its sides out to the window's: the engine's
// recomp_hud_scene_zoom at a widest of 4:3 itself, zoomed 1 times, and recomp_hud_scene_pattern with the pattern's
// width in pixels of the 4:3 screen, 0 where the game's patch draws what is past its sides itself. At 2D Backgrounds'
// Original each is drawn at 4:3, as overlays_4x3's are.
// - 0x06, Hide and Sneak, 31: the stage's front, a row of blocks 31 pixels apart, and the wooden floor under it go on
//   to the window's sides. The forest behind the stage, which the pattern carries too, is under its two narrow
//   curtains and the drape over them, drawn out past a 32:9 window's sides as their model loads (backdrops.c), which
//   hide it as at 4:3. Zoomed 1.78 times about line 180 it lost the rock's top over the hiding places and the
//   curtains above it (#462); left to fill the window, its picture was stretched 2.67 times as wide at 32:9, the
//   forest past the curtains with the black above it, which 4:3 keeps behind the drape.
// - 0x05, Crazy Cogs, 0, none: its floor is drawn on to the window's sides by a patch of its own (crazy_cogs.c). Zoomed
//   to fill 1.78 it lost the screw at its top, the top of the blue cog and the lowest screws (Mario Party Trinity
//   #1029).
// - 0x29, All Fired Up, and 0x2F, Storm Chasers: the octagonal pit and the round fenced arena are painted, the players
//   and what chases them 3D at their own size on them. Left to fill the window the painting alone was stretched, the
//   pit and the fence 1.33 times as wide at 16:9 and the players no wider, and its edge was not where they stop
//   (n64hub/mario-party-trinity-recomp#1033). Neither has a pattern at its sides: scene_patches.c has the blocks of
//   the pit's wall that go on to the window's, storm_chasers_sides.c paints the canyon's wall and the sand there.
// - 0x19, Ice Rink Risk, 0: the round rink on its tower and the snow with its pines are painted, the players and the
//   Spinies 3D on them. Left to fill the window the rink was an oval, 1.33 times as wide at 16:9, and its wall was not
//   where they stop (n64hub/mario-party-trinity-recomp#1113). ice_rink_sides.c paints the snow, the end of the
//   tower's shadow and a few more of the pines past its sides.
// - 0x2D, Merry-Go-Chomp, 0: the circus floor with the opening the pillar sinks into is painted, the pillar 3D in it.
//   Left to fill the window the opening was 1.33 times as wide at 16:9 and the pillar no wider, a dark hole round it
//   (n64hub/mario-party-trinity-recomp#1141). merry_go_chomp_sides.c paints the floor, the fence and the tent past its
//   sides; the floor's front, drawn in strips by the minigame over the pillar, is held with the scene by us.toml's
//   hooks on func_80106054_merry_go_chomp.
// - 0x2A, Stacked Deck, and 0x2B, Three Door Monty: no pattern of a width of its own carries their pictures on, so
//   blocks of them do (scene_patches.c), 0 here. Zoomed, Stacked Deck 1.78 times and Three Door Monty 1.55, the first
//   lost the tops of its three ? marks and the floor's front, the second the castle's roofs and the cobbles' front, and
//   a wider window was black at its sides (n64hub/mario-party-trinity-recomp#1035). Three Door Monty's wall is drawn in
//   strips of its own (us.toml's wide strips hooks), held with the scene by the engine's
//   mp_hud_wide_strips_picture_start; the moat's water under its doors is 3D (backdrops.c).
// - 0x38, Crowd Cover, 0: the desk under the paper goes on to the window's sides in pieces of its own, and what the
//   painting's edges cut off is finished there (crowd_cover.c). Zoomed to 1.62 it lost the desk over the paper and
//   under it, with black beside it in a wider window (Mario Party Trinity #1098).
// - 0x39, Tick Tock Hop, 0: the clock's wooden case goes on to the window's sides along its own lines
//   (tick_tock_hop_sides.c). Zoomed to 1.78 it lost the top of the 12 and the bottom of the 6, and the stars there
//   (mario-party-trinity-recomp#1024).
typedef struct {
    u8 overlay;
    u8 pattern;
} HeldScene;

static const HeldScene held_scenes[] = { { 0x05, 0 }, { 0x06, 31 }, { 0x19, 0 }, { 0x29, 0 }, { 0x2A, 0 },
                                         { 0x2B, 0 }, { 0x2D, 0 },  { 0x2F, 0 }, { 0x38, 0 }, { 0x39, 0 } };

// The scenes of zoomed_scenes whose 2D picture goes on past its sides in a window wider than it is zoomed to, rather
// than end at black: a texture for each side made from the picture's own (src/game/scene_sides.cpp draws them), the 3D
// going on over them to the window's sides.
// - 0x14, Slot Synch: its sky, flags, stands, wall and floor (slot_synch.c, which makes its crowd past them too).
typedef struct {
    u8 overlay;
    u16* textures;
} SidedScene;

static const SidedScene sided_scenes[] = { { 0x14, &slot_synch_sides[0][0][0][0] } };

static const ShortScene short_scenes[] = {
    { 0x01, 2.05f }, { 0x20, 1.8f }, { 0x26, 1.8f },
    { 0x37, 1.78f }, { 0x3E, 2.55f }, { 0x3F, 1.65f }, { 0x41, 3.25f }, { 0x46, 2.4f },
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
// - 0x17, Aces High: its four players' quarters, the black lines between them and the radar where they meet kept in the
//   window's middle, each quarter drawn up to the middle of the line down the screen (split_point). Each quarter's sky
//   and its bank of cloud are 3D and go on past 4:3. Once a player wins, the point where the quarters meet moves to the
//   screen's far corner of theirs, the line down the screen moved with their widened quarter's edge and not drawn once
//   it is at the side, nor the line across once it is at the top or bottom (us.toml's hook in func_8010D1D8_aces_high),
//   the winner's view, x 0 to 318 or 2 to 320 by y 0 to 238 or 2 to 240, then widened as the whole screen (split_edges,
//   split_rows).
// - 0x24, Frigid Bridges: its four players' quarters, x 1 to 159 and 161 to 319, y 1 to 119 and 121 to 239.
// - 0x30, Eye Sore: its four players' views, the brick strips between them kept in the window's middle. Each view's
//   room is 3D and drawn whole in its widened view, the dark the game shows past its walls at 4:3's corners beside it.
// - 0x33, End of the Line: its two views side by side, x 0 to 159 and 161 to 320, the line the game draws between them
//   kept in the window's middle, each view drawn up to its middle (split_line); then its finish shot, the winner's view
//   slid out to the whole screen, a camera from x 1 to 320 widened as the whole screen (split_edges), the line, slid to
//   the screen's side with it, not drawn there (us.toml's hook in func_8010B640_end_of_the_line). Drawn from x 1, and
//   with the line at x 0, it left a black column at 4:3's left edge. Its right view draws no triangle of no area in its
//   pass (the engine's camera_view_split_right_bare): with one, its lane sign, the 1 on its post by the tunnels, was a
//   square of the screen's own colours in specks.
// - 0x36, Motor Rooter: the solo player's half, x 0 to 152, and the team's, 168 to 320, the lightning strip the game
//   draws over the 16 pixels between them kept in the window's middle, each half drawn up to it (split_strip).
// - 0x37, Silly Screws: its two halves, x 0 to 159 and 161 to 320, the rope the game draws between them (a sprite at
//   the screen's middle) kept in the window's middle. Each half's wall, a checkered model (0x580001) with its pipes, is
//   3D, and drawn up to 1.78 (short_scenes).
// - 0x3A, Fowl Play: its two halves, x 0 to 160 and 160 to 320, and the wooden post the game draws over where they
//   meet, in the window's middle.
static const u8 split_scenes[] = { 0x0E, 0x10, 0x17, 0x24, 0x30, 0x33, 0x36, 0x37, 0x3A };

// The zoomed scenes (zoomed_scenes) that split the screen between players whose pieces are cut as a widened split
// screen's (func_800127C4_main), each piece with a picture of its own zoomed with its 3D, drawn in the piece's pass
// with it. In any other zoomed scene the pieces' scissors are zoomed as the whole screen's: a pass of RT64's own for
// each piece places its 3D apart from what the scene draws across the whole screen. Pipe Cleaners (0x27) and Picture
// Imperfect (0x1E), zoomed until curtain_scenes had them, drew their quarters' 3D off the wall and the pipes behind it
// so, all but the quarter drawn last, which RT64 fits as its own (#469, #478).
// - 0x08, Thwomp Pull: each half's sky (us.toml's hooks on func_80107FF4_thwomp_pull).
// - 0x25, Awful Tower: each quarter's trees (us.toml's hooks on func_80107858_awful_tower).
static const u8 zoomed_split_scenes[] = { 0x08, 0x25 };

// The zoomed scenes (zoomed_scenes) that split the screen across into pieces, each zoomed about its own middle, its
// 3D (camera_centre_y) and its picture (the engine's recomp_hud_scene_pieces), and each kept to the rows the game cuts
// it to, rather than the whole screen zoomed about one line.
// - 0x0F, Picking Panic: its teams' halves, lines 0 to 119 and 121 to 240 (each camera's own), until the winners' half
//   grows to the whole screen. Zoomed 1.33 times about the line between them in a 16:9 window, the upper half lost
//   the top of its canopy (and in the opening pull back its players' heads) and the lower half its flowers and basket,
//   each half's picture drawn over the other's (#477). About each half's middle, each loses as much off its top as
//   off its bottom.
static const u8 zoomed_piece_scenes[] = { 0x0F };

// The scenes drawn at 4:3 whole, with stage curtains over the window's sides past it (game_guy_curtains.c): rooms
// made for 4:3, their 3D or their picture ending at its sides, with nothing at their top or bottom a zoom can cut. At
// 2D Backgrounds' Original the sides are black.
// - 0x0B, Eatsa Pizza: a painting of the screen's size, the plate on a wooden table, its sides cutting off two bottles,
//   a fork and a pizza cutter, which end behind the curtains. Zoomed to 1.55 it lost the plate's top and bottom (Mario
//   Party Trinity #1037), and with the table drawn on past its sides into shadow the four were cut off in plain view
//   (#1108). Its curtains are darker than the others' and throw a shadow on the table (#1125).
// - 0x1D, Messy Memory: one room in a split screen's four quarters, its window at the top and the floor's front edge
//   at the bottom. Its preview, as wide as the screen, shrinks into the quarters' middle, which a wider view of each
//   quarter would pull apart. Zoomed to 1.45 it lost the window and the floor's edge, with black beside it in a 16:9
//   window (Mario Party Trinity #1098).
// - 0x1E, Picture Imperfect: a picture of the screen's size, the portrait and the panels round it, with the players on
//   pipes at its corners. Zoomed to 1.55 it lost the picture's top border and the pipes' feet (the same issue).
// - 0x27, Pipe Cleaners: a tiled wall of the screen's size behind the quarters' pipes. Zoomed to 1.55 it lost the
//   wall's top and bottom bands, the players' A and B pads at the window's edges (the same issue). Its curtains are the
//   blue ones of Hide and Sneak's stage (#689), muted, with a shadow on the wall (#702).
// - 0x3B, Winner's Wheel: a stage whose wall and floor end at 4:3's sides, the wheel's star near its top and the
//   player's button at its bottom. Zoomed to 1.78 it lost the star's tip and the button's base (Mario Party Trinity
//   #1099). It opens close up on the wheel, and the curtains part as its camera moves back.
// - 0x42, Game Guy's Roulette; 0x43, his Lucky 7; 0x45, his Sweet Surprise. All three were zoomed to 1.78, which cut
//   the lit stars, the curtains over the stage and the number over Lucky 7's star at the top, and the roulette table's
//   front, the stage's lights and the players' feet at the bottom
//   (https://github.com/n64hub/mario-party-trinity-recomp/issues/1060). His Magic Boxes (0x44) fills a wide window
//   with its own room.
static const u8 curtain_scenes[] = { 0x0B, 0x1D, 0x1E, 0x27, 0x3B, 0x42, 0x43, 0x45 };

// Those whose curtains hang over the sprites in front of the 3D too, as some of them are the stage's own and as wide as
// the screen: Messy Memory's and Pipe Cleaners' bars between the quarters, Picture Imperfect's, and the picture of the
// whole screen it opens with.
static const u8 curtains_in_front[] = { 0x1D, 0x1E, 0x27 };

void widescreen_overlay(s32 overlay) {
    static const u8 none[4] = { 0, 0, 0, 0 };
    const u8* edges = none;
    f32 widest = 0.0f;
    u32 i;
    s32 line;
    s32 pattern;
    u16* sides = NULL;
    s32 curtains = FALSE;
    s32 in_front = FALSE;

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
    for (i = 0; i < sizeof(curtain_scenes); i++) {
        if (curtain_scenes[i] == overlay) {
            widest = 4.0f / 3.0f;
            curtains = TRUE;
        }
    }
    for (i = 0; i < sizeof(curtains_in_front); i++) {
        if (curtains_in_front[i] == overlay) {
            in_front = TRUE;
        }
    }
    scene_zoomed = 0.0f;
    for (i = 0; i < sizeof(zoomed_scenes) / sizeof(zoomed_scenes[0]); i++) {
        if (zoomed_scenes[i].overlay == overlay) {
            scene_zoomed = recomp_bg_zoom_2d() ? zoomed_scenes[i].widest : 0.0f;
            widest = recomp_bg_zoom_2d() ? zoomed_scenes[i].widest : 4.0f / 3.0f;
        }
    }
    for (i = 0; i < sizeof(sided_scenes) / sizeof(sided_scenes[0]); i++) {
        if ((scene_zoomed > 0.0f) && (sided_scenes[i].overlay == overlay)) {
            sides = sided_scenes[i].textures;
            widest = 0.0f;
        }
    }
    pattern = 0;
    for (i = 0; i < sizeof(held_scenes) / sizeof(held_scenes[0]); i++) {
        if (held_scenes[i].overlay == overlay) {
            if (recomp_bg_zoom_2d()) {
                scene_zoomed = 4.0f / 3.0f;
                pattern = held_scenes[i].pattern;
            } else {
                widest = 4.0f / 3.0f;
            }
        }
    }
    recomp_hud_scene_zoom(scene_zoomed);
    recomp_hud_scene_pattern(pattern);
    if (scene_zoomed > 0.0f) {
        scene_patches_overlay(overlay);
        if (overlay == 0x38) {
            crowd_cover_sides();
        }
    }
    scene_centre_y = SPLIT_H * 2;
    line = 0;
    for (i = 0; i < sizeof(zoom_centres) / sizeof(zoom_centres[0]); i++) {
        if ((scene_zoomed > 0.0f) && (zoom_centres[i].overlay == overlay)) {
            line = zoom_centres[i].line;
            scene_centre_y = line * 4;
        }
    }
    recomp_hud_scene_centre(line);
    mp3_scene_sides(sides, (s32)(scene_zoomed * 100.0f + 0.5f), (line != 0) ? line : SPLIT_H / 2);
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
    split_strip = (overlay == 0x36) ? MOTOR_ROOTER_STRIP : 0;
    split_line = (overlay == 0x33);
    split_point = (overlay == 0x17);
    for (i = 0; i < SPLIT_CAMERAS; i++) {
        drawn_split[i] = -1;
    }
    zoomed_split = FALSE;
    for (i = 0; i < sizeof(zoomed_split_scenes); i++) {
        if ((scene_zoomed > 0.0f) && (zoomed_split_scenes[i] == overlay)) {
            zoomed_split = TRUE;
        }
    }
    unzoomed_pole = FALSE;
    for (i = 0; i < sizeof(unzoomed_poles); i++) {
        if (zoomed_split && (unzoomed_poles[i] == overlay)) {
            unzoomed_pole = TRUE;
        }
    }
    zoomed_pieces = FALSE;
    for (i = 0; i < sizeof(zoomed_piece_scenes); i++) {
        if ((scene_zoomed > 0.0f) && (zoomed_piece_scenes[i] == overlay)) {
            zoomed_pieces = TRUE;
        }
    }
    recomp_hud_scene_pieces(zoomed_pieces);
    camera_view_split_right_bare(overlay == 0x33);
    // The cloth is read whatever 2D Backgrounds says, a setting of this PC's own, so the game's heap is the same on all.
    game_guy_curtains_hang(overlay, curtains, in_front);
    // The dark around a spotlight, a picture as wide as the screen in front of the scene, goes on over the curtains.
    recomp_hud_picture_sides((curtains && recomp_bg_zoom_2d()) ? SIDES_CARRIED : SIDES_BLACK);
    board_back_scene_widest(widest);
    recomp_picture_overscan(edges[0], edges[1], edges[2], edges[3]);
}

// The title, overlay 0x7A's title entry (opTitleObjectSetup; the opening is its other, opDemoObjectSetup), is drawn
// at 4:3 whatever 2D Backgrounds says, its picture's edges carried out to the window's sides (the engine's src/hud.cpp,
// as Mario Party's title's are). Its picture is the screen's size, the characters to its top and the copyright line
// to its bottom, and zoomed with the opening to 1.78 it lost both. Each load of the overlay runs widescreen_overlay
// first, so the opening, entered anew after the title, is zoomed again.
void opObjectInit(void);
void opTitleCreate(void);

static void widescreen_title(void) {
    scene_zoomed = 0.0f;
    recomp_hud_scene_zoom(0.0f);
    scene_centre_y = SPLIT_H * 2;
    recomp_hud_scene_centre(0);
    zoomed_pieces = FALSE;
    recomp_hud_scene_pieces(FALSE);
    recomp_hud_picture_sides(SIDES_CARRIED);
    board_back_scene_widest(4.0f / 3.0f);
}

RECOMP_PATCH void opTitleObjectSetup(void) {
    opObjectInit();
    // @recomp The title at 4:3 with its edges carried to the window's sides, not zoomed as the opening is.
    widescreen_title();
    opTitleCreate();
}

// A board's or a duel's results on the star stage (0x4F, 0x62) zoom their curtain and cannon (zoomed_scenes) and draw
// the cloud ceremony after them to the window's edges, unzoomed: us.toml's hooks at the ceremony's start
// (func_80109754_boardresult, func_8010856C_duelresult) call this while the wipe out of the cannon covers the screen.
void widescreen_board_ceremony(void) {
    scene_zoomed = 0.0f;
    recomp_hud_scene_zoom(0.0f);
    scene_centre_y = SPLIT_H * 2;
    recomp_hud_scene_centre(0);
    board_back_scene_widest(0.0f);
}

// A board's map view (Z before a roll: MBMapFullMain) draws the whole board as a picture of the screen's size, with the
// spaces and the marks (the Star, Boo) placed on it for 4:3. In a wider window the picture is zoomed to fill it (2D
// Backgrounds, patches/background.c), and all that stands on it by the same zoom: the spaces as the 3D they are, the
// marks as pieces of the scene's picture and the players' lines to where they then are (src/game/map_view.cpp). Zoomed
// alone, the picture left the spaces beside its paths (mario-party-trinity-recomp#911). The zoom stops where the spaces
// and marks would reach past the window's top and bottom, and is about a line that keeps them all in it, and the marks
// off the players' names where it can (mp3_map_line).
#define MAP_SPACE_MARGIN 6  // a space's half height on the map, and a little
#define MAP_MARK_MARGIN 13  // a mark's
#define MAP_LINES_LEAST 90  // the lines a 32:9 window shows at its whole zoom
#define MAP_LINES_16_9 180  // the lines a 16:9 window shows at its
#define MAP_LINES_GIVEN 8   // how many more a map may reach, its margins given up, for a 16:9 window to be filled
#define MAP_KIND_NONE -1
#define MAP_KIND_STAR 0xB    // drawn as two sprites, its picture and its glow
#define MAP_MARK_FRONT 0     // over the names (1) and their lines (2)

// EB2F0.c's marks: a kind (its picture in D_801007A0), the object it stands at or else a place, and a shift on the
// screen.
typedef struct MapMark {
    s8 kind;
    Object* obj;
    char unk_08[4];
    s16 shift_x;
    s16 shift_y;
    Vec pos;
} MapMark;

extern MapMark D_80102708_shared_board[32];
extern u16 D_80105212_shared_board; // the board's paths (MBMasuLinkNumGet's)

// Whether a map view is open and zoomed, and its marks' places for mp3_map_view: how many, then an x and a y each.
static s32 map_open = FALSE;
static s16 map_marks_at[1 + ARRAY_COUNT(D_80102708_shared_board) * 2];

// The line the open map view is zoomed about, for this window's shape.
static s32 map_centre(void) {
    s32 line = mp3_map_line();

    scene_centre_y = line * 4;
    recomp_hud_scene_centre(line);
    return line;
}

// How much the open map view is zoomed and about which line; 0 while none is open.
f32 widescreen_map_zoom(f32* line) {
    if (!map_open) {
        return 0.0f;
    }
    *line = map_centre();
    return scene_zoom();
}

static void map_reach(f32 y, f32 margin, f32* top, f32* bottom) {
    if ((y < 0.0f) || (y > SPLIT_H)) {
        return;
    }
    if (y - margin < *top) {
        *top = y - margin;
    }
    if (y + margin > *bottom) {
        *bottom = y + margin;
    }
}

// The map view has placed its marks, the screen still black: us.toml's hook in MBMapFullMain, with its marks' group.
// Wider than 4:3 a mark goes over the names, where the zoom may bring one to the other. That order is the game's own
// state, so it is by the shape the game plays by (the engine's docs/netplay.md, Window shapes in a match).
void widescreen_map_view(s32 marks) {
    f32 top = SPLIT_H, bottom = 0.0f;
    f32 at[2];
    s32 sprite = 0;
    s32 i, j;

    if (mp_play_aspect_ratio() > 4.0f / 3.0f + 0.01f) {
        for (i = 0; i < ARRAY_COUNT(D_80102708_shared_board); i++) {
            s32 kind = D_80102708_shared_board[i].kind;

            if (kind > MAP_KIND_NONE) {
                HuSprPriSet(marks, sprite, MAP_MARK_FRONT);
                sprite += (kind == MAP_KIND_STAR) ? 2 : 1;
            } else {
                sprite++;
            }
        }
    }
    map_marks_at[0] = 0;
    if (!recomp_bg_zoom_2d()) {
        mp3_map_view(marks, 0, SPLIT_H, map_marks_at);
        return;
    }
    for (i = 0; i < D_80105212_shared_board; i++) {
        for (j = 0; j < MBMasuLinkNumGet(i); j++) {
            MBCamera3Dto2D(&MBMasuGet(MBMasuLinkMasuIdGet(i, j))->coords, at);
            map_reach(at[1], MAP_SPACE_MARGIN, &top, &bottom);
        }
    }
    for (i = 0; i < ARRAY_COUNT(D_80102708_shared_board); i++) {
        MapMark* mark = &D_80102708_shared_board[i];

        if (mark->kind > MAP_KIND_NONE) {
            MBCamera3Dto2D((mark->obj != NULL) ? &mark->obj->coords : &mark->pos, at);
            at[0] += mark->shift_x;
            at[1] += mark->shift_y;
            map_reach(at[1], MAP_MARK_MARGIN, &top, &bottom);
            j = map_marks_at[0]++;
            map_marks_at[1 + j * 2] = at[0];
            map_marks_at[2 + j * 2] = at[1];
        }
    }
    if (bottom - top < MAP_LINES_LEAST) {
        top = (top + bottom - MAP_LINES_LEAST) / 2;
        bottom = top + MAP_LINES_LEAST;
    }
    if (top < 0.0f) {
        top = 0.0f;
    }
    if (bottom > SPLIT_H) {
        bottom = SPLIT_H;
    }
    if ((bottom - top > MAP_LINES_16_9) && (bottom - top <= MAP_LINES_16_9 + MAP_LINES_GIVEN)) {
        top = (top + bottom - MAP_LINES_16_9) / 2;
        bottom = top + MAP_LINES_16_9;
    }
    // Whole lines, as mp3_map_view has them.
    top = (s32)top;
    bottom = (s32)bottom;
    map_open = TRUE;
    scene_zoomed = SPLIT_W / (bottom - top);
    recomp_hud_scene_zoom(scene_zoomed);
    mp3_map_view(marks, top, bottom, map_marks_at);
    map_centre();
}

// The map view has closed, the screen black: us.toml's other hook in MBMapFullMain.
void widescreen_map_view_end(void) {
    map_open = FALSE;
    scene_zoomed = 0.0f;
    recomp_hud_scene_zoom(0.0f);
    scene_centre_y = SPLIT_H * 2;
    recomp_hud_scene_centre(0);
    mp3_map_view(-1, 0, SPLIT_H, map_marks_at);
}
