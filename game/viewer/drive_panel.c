/* --drive's control panels (drive_panel.h). */
#include "viewer/drive_panel.h"
#include "viewer/drive_session.h"
#include "viewer/track_viewer.h"

#include "game/gfx/blit.h"
#include "game/gfx/clip.h"
#include "game/gfx/flat.h"
#include "game/race/dash_controls.h"
#include "game/race/race_pointer.h"
#include "game/race/tv_label.h"
#include "game/sys/pointer.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/viewer/drive_tv.h"

#include <string.h>

enum { HIGH_RES = 1, START_VIEW = 3, NAME_STRIDE = 0x95 };

typedef struct {
    DrivePanel *p;
    const DrivePanelDraw *d;
    QuadTarget t;               /* the frame, its clip the panel's own */
} PanelCalls;

static void rect(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t colour)
{
    flat_fill_rect(&((PanelCalls *)ctx)->t, x, y, w, h, colour);  /* 004829b0 */
}

static void blit(void *ctx, const uint8_t *shape, int32_t x, int32_t y)
{
    if (shape != NULL) blit_shape_at(&((PanelCalls *)ctx)->t, shape, x, y);  /* 00473764 / 004737d0 */
}

static void blit_own(void *ctx, const uint8_t *shape)
{
    if (shape != NULL) blit_shape_placed(&((PanelCalls *)ctx)->t, shape);  /* 004737ec */
}

/* port (tv_cameras): while the television's choice stands, the camera button reads its name: the shapes of the word at
 * rest and lit are swapped for ours, made from the shortest of the original's words (view 2, TAIL). 0 leaves them. */
enum { LABEL_TEMPLATE = 2, LABEL_BYTES = 16 + 128 * 32 };

static int tv_words(const RaceState *race, const uint8_t *word, const uint8_t *word_lit, uint8_t **view, uint8_t **view_lit)
{
    static uint8_t drawn[2][LABEL_BYTES];
    static const char *logged;
    const char *const label = drive_tv_label(race);
    if (label != logged) {
        if (label != NULL) port_log("replay: button %s\n", label);
        logged = label;
    }
    if (label == NULL || tv_label_shape(drawn[0], LABEL_BYTES, word, label) != 0 || tv_label_shape(drawn[1], LABEL_BYTES, word_lit, label) != 0) return 0;
    *view = drawn[0], *view_lit = drawn[1];
    return 1;
}

static void clip(void *ctx, int32_t left, int32_t right, int32_t top, int32_t bottom)
{
    PanelCalls *c = ctx;
    clip_set(&c->t, left, right, top, bottom, c->d->surface_w, c->d->surface_h);  /* 0047383c */
}

/* 00441938: nothing to put back here, the pointer's pixels went back after the frame was shown (drive_panel_pointer_off); [004c6194]
 * read without 004417f8's drawing (the menus' overlay), its answer dropped as 00450d60 drops it */
static void no_pointer(void *ctx) { (void)ctx; }
static int32_t buttons(void *ctx) { return (void)ctx, pointer_buttons_unseen(); }
static int32_t inside(void *ctx, int16_t l, int16_t r, int16_t t, int16_t b) { return (void)ctx, pointer_in_rect(l, r, t, b); }

/* port (#1254): what the pointer covers on the 640 frame, as the original's 00441938 keeps it: the strip between the picture and the
 * controls is not drawn every frame, so the pointer would stay there */
enum { POINTER_MOST = 64 };
static struct { uint8_t pixels[POINTER_MOST * POINTER_MOST]; uint8_t *at; int width, height, pitch; } under;

void drive_panel_pointer_off(void)
{
    for (int row = 0; under.at != NULL && row < under.height; row++)
        memcpy(under.at + (size_t)row * under.pitch, under.pixels + row * POINTER_MOST, (size_t)under.width);
    under.at = NULL;
}

/* 004418a4's calls on the frame: the screen whole (00473680 drops the panel's clip), the pointer drawn with 0xff left out at the
 * pointer as the menus' overlay draws it */
static void pointer_select(void *ctx, HudSurface s) { (void)s, ((PanelCalls *)ctx)->t = *((PanelCalls *)ctx)->d->screen; }
static void pointer_grab(void *ctx, const uint8_t *shape, int32_t x, int32_t y)
{
    const QuadTarget *t = &((PanelCalls *)ctx)->t;
    drive_panel_pointer_off();
    const int32_t width = ((PanelCalls *)ctx)->d->surface_w - x, height = ((PanelCalls *)ctx)->d->surface_h - y;
    (void)shape;   /* the original asks for none: the shape drawn next is at most POINTER_MOST a side */
    if (x < 0 || y < 0 || width <= 0 || height <= 0) return;
    under.pitch = t->pitch;
    under.width = width < POINTER_MOST ? width : POINTER_MOST, under.height = height < POINTER_MOST ? height : POINTER_MOST;
    under.at = t->pixels + (size_t)y * t->pitch + x;
    for (int row = 0; row < under.height; row++)
        memcpy(under.pixels + row * POINTER_MOST, under.at + (size_t)row * under.pitch, (size_t)under.width);
}
static void pointer_draw(void *ctx, const uint8_t *shape, int32_t x, int32_t y)
{
    if (shape != NULL) blit_shape_at_transparent(&((PanelCalls *)ctx)->t, shape, x, y);
}
static void pointer_warp(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }

