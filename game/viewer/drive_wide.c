/* port: --drive's wide screen: the 3D view at the screen's width, the 640 frame (the race's 2D) composed over it, and
 * the viewports that go with them (layer_compose.h, screen_layout.h). */
#include "game/viewer/door_mirror.h"
#include "viewer/track_viewer.h"
#include "viewer/drive_session.h"
#include "viewer/drive_wide_private.h"
#include "game/sys/mod_set.h"
#include "game/gfx/blit.h"
#include "game/sys/backdrop.h"
#include "viewer/gen_sky_race.h"
#include "viewer/layer_compose.h"
#include "viewer/class_cache.h"
#include "viewer/dial_ellipse.h"
#include "viewer/drive_light.h"
#include "viewer/dash_box.h"
#include "game/sys/bands.h"
#include "platform/platform.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/race/car_draw.h"
#include "game/race/dash_color.h"
#include "game/race/dash_mask.h"
#include "game/race/wiper.h"
#include "viewer/wiper_scene.h"
#include "viewer/ported_view.h"
#include "game/race/tach_dim.h"
#include "game/race/wheel_front.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

DriveWide drive_wide = { SCREEN_W, NULL, { { 0 } }, 0, 0, 1, NULL };

/* port: the baked light's time of day tints the 3D alone, which needs the 3D in a buffer of its own under the 2D layer (the wide
 * path's), whatever the screen's width */
static int tinted_time(void) { return drive_light_time_tinted(); }   /* kept at the race's start: no port.cfg read a frame */

/* port (dev, env only): TNFS_NO_HUD=1 leaves the 3D picture alone outside the car, for judging the track's light (the Track light window's photo): no top bar, tach, map, keys or mirror.
 * It takes the wide path (the 3D in a buffer of its own under the 2D layer), where the 2D layer is left empty. Unset, nothing changes. */
static uint8_t empty[SCREEN_W * SCREEN_H];   /* the 2D layer's copy that TNFS_NO_HUD draws instead of the frame */

static int hud_hidden, most_width, most_height;

void drive_wide_picture_only(int most_w, int most_h) { hud_hidden = 1, most_width = most_w, most_height = most_h; }

int drive_wide_no_hud(void)
{
    if (hud_hidden) return 1;
    const char *v = getenv("TNFS_NO_HUD");
    return v != NULL && v[0] == '1' && v[1] == '\0';
}

/* port (Restomod's F7, hud_cycle.h): the steps that leave the rev counter or the top row out take the wide path, which composes the HUD in pieces; the cycle's step 0 and 1
 * (the default: nothing left out) cost what they did */
static int cycle_hides(void)
{
    if (!drive_hud.ready || drive_hud.restomod == 0 || drive_wide.pixels == NULL) return 0;
    const RaceCamera *const camera = drive_sim.race.chase.camera;
    const int in_car = camera != NULL && camera->layout == 0;   /* the rev counter is the dash's own dial there: nothing to leave out but the top row */
    return drive_hud_top_hidden(&drive_hud) || (drive_hud_tach_hidden(&drive_hud) && !in_car);
}

int drive_wide_active(void) { return drive_wide.width > SCREEN_W || drive_wide.scale > 1 || tinted_time() || drive_wide_no_hud() || cycle_hides(); }

uint8_t *drive_wide_canvas(void) { return drive_wide.scale > 1 ? drive_wide.layer : drive_wide.pixels; }

/* the layer's rows [top, bottom) as blocks over the 3D */
static void finish_band(void *user, int top, int bottom)
{
    (void)user;
    layer_upscale_rows(drive_wide.layer, drive_wide.width, drive_wide.scale, drive_wide.pixels, top, bottom);
}

/* the mirrors drawn at the scale this frame (drive_wide_hires_place) */
typedef struct {
    const uint8_t *shape;
    int sw, sh, x, y, w, h;
} HiresPlace;
static HiresPlace places[2];
static int place_count;

void drive_wide_hires_place(const DriveMirror *m, int x, int y, int w, int h)
{
    if (m->big == NULL || m->zoom <= 0 || w <= 0 || h <= 0 || place_count >= 2) return;
    places[place_count++] = (HiresPlace){ m->big, m->big_w, m->big_h, x, y, w, h };
}

int32_t drive_wide_mirror_zoom(const DriveMirror *m)
{
    if (drive_wide.scale <= 1) return 0;
    if (m->on_dash) return drive_wide.scale << 16;   /* the dash's box is drawn at the dash's size (1:1 about the middle), as many times over as the scale */
    return (int32_t)((int64_t)drive_wide_dash_mirror_scale(m->width, screen_mirror_scale(drive_wide.width)) * drive_wide.scale);
}

/* a mirror on the dash (the Warrior's, by the wheel): its box is part of the dash the layer draws, so its picture goes over the scaled dash pixel by pixel,
 * each output pixel taking the dash pixel the layer would have drawn there (screen_dash_x / _y) and the pixel's place inside it */
static struct { const DriveMirror *m; int x, y, on; } dash_place;

void drive_wide_dash_hires_place(const DriveMirror *m, int x, int y)
{
    if (m->big == NULL || m->zoom <= 0 || m->on_dash == 0) return;
    dash_place.m = m, dash_place.x = x, dash_place.y = y, dash_place.on = 1;
}

static void put_dash_place(void)
{
    if (!dash_place.on) return;
    dash_place.on = 0;
    const DriveMirror *m = dash_place.m;
    const int s = drive_wide.scale, w = drive_wide.width, out_w = w * s, wide = w > SCREEN_W;
    if (m->big_w < m->width * s || m->big_h < m->height * s) return;
    int first = -1, last = -1;
    for (int lx = 0; lx < w; lx++) {   /* the layer columns that show the box's columns (the dash's x never goes back as the screen's goes on) */
        const int sx = wide ? screen_dash_x(w, lx) : lx;
        if (sx < dash_place.x || sx >= dash_place.x + m->width) continue;
        if (first < 0) first = lx;
        last = lx;
    }
    if (first < 0) return;
    /* each output pixel takes its texel from where the dash puts the pixel's own middle (screen_dash_pos), not from its layer column's: a column the dash stretches covers more than one
     * texel's width, and the same sub-pixels in each of its layer columns would be a comb over the picture */
    int texel[SCREEN_DASH_MOST_WIDTH * 4];
    const int from = first * s, to = (last + 1) * s;
    if (to - from > (int)(sizeof texel / sizeof texel[0])) return;
    for (int ox = from; ox < to; ox++) {
        const double at = wide ? screen_dash_pos(w, (ox + 0.5) / s) : (ox + 0.5) / s;
        const int t = (int)floor((at - dash_place.x) * s);
        texel[ox - from] = t >= 0 && t < m->big_w ? t : -1;
    }
    for (int ly = 0; ly < SCREEN_H; ly++) {
        const int sy = wide ? screen_dash_y(ly) : ly;
        if (sy < dash_place.y || sy >= dash_place.y + m->height) continue;
        for (int j = 0; j < s; j++) {
            const uint8_t *row = m->big + DRIVE_MIRROR_SHAPE_HEADER + (size_t)((sy - dash_place.y) * s + j) * m->big_w;
            uint8_t *to_row = drive_wide.pixels + (size_t)(ly * s + j) * out_w;
            for (int ox = from; ox < to; ox++)
                if (texel[ox - from] >= 0) to_row[ox] = row[texel[ox - from]];
        }
    }
}

int32_t drive_wide_bumper_zoom(void) { return drive_wide.scale > 1 ? drive_wide.scale << 16 : 0; }

static void put_places(void)
{
    const int s = drive_wide.scale, out_w = drive_wide.width * s, out_h = SCREEN_H * s;
    for (int i = 0; i < place_count; i++) {
        const HiresPlace *p = &places[i];
        const int w = p->w * s, h = p->h * s;
        for (int y = 0; y < h; y++) {
            const int dy = p->y * s + y;
            if (dy < 0 || dy >= out_h) continue;
            const uint8_t *from = p->shape + DRIVE_MIRROR_SHAPE_HEADER + (size_t)((int64_t)y * p->sh / h) * p->sw;
            for (int x = 0; x < w; x++) {
                const int dx = p->x * s + x;
                if (dx >= 0 && dx < out_w) drive_wide.pixels[(size_t)dy * out_w + dx] = from[(int64_t)x * p->sw / w];
            }
        }
    }
    place_count = 0;
}

