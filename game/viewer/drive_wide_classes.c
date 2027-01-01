/* port: the wide frame's plane of light classes (the dash's art, the HUD, the gauges' lit parts) for the baked light's time of day, out of drive_wide.c. */
#include "viewer/drive_session.h"
#include "viewer/drive_wide_private.h"
#include "viewer/layer_compose.h"
#include "viewer/class_cache.h"
#include "viewer/dial_ellipse.h"
#include "viewer/drive_light.h"
#include "game/sys/bands.h"
#include "game/sys/mod_set.h"
#include "game/sys/port_settings.h"
#include "game/race/dash_color.h"
#include "game/race/dash_mask.h"
#include "game/race/tach_dim.h"
#include "game/race/wheel_front.h"
#include "platform/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static uint8_t *shadow_out;
static void shadow_band(void *user, int top, int bottom)
{
    const ComposeJob *job = user;
    layer_compose_rows(job->c, job->frame, shadow_out, top, bottom);
}

/* `placed`: the 640 box where the map was and the dash is drawn instead (drive_wide_art_placed), NULL when the map is there or it is not the dash;
 * `map_on`: the map is in its box (off, the box holds the dash's art and is the dash's like the rest of it) */
void drive_wide_compose_classes(const LayerCompose *c, const uint8_t *frame, int in_car, const LayerRect *placed, int map_on)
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
    if (placed != NULL) drive_wide_art_placed(placed, art, shadow, 1);   /* the dash placed where the map was is the dash's: half the tint, not the 3D's */
    LayerCompose classed = *c;
    drive_wide_dash_classed(&classed);
    const ComposeJob cj = { &classed, classes };
    bands_rows(0, c->layer_h, shadow_band, (void *)&cj);
    drive_wide_pointer_class(shadow);
    drive_light_world_class(shadow, drive_wide.width, SCREEN_H, drive_wide.scale);
}