/* 004418a4 with the menus' pointer art and position (00441530 loads the same mouse.fsh) */
static void race_pointer(void *ctx, int32_t pointer)
{
    PanelCalls *c = ctx;
    uint8_t *const shapes[4] = { NULL, (uint8_t *)pointer_shape(0), (uint8_t *)pointer_shape(1),
                                 (uint8_t *)pointer_shape(2) };
    if (pointer < 0 || pointer > 2) return;  /* port guard: the table has three */
    int x, y;
    pointer_position(&x, &y);
    if (drive_screen_width() > SCREEN_W) {   /* port: on a wide screen the pointer goes on the wide frame, not on the 640 one that is cut into the HUD's pieces */
        drive_wide_pointer(shapes[1 + pointer], x, y);
        return;
    }
    const RacePointerOps ops = { c, pointer_select, pointer_grab, pointer_draw, pointer_draw, pointer_warp };
    const RacePointerInputs in = { 0, x, y, c->d->race->phase, shapes };
    race_pointer_show(&ops, &in, &c->p->pointer, pointer);
}
/* 00473680(004c2da0) / 004735dc: the frame either way */
static void select_frame(void *ctx, HudSurface s) { (void)ctx, (void)s; }

static ReplayPanelDrawOps draw_ops(PanelCalls *c) { return (ReplayPanelDrawOps){ c, rect, blit, blit_own, blit }; }

void drive_panel_start(DrivePanel *p)
{
    *p = (DrivePanel){ .panel = { .view = START_VIEW, .cursor = START_VIEW, .lit = 1, .last = START_VIEW } };
}

static void dash_buttons(void *ctx)
{
    PanelCalls *c = ctx;
    const ReplayPanelDrawOps ops = draw_ops(c);
    DashArt art = *c->d->dash;
    const int view = art.unknown_513888[DASH_VIEW];
    (void)tv_words(c->d->race, art.view[LABEL_TEMPLATE], art.view_lit[LABEL_TEMPLATE], &art.view[view], &art.view_lit[view]);
    dash_controls_buttons(&art, HIGH_RES, (int16_t)resource_german(), &ops, inside);
}

static void dash_time(void *ctx, int32_t ticks, int32_t x, int32_t y, int32_t step, int32_t space)
{
    PanelCalls *c = ctx;
    hud_draw_time(&c->t, c->d->hud, c->d->dash->grey_shown, ticks, x, y, step, space);  /* 0041e794 */
}

void drive_panel_dash(DrivePanel *p, const DrivePanelDraw *d)
{
    PanelCalls c = { p, d, *d->screen };
    int32_t *w = d->dash->unknown_513888;
    RaceReplayDirector *dir = d->director;
    if (dir != NULL) w[DASH_PRESSED] = dir->unknown_513888, w[DASH_SPEED] = dir->unknown_513894;
    w[DASH_REDRAW] = 1;  /* the frame is drawn whole each time here: the buttons with it (the original keeps them) */
    const DashControlsFrameInputs in = { HIGH_RES, d->race->tick, dir != NULL ? dir->end_clock : 0, d->played, d->rest };
    const DashControlsFrameOps ops = { &c, no_pointer, buttons, clip, dash_buttons, dash_time, rect, race_pointer };
    dash_controls_frame(w, &p->dash_drawn_tick, &in, &ops);
    if (dir != NULL) dir->unknown_513898 = w[DASH_REDRAW];
}

static void replay_marks(void *ctx)
{
    PanelCalls *c = ctx;
    const ReplayPanelMarks in = { { c->d->replay->button_up[3], c->d->replay->button_up[4], c->d->replay->button_up[5],
                                    c->d->replay->button_up[6], c->d->replay->button_up[7], c->d->replay->button_up[8],
                                    c->d->replay->button_up[9], c->d->replay->button_up[10] },
                                  HIGH_RES, c->p->panel.view, c->d->car_colours };
    const ReplayPanelDrawOps ops = draw_ops(c);
    replay_panel_marks(&in, &ops);
}

static void replay_name(void *ctx)
{
    PanelCalls *c = ctx;
    const RaceState *race = c->d->race;
    const ReplayArt *art = c->d->replay;
    ReplayPanelName in = { art->names, { 0 }, (const char *)race->game_state + NAME_STRIDE * race->viewed, HIGH_RES,
                           race->view_taken };
    for (int k = 0; k < REPLAY_PANEL_GLYPHS; k++) in.glyphs[k] = art->glyph[k];
    const ReplayPanelDrawOps ops = draw_ops(c);
    replay_panel_name(&in, &ops);
}

static void replay_draw(void *ctx)
{
    PanelCalls *c = ctx;
    const ReplayPanelParts parts = { c, replay_marks, replay_name };
    const ReplayPanelDrawOps ops = draw_ops(c);
    ReplayArt art = *c->d->replay;
    (void)tv_words(c->d->race, art.view[LABEL_TEMPLATE], art.view_lit[LABEL_TEMPLATE], &art.view[art.camera], &art.view_lit[art.camera]);
    replay_panel_buttons(&c->p->panel, &art, c->d->race->viewed, &ops, &parts);
}

void drive_panel_replay(DrivePanel *p, const DrivePanelDraw *d)
{
    PanelCalls c = { p, d, *d->screen };
    p->panel.whole = 1;  /* the frame is drawn whole each time here: the panel with it (the original keeps it) */
    const ReplayPanelFrameOps ops = { &c, no_pointer, buttons, select_frame, clip, replay_draw, race_pointer };
    replay_panel_frame(&p->panel, HIGH_RES, 1, &ops);
    d->race->view_taken = p->panel.whole;
}