void drive_wide_finish(void)
{
    if (drive_wide.scale <= 1 || drive_wide.layer == NULL || drive_wide.pixels == NULL) {
        place_count = 0;
    } else {
        bands_rows(0, SCREEN_H, finish_band, NULL);
        put_places();
        put_dash_place();
    }
    dash_place.on = 0;
    drive_wide_pointer_draw();
}

ScreenFormat drive_screen_format(void)
{
    const char *v = getenv("TNFS_SCREEN");
    if (v != NULL) return screen_format_named(v) >= 0 ? (ScreenFormat)screen_format_named(v) : SCREEN_4_3;
    return port_settings_load().format;
}

/* port: the road's near plane for fields widened by the field of view setting: the smaller of the two axes' */
static int32_t near_scale(int32_t fov_x_exe, int32_t fov_x, int32_t fov_y_exe, int32_t fov_y)
{
    const int32_t x = screen_near_scale(fov_x_exe, fov_x), y = screen_near_scale(fov_y_exe, fov_y);
    return x < y ? x : y;
}

/* The camera in use's layout as the 3D view's place on the frame. */
void drive_wide_set_viewport(const RaceState *race)
{
    const RaceCamera *camera = race->chase.camera;
    const ViewLayout *l = camera != NULL ? camera->layout_row : NULL;
    if (l == NULL || l->width <= 0 || l->height <= 0) return;
    /* port: a row taller than the exe's (the outside view without its strip) keeps its vertical focal length */
    const int32_t row = camera->layout >= 0 && camera->layout < VIEW_LAYOUTS ? camera->layout : 0;
    const int32_t fov = camera->fov + drive_wide.fov_adjust;
    const int32_t exe_height = race_view_layouts[HIGH_SCREEN][row].height;
    const int32_t fov_y = screen_fov_y(camera->fov, exe_height, l->height, drive_wide.fov_adjust);
    const int32_t near = near_scale(camera->fov, fov, screen_fov_y(camera->fov, exe_height, l->height, 0), fov_y);
    const PortedViewport vp = { l->left + l->x, l->top + l->y, l->width, l->height, fov, l->scale,
                                l->left, l->top, l->unknown_20, l->unknown_24, fov_y, near, 1 };
    ported_view_set_viewport(&vp);
}

/* port: the same camera at the wide screen's width: inside the car the 640 view enlarged with the dash, the outside
 * view wider at its focal lengths, the smaller windows centred */
PortedViewport drive_wide_viewport(const RaceState *race)
{
    const RaceCamera *camera = race->chase.camera;
    const int32_t row = camera != NULL && camera->layout >= 0 && camera->layout < VIEW_LAYOUTS ? camera->layout : 0;
    const int32_t base = camera != NULL ? camera->fov : 70;
    const ViewLayout *live = camera != NULL && camera->layout_row != NULL ? camera->layout_row
                                                                          : &race_view_layouts[HIGH_SCREEN][0];
    if (row == 0) drive_wide_dash_update(1);   /* the wide art's glass goes lower: the clip box, before the 3D is drawn */
    const ViewLayout l = row == 0 ? screen_cockpit_view(drive_wide.width, live) : drive_wide.rows[row];
    const ViewLayout *orig = &race_view_layouts[HIGH_SCREEN][row];
    /* every row keeps the 640's focal lengths at its width (inside the car too: the dash keeps its size) */
    const int32_t fov = (l.width != orig->width ? screen_fov_x(base, l.width) : base) + drive_wide.fov_adjust;
    const int32_t fov_y = screen_fov_y(base, orig->height, l.height, drive_wide.fov_adjust);
    const int32_t fov_y_exe = screen_fov_y(base, orig->height, l.height, 0);
    return (PortedViewport){ l.left + l.x, l.top + l.y, l.width, l.height, fov, l.scale,
                             l.left, l.top, l.unknown_20, l.unknown_24, fov_y,
                             near_scale(fov - drive_wide.fov_adjust, fov, fov_y_exe, fov_y), 1 };
}

/* port: the 640 view's box (its row's left, top, +0x20, +0x24) LAYER_KEY on the 640 surface the 3D would go to */
void drive_wide_key_box(const RaceState *race, uint8_t *surface)
{
    const ViewLayout *l = race->chase.camera != NULL ? race->chase.camera->layout_row : NULL;
    if (l == NULL) return;
    const int32_t x0 = l->left < 0 ? 0 : l->left, y0 = l->top < 0 ? 0 : l->top;
    const int32_t x1 = l->left + l->unknown_20 > SCREEN_W ? SCREEN_W : l->left + l->unknown_20;
    const int32_t y1 = l->top + l->unknown_24 > SCREEN_H ? SCREEN_H : l->top + l->unknown_24;
    for (int32_t y = y0; y < y1 && x1 > x0; y++) memset(surface + (size_t)y * SCREEN_W + x0, LAYER_KEY, (size_t)(x1 - x0));
}

enum {
    LIGHT_STEP_640 = 130,               /* the start lights' step (hud.c LIGHT_STEP_HIGH) */
    BAR_MIDDLE_640 = 262, BAR_END_640 = 405,  /* the scoreboard's groups (screen_layout.c) */
    GAUGE_X_640 = 10, GAUGE_Y_640 = 289, GAUGE_SIZE = 156,
    MIRROR_FRAME = 40                   /* the most the mirror's frame and stalk reach past its picture */
};

enum { STRIP_BACK_X = 258 };
enum { GRAB_X = DRIVE_BACK_X, GRAB_Y = DRIVE_BACK_Y };  /* a column of the 640 strip with nothing on it, between its first two groups */

/* port: the strip between the scoreboard's groups, each line as the 640 strip's bare column (black, and the grey
 * edge on its last two lines) */
static void wide_strip_gap(const uint8_t *frame, int x0, int x1)
{
    for (int y = 0; y < HUD_BAR_HEIGHT && x1 > x0; y++)
        memset(drive_wide_canvas() + (size_t)y * drive_wide.width + x0, frame[y * SCREEN_W + STRIP_BACK_X], (size_t)(x1 - x0));
}

/* port: the dash's own art (004218d0's 'dash', its windshield LAYER_KEY), what the map's box covers */
const uint8_t *dash_art_layer(const Cockpit *c)
{
    static uint8_t layer[SCREEN_W * SCREEN_H];
    static const uint8_t *drawn;
    if (c->dash != drawn) {
        memset(layer, LAYER_KEY, sizeof layer);
        const QuadTarget t = { layer, SCREEN_W, 0, 0, SCREEN_W, SCREEN_H };
        if (c->dash != NULL) blit_shape_at_transparent(&t, c->dash, 0, 0);
        drawn = c->dash;
    }
    return layer;
}

/* port: a box of the 640 dash where it lands on the wide screen (screen_dash_x / _y), drawn from `art` (LAYER_KEY
 * left alone) */
static void wide_art_placed(const LayerRect *r, const uint8_t *art, uint8_t *into, int as_class)
{
    const int *column = screen_dash_columns(drive_wide.width);
    const int width = drive_wide.width < SCREEN_DASH_MOST_WIDTH ? drive_wide.width : SCREEN_DASH_MOST_WIDTH;
    for (int y = 0; y < SCREEN_H; y++) {
        const int sy = screen_dash_y(y);
        if (sy < r->top || sy >= r->bottom) continue;
        for (int x = 0; x < width; x++) {
            const int sx = column[x];
            if (sx < r->left || sx >= r->right) continue;
            const uint8_t p = art[sy * SCREEN_W + sx];
            if (p != LAYER_KEY) into[(size_t)y * drive_wide.width + x] = as_class ? (uint8_t)LIGHT_CLASS_DASH : p;
        }
    }
}

