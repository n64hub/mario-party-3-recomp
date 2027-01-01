// The stage curtains at a wide window's sides in Game Guy's Roulette (omovl 0x42), Lucky 7 (0x43) and Sweet
// Surprise (0x45), and in Eatsa Pizza (0x0B), Messy Memory (0x1D), Picture Imperfect (0x1E), Pipe Cleaners (0x27) and
// Winner's Wheel (0x3B).
// They are made for 4:3: the 3D or the picture ends at the screen's sides, and what is in it reaches the top and
// bottom, so nothing of them can be cut to fill a wider window. Each is drawn at 4:3 whole (widescreen.c's
// curtain_scenes, which says why of each), and the window's sides past it are two curtains pulled back, as at the sides
// of Mario Party's Slot Machine: a darker one hanging straight behind, its inner edge over the picture's side by a few
// pixels (so no seam shows between them), and a brighter one in front, gathered at a tie and flaring out under it.
//
// Their cloth is the game's own, the pleats with the gold hem of Curtain Call's curtains (CURTAIN_FILE's texture
// CURTAIN_BMP, 32x32 texels of 16 colours), read from the player's ROM as a scene starts. A pleat is one texture wide,
// every other one mirrored, and a wider window shows more pleats, never wider ones: they hang out to FAR pixels past 4:3
// on each side, a 48:9 window's. The front curtain's hem is the texture's rows down to its fringe's end, cut out around
// the fringe so the one behind, which hangs on past the screen's bottom, shows there; the cloth over it is its first row.
//
// us.toml's hooks in func_80054658_main draw them. The game draws a frame's 3D and the sprites behind it first, then
// calls that function for the sprites in front (the coins, the boxes, START), then draws the text windows and the wipe.
// At its start the curtains are over the stage, a split screen's pieces too, and under everything else, as Game Guy's
// are: the dark around a spotlight, a sprite as wide as the screen, goes on over them. At its end they are over those
// sprites as well, where one of them is the stage itself (widescreen.c's curtains_in_front): the line between a split
// screen's halves, or the picture Picture Imperfect opens with, ran on over the curtains to the window's sides. A
// scissor from the window's left edge to its right is theirs alone. Nothing of them is the game's state: their mesh and
// their display lists are made once, the same for every window, and the file is read and let go of whatever the
// window's shape, so the game's heap is the same on every PC (online play).
//
// In Winner's Wheel they part as it opens. It starts close up on the wheel, and once the wheel's lights are lit its
// camera moves back until the whole stage is in view: func_80109130_winners_wheel takes the camera's distance, CZoom,
// from WHEEL_NEAR to WHEEL_FAR in 30 of the game's frames. The curtains start CLOSED pixels further in, over the
// picture's sides, and are drawn aside as far as the camera has come, to stand where the other scenes' do as it stops.
// Each is drawn in to its outer end, which stays where it is, so a window of any width is covered all the while. They go
// by the distance the game has and keep nothing of their own, so they can't come apart from the camera.
//
// Pipe Cleaners' are blue, the others' red, and hang straight, as Hide and Sneak's stage has them (#689): its curtain's
// own texture, two pleats mirrored to a panel with a black outline down both sides and the gold hem at the bottom, and
// its panels side by side from 4:3's side out. One panel fills a 16:9 window's side, its outer outline just past the
// window, where it would be a black line down the window's edge.
// A darker cloth hangs behind the hem, where the fringe is cut out. They stand before a dim brick wall (#702): a soft
// shadow falls from their inner edge on the picture, its end short of the pipes, and their cloth is muted and darker
// towards a 16:9 window's sides, both as Eatsa Pizza's are. Their inner edge is the cloth's, without the outline.
//
// Eatsa Pizza's stand on a painting of a dim wooden table that cuts off two bottles, a fork and a pizza cutter at its
// sides (Mario Party Trinity #1125). They hang TABLE_IN pixels further in than the other scenes', so that the four end
// well behind the cloth, still short of the plate; their cloth is a little darker and greyer, and darker still towards
// a 16:9 window's sides; and a soft shadow follows their inner edge on the table.

#include "patches.h"
#include "game/data.h"
#include "rt64_extended_gbi.h"
#include "../lib/mario-party-engine/patches/camera_view.h"

extern s16 D_800D418E_main; // which of a frame's three sets of camera matrices is this frame's
extern f32 CZoom;

f32 mp_aspect_ratio(void);
s32 recomp_bg_zoom_2d(void);
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void guMtxF2L(float mf[4][4], Mtx* m);

#define SCREEN_W 320
#define SCREEN_H 240
// A window no wider than this is 4:3's, with no sides to fill.
#define NARROWEST (4.0f / 3.0f + 0.01f)

#define CURTAIN_FILE 0x430002
#define CURTAIN_BMP 15
// Hide and Sneak's stage, and its curtain's texture: 32x32 texels too, of 41 colours.
#define BLUE_FILE 0x270002
#define BLUE_BMP 11
#define CLOTH 32 // texels across and down
#define COLORS 16

// The mesh's vertices are in sixteenths of a pixel.
#define UNIT 16
// How far past 4:3's side the straight curtain hangs.
#define FAR 480.0f
#define BACK_PLEATS 24
#define FRONT_PLEATS 4
// The rows of vertices, a pleat's two sides of which fill the RSP's 32: every 16 pixels down to the hem's top, and the
// screen's bottom.
#define ROWS 15
#define HEM_TOP 208
// The texture's rows from its top to its fringe's end, at the screen's bottom.
#define HEM_ROWS 29
// Where the front curtain is tied.
#define TIE 152.0f
#define SIDES 2
#define COLUMNS ((BACK_PLEATS + 1) + (FRONT_PLEATS + 1))
// The commands of a side's pleats: a load of vertices and fourteen quads each, two triangles a command, and the end.
#define COMMANDS ((BACK_PLEATS + FRONT_PLEATS) * ROWS + 1)
// Winner's Wheel's camera, close up and with the whole stage in view, and how far in the curtains are close up: short of
// the wheel, whose rim is 55 pixels from 4:3's sides then.
#define WHEEL 0x3B
#define WHEEL_NEAR 1800.0f
#define WHEEL_FAR 2887.1f
#define CLOSED 40.0f
// The matrix groups of the curtains drawn further in, one a side, so RT64 draws those that part between the game's
// frames too.
#define PART_GROUP 0x43555200
#define FRAMES 3
// The blue curtains' scene, and their shape: how far over the picture their inner edge is, a pleat's width, half of
// 16:9's side and that and the outline's two and a half pixels, and enough pleats to hang out past FAR.
#define PIPES 0x27
#define STRAIGHT_EDGE 1.5f
#define STRAIGHT_PLEAT 28.8f
#define STRAIGHT_PLEATS 18
// Where its texture's cloth starts, past its outline, in thirty-seconds of a texel.
#define STRAIGHT_OUTLINE (3 * 32 + 16)
// A column's vertices: the cloth at the top, at the hem's top and at the screen's bottom, and the one behind the hem.
#define STRAIGHT_ROWS 5
#define STRAIGHT_HEM_TOP 210
// Its texture's rows to its fringe's end.
#define STRAIGHT_HEM_ROWS 31
// The commands of both sides: a load of vertices and three quads a pleat, then the shadows' state, a load and two quads
// for a side's shadow and for its dark, and the end.
#define STRAIGHT_COMMANDS (SIDES * (STRAIGHT_PLEATS * 4 + 6) + 4)
// Eatsa Pizza: how far in its curtains hang, and, as Pipe Cleaners' too, how grey and how bright their cloth is, in
// 256ths, the shadow they throw on the picture, and the dark over them, none at 4:3's side and the most from 16:9's side
// out.
#define PIZZA 0x0B
#define TABLE_IN 4.0f
#define TABLE_GREY 36
#define TABLE_BRIGHT 228
#define TABLE_SHADOW 16.0f
#define TABLE_SHADOW_ALPHA 150
#define TABLE_DARK_FROM 4.0f
#define TABLE_DARK_TO 54.0f
#define TABLE_DARK_ALPHA 60
// The shadow's columns, so that it fades fast at first and then slowly, and the dark's.
#define TABLE_COLUMNS 3
// The commands of a side: the shadow's state, its pleats and the cloth's state again, the curtains, the dark's state,
// its load and two quads, and the end.
#define TABLE_COMMANDS ((TABLE_COLUMNS - 1) * ROWS + 14)