/* port: 00421160's grab for the map's see-through back from the dash under the map's anchor, not the 640's */
void drive_wide_map_grab(uint8_t *back)
{
    if (drive_wide.width <= SCREEN_W) return;
    const ScreenPoint sizes[7] = { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { DRIVE_MAP_W, DRIVE_MAP_H }, { 0, 0 }, { 0, 0 } };
    const ScreenPoint at = screen_hud_anchors(drive_wide.width, sizes, (ScreenPoint){ 0, 0 }).map;
    drive_wide_dash_update(1);   /* the first grab comes before the first 3D frame: the art and the dash's columns decided here too */
    layer_dash_grab(dash_art_layer(&drive_hud.cockpit), drive_wide.width, at.x + GRAB_X - DRIVE_MAP_X,
                    at.y + GRAB_Y - DRIVE_MAP_Y, back + DRIVE_VIEW_HEADER, DRIVE_BACK_W, DRIVE_BACK_H);
    drive_wide_dash_grab(back + DRIVE_VIEW_HEADER, at.x + GRAB_X - DRIVE_MAP_X, at.y + GRAB_Y - DRIVE_MAP_Y, DRIVE_BACK_W, DRIVE_BACK_H);
}

/* port: the widened mirror over its frame's two halves (drive_wide_compose): the frame's middle column drawn across the
 * gap between them, then the whole picture, enlarged as the frame */
static void wide_mirror(const uint8_t *frame, const DriveMirror *m, const LayerRect *r, ScreenPoint at,
                        const CockpitScale *cs, uint8_t *into)
{
    const int mid = drive_hud.mirror_x + (m->width - m->extra) / 2;
    const int x0 = at.x + (int)((int64_t)(mid - r->left) * cs->scale >> 16);
    /* to where the right half starts (wide_pieces' `apart`), from the same sum: the extra scaled on its own came up a
     * column short of it now and then, and the top and bottom lines had a notch at the seam */
    const int gap = at.x + (int)((int64_t)(mid - r->left + m->extra) * cs->scale >> 16) - x0;
    const int rows = (int)((int64_t)(r->bottom - r->top) * cs->scale >> 16);
    for (int y = 0; y < rows; y++) {
        const int sy = r->top + (int)(((int64_t)y << 16) / cs->scale), dy = at.y + y;
        const uint8_t p = frame[sy * SCREEN_W + mid];
        if (p == LAYER_KEY || dy < 0 || dy >= SCREEN_H) continue;
        for (int x = x0; x < x0 + gap && x < drive_wide.width; x++) if (x >= 0) into[(size_t)dy * drive_wide.width + x] = p;
    }
    /* the picture's ends from the piece's origin, as the frame's pieces are placed: each scaled on its own, the last
     * column fell short of the frame's edge and the world showed through it */
    const int left = (int)((int64_t)(drive_hud.mirror_x - r->left) * cs->scale >> 16);
    const int top = (int)((int64_t)(drive_hud.mirror_y - r->top) * cs->scale >> 16);
    const int px = at.x + left, py = at.y + top;
    const int out_w = (int)((int64_t)(drive_hud.mirror_x - r->left + m->width) * cs->scale >> 16) - left;
    const int out_h = (int)((int64_t)(drive_hud.mirror_y - r->top + m->height) * cs->scale >> 16) - top;
    for (int y = 0; y < out_h; y++) {
        int sy = (int)(((int64_t)y << 16) / cs->scale);
        const int dy = py + y;
        if (sy >= m->height) sy = m->height - 1;
        if (dy < 0 || dy >= SCREEN_H) continue;
        for (int x = 0; x < out_w; x++) {
            int sx = (int)(((int64_t)x << 16) / cs->scale);
            const int dx = px + x;
            if (sx >= m->width) sx = m->width - 1;
            if (dx >= 0 && dx < drive_wide.width)
                into[(size_t)dy * drive_wide.width + dx] = m->picture[DRIVE_VIEW_HEADER + sy * m->width + sx];
        }
    }
}

static LayerPiece wide_piece(int left, int top, int w, int h, ScreenPoint at, int scaled)
{
    return (LayerPiece){ { left, top, left + w, top + h }, at.x, at.y, scaled, 0 };
}

/* port: the gear gate art's rectangle (dash_box_gate_rect), kept for as long as the shape is the same */
static int gate_rect(const uint8_t *g, const uint8_t *art, LayerRect *r)
{
    static const uint8_t *seen;
    static LayerRect rect;
    static int has;
    if (g != seen) {
        const LayerRect map = { DRIVE_MAP_X, DRIVE_MAP_Y, DRIVE_MAP_X + DRIVE_MAP_W, DRIVE_MAP_Y + DRIVE_MAP_H };
        seen = g;
        has = dash_box_gate_rect(g, art, &map, &rect);
    }
    *r = rect;
    return has;
}

/* port: the box as a piece at its anchor: the map's whole rectangle with the map; with the gear gate only the lever
 * picture's own (the rest of the map's rectangle stays the stretched dash) */
static LayerPiece wide_box_piece(int map_on, ScreenPoint map_at)
{
    LayerRect r = { DRIVE_MAP_X, DRIVE_MAP_Y, DRIVE_MAP_X + DRIVE_MAP_W, DRIVE_MAP_Y + DRIVE_MAP_H };
    if (!map_on && drive_hud.cockpit.gate != NULL) gate_rect(drive_hud.cockpit.gate, dash_art_layer(&drive_hud.cockpit), &r);
    return wide_piece(r.left, r.top, r.right - r.left, r.bottom - r.top,
                      (ScreenPoint){ map_at.x + r.left - DRIVE_MAP_X, map_at.y + r.top - DRIVE_MAP_Y }, 0);
}

void drive_wide_sun_cover_plain(const RaceState *race)
{
    const int in_car = race->chase.camera != NULL && race->chase.camera->layout == 0 && drive_hud.cockpit_ready;
    gen_sky_race_sun_cover(in_car ? dash_art_layer(&drive_hud.cockpit) : NULL, SCREEN_W, SCREEN_H, LAYER_KEY);
}

/* port: the 640 frame (the race's 2D, LAYER_KEY where the 3D goes) over the wide 3D view: inside the car the dash
 * at its size with its sides stretched (screen_dash_x / _y), the radar detector on it, the mirror at its anchor; outside it centred with the gauge at the left;
 * the scoreboard's three groups and the map at their anchors in both; the police screen alone centred */
/* port (render bands): the compose's rows on bands (a band's rows are what the whole gives there) */
typedef struct {
    const LayerCompose *c;
    const uint8_t *frame;
} ComposeJob;

static void compose_band(void *user, int top, int bottom)
{
    const ComposeJob *job = user;
    layer_compose_rows(job->c, job->frame, drive_wide_canvas(), top, bottom);
}

static uint8_t *shadow_out;
static void shadow_band(void *user, int top, int bottom)
{
    const ComposeJob *job = user;
    layer_compose_rows(job->c, job->frame, shadow_out, top, bottom);
}

static void compose_banded(const LayerCompose *c, const uint8_t *frame)
{
    const ComposeJob job = { c, frame };
    bands_rows(0, c->layer_h, compose_band, (void *)&job);
}

/* port (the baked light's time of day, drive_light.h): which of the 2D layer's pixels are the dash's art (the dash, the wheel, the
 * pillars, the mirror's housing: half the tint) and which the HUD's (the top bar, the map, the gauge, the two dials with their needles
 * and the lights: none). The layer's own frame is classed pixel by pixel, then composed the way the frame is, so each output pixel has
 * its class whatever the piece or the stretch that put it there. */
enum { LIGHTS_PAD_LEFT = 2, LIGHTS_PAD_RIGHT = 14, LIGHTS_PAD_TOP = 3, LIGHTS_PAD_BOTTOM = 11 };   /* round the detector's lights */

/* port (gauge_light): the track's palette, for the lit parts of the gauges (a pixel's brightness); set before the layer is composed */
const uint8_t *lit_palette;
void drive_wide_set_palette(const uint8_t *palette) { lit_palette = palette; }

/* a gauge's lit part: brighter than this (of 255, the channels' mean) */
enum { LIT_FROM = 96 };
int drive_wide_lit_pixel(uint8_t v)
{
    return lit_palette != NULL && (lit_palette[3 * v] + lit_palette[3 * v + 1] + lit_palette[3 * v + 2]) / 3 >= LIT_FROM;
}

static int in_rect(int x, int y, int left, int top, int w, int h) { return x >= left && x < left + w && y >= top && y < top + h; }

/* port (gauge_light): the hand-made mask of the dash on screen (dash_mask.h), loaded once per dash and per mods in effect (a mod's dash_masks/
 * may replace it: mod_set.h); NULL when it has none */