static s32 hung; // whether the scene playing has the curtains, and the sides are theirs and not black
static s32 front; // whether they are over the sprites in front of the 3D too
static s32 parts; // whether they part with Winner's Wheel's camera
static s32 straight; // whether they are the blue ones, which hang straight
static s32 table; // whether they are Eatsa Pizza's, over its table
static s32 sewn; // whether the mesh and the lists are made
static u16 cloth[CLOTH * CLOTH] __attribute__((aligned(8)));
static Vtx mesh[SIDES][COLUMNS][ROWS];
static Vtx straight_mesh[SIDES][STRAIGHT_PLEATS + 1][STRAIGHT_ROWS];
static Vtx shadow_mesh[SIDES][TABLE_COLUMNS * 2];
static Vtx table_shadow[SIDES][TABLE_COLUMNS][ROWS];
static Vtx table_dark[SIDES][TABLE_COLUMNS * 2];
static Gfx ready[80];
static Gfx draw[SIDES][COMMANDS];
static Gfx straight_draw[STRAIGHT_COMMANDS];
static Gfx table_draw[SIDES][TABLE_COMMANDS];
static Gfx done[24];
static Gfx restore[16];
static Mtx projection;
static Mtx units;
static Mtx parted[FRAMES][SIDES];
static Vp viewport = { { { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 } } };

// A colour's channel in Eatsa Pizza's cloth and Pipe Cleaners', given how light the colour is.
static s32 muted(s32 channel, s32 light) {
    return (channel * (256 - TABLE_GREY) + light * TABLE_GREY) / 256 * TABLE_BRIGHT / 256;
}

static u32 be32(const u8* p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}

static s32 be16(const u8* p) {
    return (p[0] << 8) | p[1];
}

// A model file's chunk of a kind with an id: its tag and its size, 4 bytes each, then its id first in its bytes. They
// start at 0xC, each on an even byte, and STRG is the last.
static const u8* chunk(const u8* data, u32 tag, s32 id) {
    u32 i = 0xC;

    while ((i < 0x100000) && (be32(data + i) != 0x53545247)) {
        if ((be32(data + i) == tag) && (be16(data + i + 8) == id)) {
            return data + i + 8;
        }
        i += 8 + be32(data + i + 4);
        i += i & 1;
    }
    return NULL;
}

// The cloth from the game's file, its colours 16-bit: a BMP1 chunk is the texture's id, its format, its width, its
// height, its palette's id, its pixels' size in bytes at byte 13 and its pixels from byte 17, two to a byte or one; a
// PAL1 chunk the palette's id, its count and its colours, 4 bytes each.
static void read_cloth(s32 file, s32 id) {
    u8* data = DataRead(file);
    const u8* bmp;
    const u8* pal;
    s32 bytes;
    s32 i;

    if (data == NULL) {
        return;
    }
    bmp = chunk(data, 0x424D5031, id);
    pal = (bmp != NULL) ? chunk(data, 0x50414C31, be16(bmp + 9)) : NULL;
    if ((pal != NULL) && (be16(bmp + 5) == CLOTH) && (be16(bmp + 7) == CLOTH)) {
        bytes = (be32(bmp + 13) == CLOTH * CLOTH);
        for (i = 0; i < CLOTH * CLOTH; i++) {
            s32 index = bytes ? bmp[17 + i] : ((i & 1) ? (bmp[17 + i / 2] & 0xF) : (bmp[17 + i / 2] >> 4));
            const u8* c = pal + 4 + index * 4;
            s32 red = c[0];
            s32 green = c[1];
            s32 blue = c[2];

            if (table || straight) {
                s32 light = (red * 77 + green * 150 + blue * 29) / 256;

                red = muted(red, light);
                green = muted(green, light);
                blue = muted(blue, light);
            }
            cloth[i] = (index < be16(pal + 2)) ? GPACK_RGBA5551(red, green, blue, c[3] >> 7) : 1;
        }
        // The blue one's first column is cut out whole, and the picture would show through it beside a panel: its black
        // outline, the next column, covers it too.
        for (i = 0; straight && (i < CLOTH); i++) {
            cloth[i * CLOTH] = cloth[i * CLOTH + 1];
        }
    }
    DataClose(data);
}

static f32 eased(f32 from, f32 to, f32 t) {
    return from + (to - from) * t * t * (3.0f - 2.0f * t);
}

// A curtain's inner edge at a line, in pixels out from 4:3's side, and how wide the pleats are there together.
static void back_shape(f32 y, f32* edge, f32* width) {
    f32 t = y / (SCREEN_H / 2);

    // Furthest over the picture at the top and bottom, out to 1.5 pixels over it at the middle line.
    t = (t < 1.0f) ? t : (2.0f - t);
    *edge = eased(-6.5f, -1.5f, t);
    *width = FAR;
}

static void front_shape(f32 y, f32* edge, f32* width) {
    f32 t;

    if (y < TIE) {
        t = y / TIE;
        t = t * (0.7f + 0.3f * t); // the cloth falls out slowly at first
        *edge = eased(-8.0f, 26.0f, t);
        *width = eased(64.0f, 26.0f, t);
    } else {
        t = (y - TIE) / (SCREEN_H - TIE);
        *edge = eased(26.0f, 12.0f, t);
        *width = eased(26.0f, 44.0f, t);
    }
}

// How light a curtain is at its column, out of 255: dark at its inner edge, so that it stands off what is behind it, and
// the back one dark under the front one.
static const u8 back_light[] = { 77, 128, 155, 158 };
static const u8 front_light[] = { 140, 242, 236, 230, 153 };

static void sew_curtain(s32 side, Vtx (*columns)[ROWS], s32 pleats, void (*shape)(f32, f32*, f32*), const u8* light,
                        s32 lights) {
    s32 column;
    s32 row;

    for (row = 0; row < ROWS; row++) {
        s32 y = (row < ROWS - 1) ? (row * 16) : SCREEN_H;
        f32 edge;
        f32 width;
        f32 tied = ((f32)y - TIE) / 24.0f;

        shape((f32)y, &edge, &width);
        // The front curtain is darker where it is tied.
        tied = (tied < 0.0f) ? (1.0f + tied) : (1.0f - tied);
        tied = ((pleats == FRONT_PLEATS) && (tied > 0.0f)) ? (1.0f - 0.2f * tied) : 1.0f;
        for (column = 0; column <= pleats; column++) {
            Vtx* v = &columns[column][row];
            f32 out = edge + width * (f32)column / (f32)pleats;
            s32 lit = (s32)((f32)light[(column < lights) ? column : (lights - 1)] * tied);

            v->v.ob[0] = (s16)((side == 0) ? (-out * UNIT) : ((SCREEN_W + out) * UNIT));
            v->v.ob[1] = y * UNIT;
            v->v.ob[2] = 0;
            v->v.flag = 0;
            // Thirty-seconds of a texel, the texture's perspective on (a board's map is drawn with it off, at 64 a
            // texel). A texel and a half in from the texture's sides, past its outline, which is black.
            v->v.tc[0] = (column & 1) ? (CLOTH * 32 - 48) : 48;
            v->v.tc[1] = ((pleats == FRONT_PLEATS) && (y > HEM_TOP)) ? (HEM_ROWS * 32) : 0;
            v->v.cn[0] = v->v.cn[1] = v->v.cn[2] = lit;
            v->v.cn[3] = 255;
        }
    }
}

static Gfx* draw_curtain(Gfx* gfx, Vtx (*columns)[ROWS], s32 pleats) {
    s32 pleat;
    s32 row;

    for (pleat = 0; pleat < pleats; pleat++) {
        gSPVertex(gfx++, columns[pleat], ROWS * 2, 0);
        for (row = 0; row < ROWS - 1; row++) {
            gSP2Triangles(gfx++, row, row + ROWS, row + ROWS + 1, 0, row, row + ROWS + 1, row + 1, 0);
        }
    }
    return gfx;
}

static void set_vertex(Vtx* v, s32 side, f32 out, s32 y, s32 s, s32 t, s32 light, s32 alpha) {
    v->v.ob[0] = (s16)((side == 0) ? (-out * UNIT) : ((SCREEN_W + out) * UNIT));
    v->v.ob[1] = y * UNIT;
    v->v.ob[2] = 0;
    v->v.flag = 0;
    v->v.tc[0] = s;
    v->v.tc[1] = t;
    v->v.cn[0] = v->v.cn[1] = v->v.cn[2] = light;
    v->v.cn[3] = alpha;
}

// A shadow's or a dark's two strips from the screen's top to its bottom, its columns' vertices in pairs.
static Gfx* draw_strips(Gfx* gfx, Vtx* columns) {
    gSPVertex(gfx++, columns, TABLE_COLUMNS * 2, 0);
    gSP2Triangles(gfx++, 0, 1, 3, 0, 0, 3, 2, 0);
    gSP2Triangles(gfx++, 2, 3, 5, 0, 2, 5, 4, 0);
    return gfx;
}