const uint8_t *dash_mask_now(void)
{
    static uint8_t *mask;
    static char loaded[sizeof drive_hud.dash_stem];
    static uint32_t mods;   /* the mods' generation it was loaded under; 0 never */
    if (mods != mod_set_generation() || strcmp(loaded, drive_hud.dash_stem) != 0) {
        free(mask);
        mask = dash_mask_load(drive_hud.dash_stem);
        snprintf(loaded, sizeof loaded, "%s", drive_hud.dash_stem);
        mods = mod_set_generation();
    }
    return mask;
}

/* port (gauge_light = 5): the colours painted for the dash on screen (dash_color.h), loaded once per dash and per mods in effect; NULL when
 * it paints none */
static const DashColour *dash_colour_now(void)
{
    static DashColour colour;
    static char loaded[sizeof drive_hud.dash_stem];
    static uint32_t mods;   /* the mods' generation it was loaded under; 0 never */
    if (mods != mod_set_generation() || strcmp(loaded, drive_hud.dash_stem) != 0) {
        dash_color_free(&colour);
        (void)dash_color_load(drive_hud.dash_stem, &colour);
        snprintf(loaded, sizeof loaded, "%s", drive_hud.dash_stem);
        mods = mod_set_generation();
    }
    return colour.slot != NULL && colour.count > 0 ? &colour : NULL;
}

typedef char lit_colour_classes_are_the_dash_slots[DASH_COLOUR_SLOTS == LIGHT_CLASS_LIT_COLOURS && DASH_COLOUR_SLOTS == PLATFORM_LIT_SLOTS ? 1 : -1];

int drive_wide_lit_colours(uint8_t (*rgb)[3], int max)
{
    const DashColour *c = port_gauge_light() == 5 && drive_light_gauges_lit() ? dash_colour_now() : NULL;
    const int n = c == NULL ? 0 : c->count < max ? c->count : max;
    for (int i = 0; i < n; i++) memcpy(rgb[i], c->rgb[i], 3);
    return n;
}

/* port (gauge_light): inside a dial proper: the gauge's ellipse inset by a twelfth of its size each side (the rim is the dash's art) */
/* the ellipse of either dial's box */
int in_gauge(const Cockpit *k, int x, int y)
{
    return dial_ellipse(x, y, k->tach_x, k->tach_y, k->tach_w, k->tach_h) || dial_ellipse(x, y, k->sped_x, k->sped_y, k->sped_w, k->sped_h) ||
           cockpit_in_rpm_bar(k, x, y);   /* port */
}

int in_dial(const Cockpit *k, int x, int y)
{
    return dial_ellipse(x, y, k->tach_x + k->tach_w / 12, k->tach_y + k->tach_h / 12, k->tach_w - k->tach_w / 6, k->tach_h - k->tach_h / 6) ||
           dial_ellipse(x, y, k->sped_x + k->sped_w / 12, k->sped_y + k->sped_h / 12, k->sped_w - k->sped_w / 6, k->sped_h - k->sped_h / 6);
}


/* port (compose perf): what the class loop reads, so its rows can run on bands (each row is a function of the frame alone) */
typedef struct {
    const uint8_t *frame, *art;
    const Cockpit *k;
    const uint8_t *dash_mask;
    const DashColour *colour;   /* gauge_light 5: the car's colours, or NULL */
    uint8_t *classes;
    const uint8_t *wheel_t, *wheel_s, *wheel_w;
    const uint8_t *wheel_mask;   /* wheel_front_mask of the three, or NULL when no wheel is asked about */
    int lights_left, lights_top, lights_w, lights_h;
    int in_car, map_on, dim_tach, wheel_gauge, wheel_masked, lit_keyed;
    const uint8_t *dials;   /* gauge_dials: per pixel GAUGE_ELLIPSE (inside a dial's box's ellipse), GAUGE_DIAL (inside the smaller dial) */
    ClassCache *cache;      /* port (frame budget): the rows whose inputs have not changed since the last frame keep their classes */
    int cache_check;        /* TNFS_CLASS_CACHE_CHECK (dev): a row the cache calls the same is made again and compared */
} ClassJob;

/* port (frame budget): the ellipses of the two dials are a function of the cockpit alone, so each pixel's two tests (four ellipse sums a pixel) are made once per cockpit, not per frame */
enum { GAUGE_ELLIPSE = 1, GAUGE_DIAL = 2 };

static const uint8_t *gauge_dials(const Cockpit *k)
{
    static uint8_t flags[SCREEN_W * SCREEN_H];
    static int key[13], made;
    const int now[13] = { k->tach_x, k->tach_y, k->tach_w, k->tach_h, k->sped_x, k->sped_y, k->sped_w, k->sped_h,
                          k->rpm_bar.on, k->rpm_bar.x, k->rpm_bar.y, k->rpm_bar_w, k->rpm_bar_h };
    if (made && memcmp(key, now, sizeof key) == 0) return flags;
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++)
            flags[y * SCREEN_W + x] = (uint8_t)((in_gauge(k, x, y) ? GAUGE_ELLIPSE : 0) |
                                                (in_dial(k, x, y) ? GAUGE_DIAL : 0));
    memcpy(key, now, sizeof key), made = 1;
    return flags;
}

/* row y's classes into out[SCREEN_W] */
static void class_row(const ClassJob *j, int y, uint8_t *out)
{
    const uint8_t *const frame = j->frame, *const art = j->art, *const dash_mask = j->dash_mask;
    const DashColour *const colour = j->colour;
    const uint8_t *const wheel_mask = j->wheel_mask;
    const int lights_left = j->lights_left, lights_top = j->lights_top, lights_w = j->lights_w, lights_h = j->lights_h;
    const uint8_t *const dials = j->dials;
    const int in_car = j->in_car, map_on = j->map_on, dim_tach = j->dim_tach, wheel_gauge = j->wheel_gauge,
              wheel_masked = j->wheel_masked, lit_keyed = j->lit_keyed;
    for (int x = 0; x < SCREEN_W; x++) {
            const uint8_t v = frame[y * SCREEN_W + x];
            if (v == LAYER_KEY) {   /* nothing drawn: the 3D's, whatever the rest says (every test below is on a drawn pixel) */
                out[x] = LAYER_KEY;
                continue;
            }
            if (in_car && map_on && drive_hud.map_see_through && in_rect(x, y, DRIVE_BACK_X, DRIVE_BACK_Y, DRIVE_BACK_W, DRIVE_BACK_H)
                && v == drive_hud.back[DRIVE_VIEW_HEADER + (y - DRIVE_BACK_Y) * DRIVE_BACK_W + x - DRIVE_BACK_X]) {
                out[x] = LIGHT_CLASS_DASH;   /* port (BYTES-816): the map's back is the dash's, lit with it (its lines stay the HUD's) */
                continue;
            }
            int hud = !in_car || y < HUD_BAR_HEIGHT || (map_on && in_rect(x, y, DRIVE_MAP_X, DRIVE_MAP_Y, DRIVE_MAP_W, DRIVE_MAP_H));
            hud = hud || (in_car && v != art[y * SCREEN_W + x] && in_rect(x, y, lights_left, lights_top, lights_w, lights_h));
            int gauge = dials[y * SCREEN_W + x] & GAUGE_ELLIPSE;
            if (gauge && wheel_gauge && (wheel_mask[y * SCREEN_W + x] & WHEEL_MASK_FRONT)) gauge = 0;   /* port (gauge_wheel): the wheel in front of the dials is the dash's */
            hud = hud || gauge;
            if (hud && dim_tach && tach_dim_face(drive_hud.art.tach, x, y, v, (uint8_t)drive_hud.needle_colour, LAYER_KEY)) hud = 0;   /* port (tach_dim): the dial's face is half tinted */
            uint8_t class = v == LAYER_KEY ? LAYER_KEY : hud ? LIGHT_CLASS_HUD : LIGHT_CLASS_DASH;
            /* port (gauge_light): in the cockpit at night, a dial's bright marks (the numerals, the ticks) are lit: not the needle, not what is the dash's art under the dial (the ellipse's corners) */
            if (wheel_masked && v != LAYER_KEY && (wheel_mask[y * SCREEN_W + x] & (gauge ? WHEEL_MASK_FRONT : WHEEL_MASK_FRONT | WHEEL_MASK_W))) class = LIGHT_CLASS_DASH;   /* the wheel: the dash's half tint, whatever the mask says (in a gauge the dial is drawn over the 'w' frame: only the 't' / 's' frames are the wheel there) */
            else if (lit_keyed && v != LAYER_KEY && v != (uint8_t)drive_hud.needle_colour) {
                if (dash_mask != NULL) {   /* a hand-made mask decides alone: the automatic marks are off */
                    const uint8_t m = dash_mask[y * SCREEN_W + x];
                    if (m == DASH_MASK_DASH) class = LIGHT_CLASS_DASH;
                    else if (m == DASH_MASK_LIT || (m == DASH_MASK_DIAL && drive_wide_lit_pixel(v))) class = LIGHT_CLASS_LIT;
                } else if (class == LIGHT_CLASS_HUD && gauge) {
                    if (!(dials[y * SCREEN_W + x] & GAUGE_DIAL)) class = LIGHT_CLASS_DASH;   /* the ellipse's rim holds the dash's art (the speedo's arc): the dash's, not the dial's */
                    else if (drive_wide_lit_pixel(v)) class = LIGHT_CLASS_LIT;
                }
            }
            if (class == LIGHT_CLASS_LIT && colour != NULL && colour->slot[y * SCREEN_W + x] != 0)
                class = (uint8_t)(LIGHT_CLASS_LIT_COLOUR + colour->slot[y * SCREEN_W + x] - 1);   /* painted: its own colour; else the orange of gauge_light 3 */
            out[x] = class;
    }
}