// How dark the shadow on the picture is at its columns, out from the cloth's edge.
static const u8 fading[TABLE_COLUMNS] = { TABLE_SHADOW_ALPHA, TABLE_SHADOW_ALPHA * 3 / 10, 0 };

// The blue curtains of both sides, their shadows and the dark over them.
static void sew_straight(void) {
    Gfx* gfx = straight_draw;
    s32 side;
    s32 column;

    for (side = 0; side < SIDES; side++) {
        for (column = 0; column <= STRAIGHT_PLEATS; column++) {
            Vtx* v = straight_mesh[side][column];
            f32 out = STRAIGHT_PLEAT * (f32)column - STRAIGHT_EDGE;
            // The outline at a panel's sides, half a texel in, and the dark fold between its two pleats. The inner edge
            // starts past the outline, which would be a hard black line between the cloth and its shadow.
            s32 s = (column == 0) ? STRAIGHT_OUTLINE : ((column & 1) ? (CLOTH * 32 - 16) : 16);
            s32 light = (column == 0) ? 150 : 255;

            set_vertex(&v[0], side, out, 0, s, 0, light, 255);
            set_vertex(&v[1], side, out, STRAIGHT_HEM_TOP, s, 0, light, 255);
            set_vertex(&v[2], side, out, SCREEN_H, s, STRAIGHT_HEM_ROWS * 32, light, 255);
            set_vertex(&v[3], side, out, STRAIGHT_HEM_TOP, s, 0, 70, 255);
            set_vertex(&v[4], side, out, SCREEN_H, s, 0, 70, 255);
        }
        for (column = 0; column < STRAIGHT_PLEATS; column++) {
            gSPVertex(gfx++, straight_mesh[side][column], STRAIGHT_ROWS * 2, 0);
            gSP2Triangles(gfx++, 3, 8, 9, 0, 3, 9, 4, 0);
            gSP2Triangles(gfx++, 0, 5, 6, 0, 0, 6, 1, 0);
            gSP2Triangles(gfx++, 1, 6, 7, 0, 1, 7, 2, 0);
        }
        for (column = 0; column < TABLE_COLUMNS; column++) {
            f32 out = -STRAIGHT_EDGE - TABLE_SHADOW * (f32)column / (f32)(TABLE_COLUMNS - 1);

            set_vertex(&shadow_mesh[side][column * 2], side, out, 0, 0, 0, 0, fading[column]);
            set_vertex(&shadow_mesh[side][column * 2 + 1], side, out, SCREEN_H, 0, 0, 0, fading[column]);
        }
    }
    gDPPipeSync(gfx++);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(gfx++, G_CC_SHADE, G_CC_SHADE);
    for (side = 0; side < SIDES; side++) {
        gfx = draw_strips(gfx, shadow_mesh[side]);
        gfx = draw_strips(gfx, table_dark[side]);
    }
    gSPEndDisplayList(gfx++);
}

// Eatsa Pizza's curtains: a side's shadow on the table, from the cloth's inner edge in, then the curtains over it, then
// the dark over them.
static void sew_table(void) {
    static const f32 dark_at[TABLE_COLUMNS] = { TABLE_DARK_FROM, TABLE_DARK_TO, FAR };
    s32 side;
    s32 row;
    s32 column;

    for (side = 0; side < SIDES; side++) {
        Gfx* gfx = table_draw[side];

        for (row = 0; row < ROWS; row++) {
            s32 y = (row < ROWS - 1) ? (row * 16) : SCREEN_H;
            f32 edge;
            f32 front_edge;
            f32 width;

            back_shape((f32)y, &edge, &width);
            front_shape((f32)y, &front_edge, &width);
            edge = (front_edge < edge) ? front_edge : edge;
            for (column = 0; column < TABLE_COLUMNS; column++) {
                set_vertex(&table_shadow[side][column][row], side,
                           edge - TABLE_SHADOW * (f32)column / (f32)(TABLE_COLUMNS - 1), y, 0, 0, 0, fading[column]);
            }
        }
        for (column = 0; column < TABLE_COLUMNS; column++) {
            s32 alpha = (column == 0) ? 0 : TABLE_DARK_ALPHA;

            set_vertex(&table_dark[side][column * 2], side, dark_at[column], 0, 0, 0, 0, alpha);
            set_vertex(&table_dark[side][column * 2 + 1], side, dark_at[column], SCREEN_H, 0, 0, 0, alpha);
        }

        gDPPipeSync(gfx++);
        gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        gDPSetCombineMode(gfx++, G_CC_SHADE, G_CC_SHADE);
        gfx = draw_curtain(gfx, table_shadow[side], TABLE_COLUMNS - 1);
        gDPPipeSync(gfx++);
        gDPSetRenderMode(gfx++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
        gDPSetCombineMode(gfx++, G_CC_MODULATERGBA, G_CC_MODULATERGBA);
        gSPDisplayList(gfx++, draw[side]);
        gDPPipeSync(gfx++);
        gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        gDPSetCombineMode(gfx++, G_CC_SHADE, G_CC_SHADE);
        gfx = draw_strips(gfx, table_dark[side]);
        gSPEndDisplayList(gfx++);
    }
}

// A side's matrix, its curtains drawn in pixels further in: the mesh's units to pixels, and wider about FAR.
static void place(Mtx* mtx, s32 side, f32 in) {
    f32 wider = (FAR + in) / FAR;
    f32 m[4][4];
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            m[i][j] = (i == j) ? 1.0f : 0.0f;
        }
    }
    m[0][0] = wider / UNIT;
    m[1][1] = 1.0f / UNIT;
    m[3][0] = (side == 0) ? in : (SCREEN_W - SCREEN_W * wider - in);
    guMtxF2L(m, mtx);
}