/* the rows [top, bottom): a row whose inputs and settings are the last frame's keeps its classes (classes is static, so the row is still there) */
static void class_band(void *user, int top, int bottom)
{
    const ClassJob *j = user;
    for (int y = top; y < bottom; y++) {
        uint8_t *const out = j->classes + (size_t)y * SCREEN_W;
        const uint8_t *const input[CLASS_CACHE_INPUTS] = { j->frame, j->art, j->dash_mask, j->colour != NULL ? j->colour->slot : NULL, j->wheel_mask, j->dials };
        if (class_cache_row_same(j->cache, y, input)) {
            if (j->cache_check) {
                uint8_t again[SCREEN_W];
                class_row(j, y, again);
                if (memcmp(again, out, SCREEN_W) != 0) fprintf(stderr, "class cache: row %d kept but its classes changed\n", y);
            }
            continue;
        }
        class_row(j, y, out);
    }
}

/* `placed`: the 640 box where the map was and the dash is drawn instead (wide_art_placed), NULL when the map is there or it is not the dash;
 * `map_on`: the map is in its box (off, the box holds the dash's art and is the dash's like the rest of it) */
static void compose_classes(const LayerCompose *c, const uint8_t *frame, int in_car, const LayerRect *placed, int map_on)
{
    static uint8_t classes[SCREEN_W * SCREEN_H], *shadow;
    static size_t shadow_size;
    const size_t out = (size_t)drive_wide.width * SCREEN_H;
    if (shadow_size != out) {
        uint8_t *p = realloc(shadow, out);
        if (p == NULL) return;
        shadow = p, shadow_size = out;
    }
    const Cockpit *k = &drive_hud.cockpit;
    const uint8_t *art = dash_art_layer(k);
    if (in_car) dash_dump(k, art);
    /* the radar detector's lights (cockpit_lights: the big one at dash point 2, the five small at 3..7): they are lights, untinted; what in
     * their box the lights drew over the dash's art (the case round them is the art's: half) */
    int lights_left = k->dash_points[2].x, lights_right = lights_left, lights_top = k->dash_points[2].y;
    for (int i = 3; i < 8; i++) {
        if (k->dash_points[i].x < lights_left) lights_left = k->dash_points[i].x;
        if (k->dash_points[i].x > lights_right) lights_right = k->dash_points[i].x;
    }
    lights_left -= LIGHTS_PAD_LEFT, lights_top -= LIGHTS_PAD_TOP;
    const int detector = k->radar.kind == RADAR_DASH || k->radar.kind == RADAR_AT;   /* port: hidden or on the visor, there are no lights to keep untinted */
    const int lights_w = detector ? lights_right - lights_left + LIGHTS_PAD_RIGHT : 0, lights_h = detector ? LIGHTS_PAD_TOP + LIGHTS_PAD_BOTTOM : 0;
    const int lit_keyed = in_car && drive_light_gauges_lit() && port_gauge_light() > 0;   /* port (gauge_light) */
    const uint8_t *const dash_mask = lit_keyed ? dash_mask_now() : NULL;
    const DashColour *const colour = lit_keyed && port_gauge_light() == 5 ? dash_colour_now() : NULL;
    const int dim_tach = !in_car && drive_hud.police.screen == NULL && port_tach_dim();   /* port (tach_dim) */
    /* port (gauge_wheel): the 't' and 's' frames of this steering frame, the wheel drawn over the dials */
    const Car *const driven = drive_sim.race.player >= 0 && drive_sim.race.player < RACE_CARS ? drive_sim.race.cars[drive_sim.race.player] : NULL;
    const int wheel_gauge = in_car && driven != NULL && port_gauge_wheel();
    const int wheel_masked = lit_keyed && driven != NULL && dash_mask != NULL;   /* the wheel is drawn after the dash and turns: the mask never classes it */
    const int steer_negative = driven != NULL && driven->steer < 0;
    const int wheel_any = wheel_gauge || wheel_masked;
    const uint8_t *const wheel_t = wheel_any ? wheel_front_shape(k, 0, drive_hud.hud.unknown_4f9a20[0], steer_negative, drive_sim.race.mirrored) : NULL;
    const uint8_t *const wheel_s = wheel_any ? wheel_front_shape(k, 1, drive_hud.hud.unknown_4f9a20[0], steer_negative, drive_sim.race.mirrored) : NULL;
    const uint8_t *const wheel_w = wheel_masked ? wheel_front_shape(k, 2, drive_hud.hud.unknown_4f9a20[0], steer_negative, drive_sim.race.mirrored) : NULL;
    static uint8_t wheel_mask[WHEEL_MASK_SIZE];   /* the wheel's pixels for the frame, made once here and not asked about pixel by pixel */
    if (wheel_any) wheel_front_mask(wheel_w, wheel_t, wheel_s, art, wheel_mask);
    static ClassCache cache;
    static int cache_check = -1;
    if (cache_check < 0) cache_check = getenv("TNFS_CLASS_CACHE_CHECK") != NULL;
    const uint8_t *const dials = gauge_dials(k);
    const uint8_t *const wheel_plane = wheel_any ? wheel_mask : NULL;
    const ClassJob job = { frame, art, k, dash_mask, colour, classes, wheel_t, wheel_s, wheel_w, wheel_plane, lights_left, lights_top, lights_w, lights_h,
                           in_car, map_on, dim_tach, wheel_gauge, wheel_masked, lit_keyed, dials, &cache, cache_check };
    /* everything but the planes a class reads (class_row): a change makes every row be made again */
    struct {
        int in_car, map_on, dim_tach, wheel_gauge, wheel_masked, lit_keyed, lights_left, lights_top, lights_w, lights_h;
        uint32_t needle_colour;
        const void *tach;
        unsigned planes;
    } sig;
    memset(&sig, 0, sizeof sig);
    sig.in_car = in_car, sig.map_on = map_on, sig.dim_tach = dim_tach, sig.wheel_gauge = wheel_gauge, sig.wheel_masked = wheel_masked, sig.lit_keyed = lit_keyed;
    sig.lights_left = lights_left, sig.lights_top = lights_top, sig.lights_w = lights_w, sig.lights_h = lights_h;
    sig.needle_colour = (uint32_t)drive_hud.needle_colour, sig.tach = drive_hud.art.tach;
    const uint8_t *const planes[CLASS_CACHE_INPUTS] = { frame, art, dash_mask, colour != NULL ? colour->slot : NULL, wheel_plane, dials };
    for (int i = 0; i < CLASS_CACHE_INPUTS; i++) sig.planes |= planes[i] != NULL ? 1u << i : 0u;
    class_cache_begin(&cache, &sig, sizeof sig, SCREEN_W, SCREEN_H, sig.planes);
    bands_rows(0, SCREEN_H, class_band, (void *)&job);
    memset(shadow, LAYER_KEY, out);
    shadow_out = shadow;
    if (placed != NULL) wide_art_placed(placed, art, shadow, 1);   /* the dash placed where the map was is the dash's: half the tint, not the 3D's */
    LayerCompose classed = *c;
    drive_wide_dash_classed(&classed);
    const ComposeJob cj = { &classed, classes };
    bands_rows(0, c->layer_h, shadow_band, (void *)&cj);
    drive_wide_pointer_class(shadow);
    drive_light_world_class(shadow, drive_wide.width, SCREEN_H, drive_wide.scale);
}

/* what drive_wide_compose decides about this frame and hands to its parts */
typedef struct {
    const DriveMirror *m;
    int police, in_car, mirror_on, lights, map_on, box_on;
    int hide_top, hide_tach;   /* port (Restomod's F7): the top row's bar and the chase views' rev counter left out */
    LayerRect mirror;
    int32_t mirror_scale;
    int mirror_w;
    int mirror_end;            /* the picture's right end from the mirror's left, on the wide frame: a cut side's border follows to mirror_w */
    int border;                /* the columns of the frame's left border drawn again past a picture the 640 cuts */
    int body_top;              /* the first row of the mirror's body; above it only the stalk, in [stalk_left, stalk_right) */
    int stalk_left, stalk_right;
    HudAnchors a;
} WideFrame;

/* the mirror below its stalk, and where that goes: every part of the body is placed from this one corner, so their rows meet */
static LayerRect mirror_body(const WideFrame *w, ScreenPoint *at)
{
    const LayerRect body = { w->mirror.left, w->body_top, w->mirror.right, w->mirror.bottom };
    *at = (ScreenPoint){ w->a.mirror.x, w->a.mirror.y + (int)((int64_t)(w->body_top - w->mirror.top) * w->mirror_scale >> 16) };
    return body;
}

/* port: the wide screen's mirror: the CD art cuts it at the 640's right side, so it gets its left border again there, and its
 * stalk is found, to stand over its middle */
static void mirror_shape(WideFrame *w, const uint8_t *frame, LayerRect picture)
{
    const LayerRect *r = &w->mirror;
    const int thick = drive_hud.mirror_x - r->left;
    w->border = picture.right >= SCREEN_W && r->right >= SCREEN_W && thick > 0 ? thick : 0;
    w->body_top = r->top;
    w->stalk_left = SCREEN_W, w->stalk_right = 0;
    for (int y = r->top; y < drive_hud.mirror_y - thick; y++)
        for (int x = r->left; x < r->right; x++)
            if (frame[y * SCREEN_W + x] != LAYER_KEY) {
                if (x < w->stalk_left) w->stalk_left = x;
                if (x >= w->stalk_right) w->stalk_right = x + 1;
            }
    if (w->stalk_right > w->stalk_left) w->body_top = drive_hud.mirror_y - thick;
}

/* the frame's layout: who is drawn (the police screen, the cockpit, the mirror) and where the HUD's pieces go on the wide screen */
static WideFrame wide_frame_start(const RaceState *race, const uint8_t *frame)
{
    WideFrame w;
    memset(&w, 0, sizeof w);
    w.m = &drive_hud.mirror;
    const RaceCamera *camera = race->chase.camera;
    w.police = drive_hud.police.screen != NULL;
    w.in_car = !w.police && camera != NULL && camera->layout == 0;
    const DriveMirror *m = w.m;
    w.mirror_on = w.in_car && m->picture != NULL && m->state != 0 && !m->on_dash;  /* on the dash: with it */
    const LayerRect picture = { drive_hud.mirror_x, drive_hud.mirror_y, drive_hud.mirror_x + m->width - m->extra,
                                drive_hud.mirror_y + m->height };  /* as the frame holds it: a widened one's middle */
    w.mirror = w.mirror_on ? layer_grow_piece(frame, picture, MIRROR_FRAME, HUD_BAR_HEIGHT) : picture;
    w.mirror_scale = screen_mirror_scale(drive_wide.width);
    if (w.mirror_on) w.mirror_scale = drive_wide_dash_mirror_scale(m->width, w.mirror_scale);
    w.body_top = w.mirror.top;
    if (w.mirror_on && drive_wide.width > SCREEN_W) mirror_shape(&w, frame, picture);
    const int mirror_cols = w.mirror.right - w.mirror.left + (w.mirror_on ? m->extra : 0);
    w.mirror_end = (int)((int64_t)mirror_cols * w.mirror_scale >> 16);
    w.mirror_w = (int)((int64_t)(mirror_cols + w.border) * w.mirror_scale >> 16);
    const int mirror_h = (int)((int64_t)(w.mirror.bottom - w.mirror.top) * w.mirror_scale >> 16);
    const ScreenPoint sizes[7] = { { BAR_MIDDLE_640, HUD_BAR_HEIGHT }, { BAR_END_640 - BAR_MIDDLE_640, HUD_BAR_HEIGHT },
                                   { SCREEN_W - BAR_END_640, HUD_BAR_HEIGHT }, { w.mirror_w, mirror_h },
                                   { DRIVE_MAP_W, DRIVE_MAP_H }, { 0, 0 },   /* the radar detector stays on the dash */
                                   { GAUGE_SIZE, GAUGE_SIZE } };
    w.a = screen_hud_anchors(drive_wide.width, sizes, (ScreenPoint){ w.mirror.left, w.mirror.top });
    if (w.mirror_on) drive_wide_dash_mirror(w.mirror_w, &w.a.mirror);   /* between the wide art's visors */
    /* the box where the exe's 640 frame has it (the anchor is the dash's grab, 2 px on) when the wide path is on only for the dawn / dusk tint:
     * that frame is the day's; the other reasons keep the wide path's own place */
    if (drive_wide.width <= SCREEN_W && drive_light_time_tinted()) w.a.map = (ScreenPoint){ DRIVE_MAP_X, DRIVE_MAP_Y };
    return w;
}

/* the mirror: whole, or in two apart when widened; its stalk, when it has one, apart and over its middle */
static int mirror_pieces(const WideFrame *w, LayerPiece *pieces)
{
    const DriveMirror *m = w->m;
    ScreenPoint at;
    const LayerRect body = mirror_body(w, &at), *r = &body;
    int n = 0;
    if (body.top > w->mirror.top) {
        const int stalk_w = (int)((int64_t)(w->stalk_right - w->stalk_left) * w->mirror_scale >> 16);
        pieces[n++] = (LayerPiece){ { w->stalk_left, w->mirror.top, w->stalk_right, body.top }, at.x + (w->mirror_w - stalk_w) / 2, w->a.mirror.y, 1, 0 };
    }
    if (m->extra == 0) pieces[n++] = (LayerPiece){ *r, at.x, at.y, 1, 0 };
    else {  /* the frame in two, either side of the picture's middle, apart by the extra */
        const int mid = drive_hud.mirror_x + (m->width - m->extra) / 2;
        const int apart = (int)((int64_t)(mid - r->left + m->extra) * w->mirror_scale >> 16);
        pieces[n++] = (LayerPiece){ { r->left, r->top, mid, r->bottom }, at.x, at.y, 1, 0 };
        pieces[n++] = (LayerPiece){ { mid, r->top, r->right, r->bottom }, at.x + apart, at.y, 1, w->mirror_end - apart };  /* to the picture's end */
    }
    return n;
}

/* the left border turned over past the picture's right end */
static void mirror_border(const WideFrame *w, const uint8_t *frame, uint8_t *into)
{
    ScreenPoint at;
    const LayerRect body = mirror_body(w, &at), *r = &body;
    const int32_t scale = w->mirror_scale;
    const int from = at.x + w->mirror_end, to = at.x + w->mirror_w;
    const int rows = (int)((int64_t)(r->bottom - r->top) * scale >> 16);
    for (int y = 0; y < rows; y++) {
        const int sy = r->top + (int)(((int64_t)y << 16) / scale), dy = at.y + y;
        if (dy < 0 || dy >= SCREEN_H) continue;
        for (int x = from; x < to; x++) {
            int sx = r->left + (int)(((int64_t)(to - 1 - x) << 16) / scale);
            if (sx >= drive_hud.mirror_x) sx = drive_hud.mirror_x - 1;
            const uint8_t p = frame[sy * SCREEN_W + sx];
            if (p != LAYER_KEY && x >= 0 && x < drive_wide.width) into[(size_t)dy * drive_wide.width + x] = p;
        }
    }
}