static void sew(void) {
    Gfx* gfx = ready;
    s32 side;

    for (side = 0; side < SIDES; side++) {
        sew_curtain(side, mesh[side], BACK_PLEATS, back_shape, back_light, sizeof(back_light));
        sew_curtain(side, mesh[side] + BACK_PLEATS + 1, FRONT_PLEATS, front_shape, front_light, sizeof(front_light));
    }
    place(&units, 0, 0.0f);
    // At this scale every entry is a whole number, so the projection is exact (the engine's board_back.c says why).
    guOrtho(&projection, 0, SCREEN_W, SCREEN_H, 0, -1, 1, 480.0f);

    gEXEnable(gfx++);
    gDPPipeSync(gfx++);
    gEXPushScissor(gfx++);
    gEXSetScissor(gfx++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT, 0, 0, 0, SCREEN_H);
    gEXPushViewport(gfx++);
    gSPViewport(gfx++, &viewport);
    gEXPushProjectionMatrix(gfx++);
    // A projection of no ID with its aspect the window's, as the engine's board_back.c draws a board's map.
    gEXMatrixGroup(gfx++, G_EX_ID_IGNORE, G_EX_INTERPOLATE_SIMPLE, G_EX_NOPUSH, G_MTX_PROJECTION, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_ADJUST,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP);
    gSPMatrix(gfx++, &projection, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gEXPushGeometryMode(gfx++);
    gSPClearGeometryMode(gfx++, G_ZBUFFER | G_CULL_BOTH | G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode(gfx++, G_SHADE | G_SHADING_SMOOTH);
    gEXPushOtherMode(gfx++);
    gEXPushCombineMode(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetTexturePersp(gfx++, G_TP_PERSP);
    gDPSetTextureDetail(gfx++, G_TD_CLAMP);
    gDPSetTextureLOD(gfx++, G_TL_TILE);
    gDPSetTextureLUT(gfx++, G_TT_NONE);
    gDPSetTextureFilter(gfx++, G_TF_BILERP);
    gDPSetTextureConvert(gfx++, G_TC_FILT);
    gDPSetCombineKey(gfx++, G_CK_NONE);
    gDPSetAlphaCompare(gfx++, G_AC_NONE);
    gDPSetRenderMode(gfx++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
    gDPSetCombineMode(gfx++, G_CC_MODULATERGBA, G_CC_MODULATERGBA);
    gSPTexture(gfx++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureBlock(gfx++, cloth, G_IM_FMT_RGBA, G_IM_SIZ_16b, CLOTH, CLOTH, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPEndDisplayList(gfx++);

    for (side = 0; side < SIDES; side++) {
        gfx = draw_curtain(draw[side], mesh[side], BACK_PLEATS);
        gfx = draw_curtain(gfx, mesh[side] + BACK_PLEATS + 1, FRONT_PLEATS);
        gSPEndDisplayList(gfx++);
    }
    sew_straight();
    sew_table();

    gfx = done;
    gEXEnable(gfx++);
    gDPPipeSync(gfx++);
    gEXPopCombineMode(gfx++);
    gEXPopOtherMode(gfx++);
    gEXPopGeometryMode(gfx++);
    // RT64's own group for a projection in place of the curtains' (the engine's board_back_end says why not a pop).
    gEXMatrixGroup(gfx++, G_EX_ID_AUTO, G_EX_INTERPOLATE_DECOMPOSE, G_EX_NOPUSH, G_MTX_PROJECTION, G_EX_COMPONENT_AUTO,
                   G_EX_COMPONENT_AUTO, G_EX_COMPONENT_AUTO, G_EX_COMPONENT_AUTO, G_EX_COMPONENT_AUTO,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO, G_EX_ORDER_AUTO, G_EX_EDIT_NONE, G_EX_ASPECT_AUTO,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO);
    gEXPopProjectionMatrix(gfx++);
    gEXPopViewport(gfx++);
    gSPEndDisplayList(gfx++);

    gfx = restore;
    gEXEnable(gfx++);
    gEXPopScissor(gfx++);
    gSPEndDisplayList(gfx++);
    sewn = TRUE;
}

// widescreen.c's: a scene starts, with the curtains at its sides or without, over the sprites in front or under them.
void game_guy_curtains_hang(s32 overlay, s32 curtains, s32 in_front) {
    hung = curtains && recomp_bg_zoom_2d();
    front = in_front;
    parts = (overlay == WHEEL);
    straight = (overlay == PIPES);
    table = (overlay == PIZZA);
    if (curtains) {
        if (!sewn) {
            sew();
        }
        read_cloth(straight ? BLUE_FILE : CURTAIN_FILE, straight ? BLUE_BMP : CURTAIN_BMP);
    }
}

// How far in the curtains that part are: as far as Winner's Wheel's camera is close.
static f32 parted_in(void) {
    f32 back = (CZoom - WHEEL_NEAR) / (WHEEL_FAR - WHEEL_NEAR);

    back = (back < 0.0f) ? 0.0f : ((back > 1.0f) ? 1.0f : back);
    return eased(CLOSED, 0.0f, back);
}

// The curtains a number of pixels further in, each side by a matrix of its own.
static Gfx* draw_in(Gfx* gfx, f32 in) {
    s32 side;

    for (side = 0; side < SIDES; side++) {
        Mtx* mtx = &parted[D_800D418E_main][side];

        place(mtx, side, in);
        gEXMatrixGroupDecomposed(gfx++, PART_GROUP + side, G_EX_PUSH, G_MTX_MODELVIEW, G_EX_COMPONENT_INTERPOLATE,
                                 G_EX_COMPONENT_SKIP, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_SKIP,
                                 G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_ORDER_LINEAR,
                                 G_EX_EDIT_NONE, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP);
        gSPMatrix(gfx++, mtx, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH);
        gSPDisplayList(gfx++, table ? table_draw[side] : draw[side]);
        gSPPopMatrix(gfx++, G_MTX_MODELVIEW);
        gEXPopMatrixGroup(gfx++, G_MTX_MODELVIEW);
    }
    return gfx;
}

// us.toml's hooks at the start of func_80054658_main (ended 0) and at its end (1), with the address of the display
// list's pointer it draws through.
void game_guy_curtains_draw(Gfx** gfx, s32 ended) {
    if (!hung || (ended != front) || (mp_aspect_ratio() <= NARROWEST)) {
        return;
    }
    gSPDisplayList((*gfx)++, ready);
    if ((parts || table) && (D_800D418E_main >= 0) && (D_800D418E_main < FRAMES)) {
        *gfx = draw_in(*gfx, table ? TABLE_IN : parted_in());
    } else {
        gEXMatrixGroupNoInterpolate((*gfx)++, G_EX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE);
        gSPMatrix((*gfx)++, &units, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH);
        if (straight) {
            gSPDisplayList((*gfx)++, straight_draw);
        } else {
            gSPDisplayList((*gfx)++, draw[0]);
            gSPDisplayList((*gfx)++, draw[1]);
        }
        gSPPopMatrix((*gfx)++, G_MTX_MODELVIEW);
        gEXPopMatrixGroup((*gfx)++, G_MTX_MODELVIEW);
    }
    gSPDisplayList((*gfx)++, done);
    // Under a sideways wipe, its triangle again after a viewport set, before the scissor goes back (the engine's
    // camera_view_span).
    camera_view_span(gfx);
    gSPDisplayList((*gfx)++, restore);
}