/* the pieces of the layer, in order: the start lights or the bar's three groups with the map's box, the mirror (whole, or in two apart), or the gauge; returns how many */
static int wide_pieces(const WideFrame *w, LayerPiece pieces[12])
{
    const HudAnchors *a = &w->a;
    int n = 0;
    if (w->lights) {  /* the start lights whole, each at its width spread across the screen, not cut with the groups */
        for (int i = 0; i < LIGHT_COUNT; i++)
            pieces[n++] = wide_piece(i * LIGHT_STEP_640, 0, LIGHT_WIDTH, HUD_BAR_HEIGHT,
                                     (ScreenPoint){ screen_light_x(drive_wide.width, i), 0 }, 0);
        if (w->box_on) pieces[n++] = wide_box_piece(w->map_on, a->map);
    } else if (!w->police) {
        if (!w->hide_top) {
            pieces[n++] = wide_piece(0, 0, BAR_MIDDLE_640, HUD_BAR_HEIGHT, a->bar_start, 0);
            pieces[n++] = wide_piece(BAR_MIDDLE_640, 0, BAR_END_640 - BAR_MIDDLE_640, HUD_BAR_HEIGHT, a->bar_middle, 0);
            pieces[n++] = wide_piece(BAR_END_640, 0, SCREEN_W - BAR_END_640, HUD_BAR_HEIGHT, a->bar_end, 0);
        }
        if (w->box_on) pieces[n++] = wide_box_piece(w->map_on, a->map);
    }
    if (w->in_car) {
        if (w->mirror_on) n += mirror_pieces(w, pieces + n);
    } else if (!w->police && !w->hide_tach) {
        pieces[n++] = wide_piece(GAUGE_X_640, GAUGE_Y_640, GAUGE_SIZE, GAUGE_SIZE, a->gauge, 0);
    }
    return n;
}

/* the mirror's picture where the layer puts it (and the baked light's tint reaching it), the widened mirror's middle, and the strips between the lights or the bar's groups */
static void wide_mirror_and_strips(const WideFrame *w, const uint8_t *frame)
{
    const DriveMirror *m = w->m;
    const HudAnchors *a = &w->a;
    const CockpitScale mirror_cs = { w->mirror_scale, screen_cockpit_scale(drive_wide.width).crop_top };
    ScreenPoint at;
    const LayerRect body = mirror_body(w, &at);
    if (w->mirror_on) {  /* the picture's place in the layer, as wide_mirror puts it */
        const int left = (int)((int64_t)(drive_hud.mirror_x - body.left) * w->mirror_scale >> 16);
        const int top = (int)((int64_t)(drive_hud.mirror_y - body.top) * w->mirror_scale >> 16);
        const int out_w = (int)((int64_t)(drive_hud.mirror_x - body.left + m->width) * w->mirror_scale >> 16) - left;
        const int out_h = (int)((int64_t)(drive_hud.mirror_y - body.top + m->height) * w->mirror_scale >> 16) - top;
        drive_wide_hires_place(m, at.x + left, at.y + top, out_w, out_h);
        const int s = drive_wide.scale;   /* the picture shows the 3D: the baked light's tint reaches it */
        drive_light_world_rect(drive_wide.width * s, (at.x + left) * s, (at.y + top) * s, out_w * s, out_h * s);
    }
    if (w->in_car && m->on_dash && m->picture != NULL && m->state != 0) drive_wide_dash_hires_place(m, drive_hud.mirror_x, drive_hud.mirror_y);
    if (w->mirror_on && m->extra != 0) wide_mirror(frame, m, &body, at, &mirror_cs, drive_wide_canvas());
    if (w->mirror_on && w->border > 0) mirror_border(w, frame, drive_wide_canvas());
    if (w->lights) {  /* the strip between the lights */
        for (int i = 0; i + 1 < LIGHT_COUNT; i++)
            wide_strip_gap(frame, screen_light_x(drive_wide.width, i) + LIGHT_WIDTH, screen_light_x(drive_wide.width, i + 1));
    } else if (!w->police && !w->hide_top) {  /* the strip between the groups */
        wide_strip_gap(frame, a->bar_start.x + BAR_MIDDLE_640, a->bar_middle.x);
        wide_strip_gap(frame, a->bar_middle.x + BAR_END_640 - BAR_MIDDLE_640, a->bar_end.x);
    }
}

/* port (BYTES-815): the sun's flare asks what of the car lies over the sun: the layer's rows there, composed by themselves on a keyed frame */
static void sun_cover(const WideFrame *w, const LayerCompose *c, const uint8_t *frame, const uint8_t *shown)
{
    int top, bottom;
    static uint8_t *cover;
    static size_t cover_size;
    const size_t size = (size_t)c->width * (size_t)c->layer_h;
    if (!gen_sky_race_sun_rows(&top, &bottom)) return;
    if (cover_size < size) free(cover), cover_size = size, cover = malloc(size);
    if (cover == NULL) { cover_size = 0; return; }
    top = top / drive_wide.scale, bottom = bottom / drive_wide.scale + 1;
    top = top < 0 ? 0 : top, bottom = bottom > c->layer_h ? c->layer_h : bottom;
    if (bottom > top) memset(cover + (size_t)top * (size_t)c->width, LAYER_KEY, (size_t)(bottom - top) * (size_t)c->width);
    layer_compose_rows(c, shown, cover, top, bottom);
    /* and what is drawn over the composition: the widened mirror's middle, its border, the door mirror */
    if (w->mirror_on && w->m->extra != 0) {
        ScreenPoint at;
        const LayerRect body = mirror_body(w, &at);
        const CockpitScale cs = { w->mirror_scale, screen_cockpit_scale(drive_wide.width).crop_top };
        wide_mirror(frame, w->m, &body, at, &cs, cover);
    }
    if (w->mirror_on && w->border > 0) mirror_border(w, frame, cover);
    door_mirror_draw(cover, drive_wide.width, DASH_DROP);
    gen_sky_race_sun_cover(cover, c->width, c->layer_h, LAYER_KEY);
}

static ScreenPoint placed_map;   /* port (#417): drive_wide_map_at's */

ScreenPoint drive_wide_map_at(void) { return drive_wide_active() ? placed_map : (ScreenPoint){ DRIVE_MAP_X, DRIVE_MAP_Y }; }

void drive_wide_compose(const RaceState *race, const uint8_t *frame)
{
    place_count = 0;
    WideFrame w = wide_frame_start(race, frame);
    if (drive_hud.map_clear) w.a.map = screen_clear_map_at(w.a.map);   /* port (#417): no box to sit on the edge: the height of 4:3, as the rev counter's */
    placed_map = w.a.map;
    if (drive_wide_no_hud() && !w.in_car && !w.police) {   /* the 2D layer empty: the 3D shows through everywhere */
        memset(empty, LAYER_KEY, sizeof empty);
        frame = empty;
        w.mirror_on = 0;
    }
    w.hide_top = !w.police && (drive_hud_top_hidden(&drive_hud) || drive_wide_no_hud()), w.hide_tach = !w.police && !w.in_car && drive_hud_tach_hidden(&drive_hud);
    drive_light_world_rect(drive_wide.width * drive_wide.scale, 0, 0, 0, 0);
    LayerPiece pieces[12];
    w.lights = !w.police && !drive_wide_no_hud() && hud_start_lights_drawn(&drive_hud.hud, race->tick);
    /* 004f9b3c: off, the 640's map box holds the dash, and for a moment the gear gate (0041f5bc's state not 0). The box
     * is a piece at its size and anchor with the map, or with the gate; with neither it is the continuous dash. */
    w.map_on = drive_hud.map_shown != 0;
    w.box_on = dash_box_shown((DashBox)drive_hud.dash_box, drive_hud.map_shown, drive_hud.gate_state, w.in_car);
    LayerRect lever;   /* a car with no lever (its gate is the dash under it) has no box to lay apart: the dash runs on unbroken */
    if (w.box_on && !w.map_on && drive_hud.cockpit.gate != NULL && !gate_rect(drive_hud.cockpit.gate, dash_art_layer(&drive_hud.cockpit), &lever)) w.box_on = 0;
    if (drive_wide_no_hud() && w.in_car) {   /* the dash stays (it is the car); its top band (the bar, the start lights) and its map go: the dash's own art where the map was */
        memcpy(empty, frame, sizeof empty);
        memset(empty, LAYER_KEY, (size_t)SCREEN_W * HUD_BAR_HEIGHT);
        const uint8_t *art = drive_hud.cockpit_ready ? dash_art_layer(&drive_hud.cockpit) : NULL;   /* the map's place in the frame: the dash's own art (the frame as it is with the map off) */
        for (int y = DRIVE_MAP_Y; y < DRIVE_MAP_Y + DRIVE_MAP_H && y < SCREEN_H; y++)
            for (int x = DRIVE_MAP_X; x < DRIVE_MAP_X + DRIVE_MAP_W && x < SCREEN_W; x++) empty[(size_t)y * SCREEN_W + x] = art != NULL ? art[(size_t)y * SCREEN_W + x] : LAYER_KEY;
        frame = empty;
        w.lights = 0, w.map_on = 0;
        w.box_on = 0;
    }
    const int blank_top = w.hide_top && !w.lights;   /* the start lights stay: they are the signal */
    if ((blank_top || w.hide_tach) && frame != empty) {   /* port (Restomod's F7): the frame's top band (the bar) and the rev counter's square left to the 3D (the dash stays) */
        memcpy(empty, frame, sizeof empty);
        if (blank_top) memset(empty, LAYER_KEY, (size_t)SCREEN_W * HUD_BAR_HEIGHT);
        if (w.hide_tach)
            for (int y = GAUGE_Y_640; y < GAUGE_Y_640 + GAUGE_SIZE && y < SCREEN_H; y++)
                memset(empty + (size_t)y * SCREEN_W + GAUGE_X_640, LAYER_KEY, GAUGE_SIZE);
        frame = empty;
    }
    const int n = wide_pieces(&w, pieces);
    if (w.police && drive_hud.rgb != NULL) {  /* 004214e4's screen over its darkened, enlarged copy, as the menus */
        static uint8_t screen[SCREEN_W * SCREEN_H];
        uint8_t shade[256];
        for (size_t i = 0; i < sizeof screen; i++) screen[i] = frame[i] == LAYER_KEY ? 0 : frame[i];  /* none on black */
        backdrop_shade_table(drive_hud.rgb, shade);
        backdrop_compose(screen, drive_wide_canvas(), drive_wide.width, shade);
        drive_wide.ready = 1;
        return;
    }
    if (w.police) memset(drive_wide_canvas(), 0, (size_t)drive_wide.width * SCREEN_H);  /* 004214e4's screen on black */
    else if (drive_wide.scale > 1) memset(drive_wide.layer, LAYER_KEY, (size_t)drive_wide.width * SCREEN_H);  /* the 3D shows through */
    const LayerRect map = { DRIVE_MAP_X, DRIVE_MAP_Y, DRIVE_MAP_X + DRIVE_MAP_W, DRIVE_MAP_Y + DRIVE_MAP_H };
    LayerCompose c = { SCREEN_W, SCREEN_H, drive_wide.width, w.mirror_scale, w.in_car, pieces, n, NULL, NULL, NULL };
    drive_wide_dash_frame(w.in_car, &c);
    if (w.in_car && w.box_on) wide_art_placed(&map, dash_art_layer(&drive_hud.cockpit), drive_wide_canvas(), 0);  /* the dash where the map was */
    const int wipers_on = w.in_car && ported_view_wipers_active();
    const uint8_t *const shown = wipers_on || drive_wide_dash_has_blade() || drive_wide_dash_has_hide() ? blades_hidden(frame, wipers_on) : frame;   /* port (wipers): the dash art's own blades are not there when ours sweep (dep49: nor the nose, the 3D's under them) */
    compose_banded(&c, shown);
    if (w.in_car) sun_cover(&w, &c, frame, shown);
    else gen_sky_race_sun_cover(NULL, 0, 0, LAYER_KEY);
    if (drive_light_active()) compose_classes(&c, wipers_on ? nose_classed(shown) : shown, w.in_car, w.in_car && w.box_on ? &map : NULL, w.map_on);   /* the nose keeps the dash's light */
    wide_mirror_and_strips(&w, frame);
    if (w.in_car) door_mirror_draw(drive_wide_canvas(), drive_wide.width, DASH_DROP);
    else drive_light_world_shape(NULL, 0, 0);
    drive_wide.ready = 1;
}

/* port: a 640 screen of its own (the link race's wait) centred on black on the wide screen */
void drive_wide_centre(const uint8_t *frame)
{
    if (!drive_wide_active()) return;
    memset(drive_wide_canvas(), 0, (size_t)drive_wide.width * SCREEN_H);
    const LayerCompose c = { SCREEN_W, SCREEN_H, drive_wide.width, 1 << 16, 0, NULL, 0, NULL, NULL, NULL };
    layer_compose(&c, frame, drive_wide_canvas());
    drive_wide_finish();
}

int drive_screen_width(void)
{
    return drive_wide.width > SCREEN_W ? drive_wide.width : SCREEN_W;
}

/* port: what the frame shows: the wide screen's when there is one (width * scale x 480 * scale) */
const uint8_t *drive_output(const uint8_t *pixels, int *width)
{
    *width = drive_wide_active() ? drive_wide.width * drive_wide.scale : SCREEN_W;
    return drive_wide_active() ? drive_wide.pixels : pixels;
}

int drive_output_height(void)
{
    return drive_wide_active() ? SCREEN_H * drive_wide.scale : SCREEN_H;
}

/* port: the race drawn `width` wide (the headless frames at the format's width, the window at its platform's), and at
 * port.cfg's render scale (TNFS_RENDER_SCALE) times that each way */
static int scale_off;
void drive_wide_scale_off(void) { scale_off = 1; }

/* automatic at a render scale of 2 or 3; TNFS_CAR_DRAW_DISTANCE=0 (dev only) keeps the exe's distances */
static int car_distance_wanted(void)
{
    const char *const v = getenv("TNFS_CAR_DRAW_DISTANCE");
    return !(v != NULL && v[0] == '0' && v[1] == '\0');
}

/* port: every race's log says how it renders (the stats lines alone cannot tell a 2x frame from a 1x one, nor say
 * whether the render bands ran) */
static void log_render_setup(void)
{
    char text[96];
    bands_setup_text(text, sizeof text, drive_wide.scale, port_settings_load().render_bands, bands_threads(), platform_cpu_count());
    port_log("%s\n", text);
}

void drive_wide_size(int width)
{
    drive_wide.width = width;
    drive_wide.scale = scale_off ? 1 : port_render_scale();
    while (hud_hidden && drive_wide.scale > 1 && (width * drive_wide.scale > most_width || SCREEN_H * drive_wide.scale > most_height)) drive_wide.scale--;
    log_render_setup();
    car_draw_set_distance_scale(car_distance_wanted() ? drive_wide.scale : 1);   /* port: cars drawn as far as the scale shows them */
    car_draw_follow_profile(port_settings_profile(), 0);   /* port: Restomod's cars are never the low model (no pop-in); Stock and Restored keep the exe's switch (the cut is set each frame) */
    drive_mirror_widen(&drive_hud.mirror, width > SCREEN_W);
    free(drive_wide.layer);
    drive_wide.layer = NULL;
    if (!drive_wide_active() && !drive_hud_cycle_possible()) return;   /* port: Restomod's F7 may take the wide path mid-race: its buffers are there */
    screen_layouts(drive_wide.width > SCREEN_W ? drive_wide.width : SCREEN_W, port_settings_load().profile == PROFILE_STOCK, drive_wide.rows);
    if (hud_hidden) screen_layouts_fill(drive_wide.rows);   /* port: no top bar to leave room for */
    const size_t out = (size_t)drive_wide.width * drive_wide.scale * SCREEN_H * drive_wide.scale;
    uint8_t *p = realloc(drive_wide.pixels, out);
    uint8_t *layer = drive_wide.scale > 1 ? malloc((size_t)drive_wide.width * SCREEN_H) : NULL;
    if (p == NULL || (drive_wide.scale > 1 && layer == NULL)) {
        port_log("track_viewer: no wide screen buffer, 640 x 480\n");
        drive_wide.pixels = p != NULL ? p : drive_wide.pixels;
        free(layer);
        drive_wide.width = SCREEN_W, drive_wide.scale = 1;
        return;
    }
    drive_wide.pixels = p;
    drive_wide.layer = layer;
    memset(p, 0, out);
}
