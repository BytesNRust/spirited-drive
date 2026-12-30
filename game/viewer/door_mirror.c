/* port: the door mirrors (door_mirror.h). */
#include "game/viewer/door_mirror.h"

#include "game/sys/port_extras.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/viewer/screen_layout.h"
#include "viewer/drive_light.h"
#include "viewer/drive_session.h"
#include "game/viewer/gen_sky_race.h"
#include "viewer/drive_wide_private.h"

#include "game/gfx/quad.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The camera of the left mirror: left of the eye, above it and ahead of it (game metres in 16.16), turned outwards (24-bit angle), its field. */
enum { EYE_LEFT = 0x10000, EYE_UP = -9830, EYE_AHEAD = 0x10000, TURN = 9 * 0x1000000 / 360, FIELD = 34 };   /* a sliver of the car at the inner edge */

static MirrorsShown shown = MIRRORS_INSIDE;
static uint8_t *glass;   /* DASH_WIDE_W x DASH_WIDE_H, 1 = glass; NULL: no reflection to draw */
static int gx0, gy0, gw, gh, have_view;
static DriveMirror own;

/* the mode's Dash view mirrors row, read once a race (its cockpit's load) */
static MirrorsShown setting(void)
{
    static unsigned for_dash;
    static int made;
    if (!made || for_dash != drive_hud.dash_serial) {
        made = 1, for_dash = drive_hud.dash_serial;
        shown = port_settings_load().profile == PROFILE_RESTOMOD ? (MirrorsShown)port_extras_load().mirrors : MIRRORS_INSIDE;
    }
    return shown;
}

int door_mirror_hidden(void) { return setting() == MIRRORS_HIDDEN; }

static uint8_t under[SCREEN_W * SCREEN_H];   /* the target before the cockpit, for a frame that holds its 3D view itself */
static int under_h;

void door_mirror_keep(const QuadTarget *target)
{
    under_h = 0;
    if (!door_mirror_hidden() || target->pixels == NULL || target->pitch != SCREEN_W) return;
    under_h = target->clip_bottom < SCREEN_H ? target->clip_bottom : SCREEN_H;
    if (!drive_wide_active()) memcpy(under, target->pixels, (size_t)SCREEN_W * under_h);
}

/* Columns [left, right) of the row give way to what is under the dash: over a 3D drawn apart, the see-through key. */
static void give_way(const QuadTarget *target, int row, int left, int right)
{
    uint8_t *const at = target->pixels + row * SCREEN_W + left;
    if (drive_wide_active()) memset(at, LAYER_KEY, (size_t)(right - left));
    else memcpy(at, under + row * SCREEN_W + left, (size_t)(right - left));
}

/* The mirror's frame stands FRAME pixels round its picture; its stalk goes up from there to the roof, told apart by its width. */
void door_mirror_remove_inside(const QuadTarget *target, int32_t x, int32_t y, int32_t w, int32_t h)
{
    enum { FRAME = 4 };
    const int left = x - FRAME > 0 ? x - FRAME : 0, right = x + w + FRAME < SCREEN_W ? x + w + FRAME : SCREEN_W;
    const int top = y - FRAME > 0 ? y - FRAME : 0, bottom = y + h + FRAME < under_h ? y + h + FRAME : under_h;
    if (under_h == 0 || left >= right || top >= bottom) return;
    for (int row = top; row < bottom; row++) give_way(target, row, left, right);
    for (int row = top - 1; row >= 0; row--) {
        const uint8_t *const at = target->pixels + row * SCREEN_W;
        int drawn = 0;
        for (int i = left; i < right; i++) drawn += drive_wide_active() ? at[i] != LAYER_KEY : at[i] != under[row * SCREEN_W + i];
        if (drawn > (right - left) / 2) break;   /* the roof */
        give_way(target, row, left, right);
    }
}

/* the glass's box in the art, and the reflection's picture of its size */
static void take_glass(const uint8_t *rgba)
{
    int x0 = DASH_WIDE_W, y0 = DASH_WIDE_H, x1 = -1, y1 = -1;
    glass = calloc(DASH_WIDE_W, DASH_WIDE_H);
    for (int y = 0; glass != NULL && y < DASH_WIDE_H; y++)
        for (int x = 0; x < DASH_WIDE_W; x++)
            if (rgba[((size_t)y * DASH_WIDE_W + x) * 4 + 3] >= 128) {
                glass[y * DASH_WIDE_W + x] = 1;
                x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
            }
    if (x1 < 0) { free(glass), glass = NULL; return; }
    gx0 = x0, gy0 = y0, gw = x1 - x0 + 1, gh = y1 - y0 + 1;
    drive_mirror_start_sized(&own, gw, gh);
    own.turn = TURN, own.narrow = FIELD;
}

void door_mirror_load(DashWide *art, const char *folder, const char *stem)
{
    free(glass), glass = NULL;
    drive_mirror_free(&own);
    have_view = 0;
    if (art == NULL || (setting() != MIRRORS_DOORS && setting() != MIRRORS_DOORS_PLAIN)) return;
    char path[1200];
    static DashWide doors, pane;
    if (snprintf(path, sizeof path, "%s%s_doors.png", folder, stem) >= (int)sizeof path || !drive_wide_dash_read_art(&doors, path)) return;
    if (snprintf(path, sizeof path, "%s%s_doorglass.png", folder, stem) < (int)sizeof path && drive_wide_dash_read_art(&pane, path)) {
        dash_wide_over(art->rgba, doors.rgba);
        dash_wide_over(art->rgba, pane.rgba);   /* the plain glass: what shows without a reflection */
        if (shown == MIRRORS_DOORS) take_glass(pane.rgba);
        printf("door mirror: %s\n", stem);
        dash_wide_free(&pane);
    }
    dash_wide_free(&doors);
}

void door_mirror_render(const DriveMirrorWorld *mirror, int32_t mirror_count)
{
    if (glass == NULL || own.picture == NULL || !drive_wide_dash_on()) return;
    own.enclosed_colour = drive_hud.mirror.enclosed_colour;
    own.property8_colour = drive_hud.mirror.property8_colour;
    own.state = 1;
    memcpy(own.car_rows, drive_hud.mirror.car_rows, sizeof own.car_rows);
    int32_t rows_again = 1;
    DriveMirrorWorld world = *mirror;
    world.rows_again = &rows_again;
    DriveMirrorFrame pass;
    drive_mirror_zoom(&own, 0);   /* drawn on the 2D layer at its own size */
    own.self = mirror->followed;   /* its own flank */
    if (!drive_mirror_begin(&own, &world, &pass)) return;
    const MirrorFrameOps o = drive_mirror_ops(&pass);
    o.view(o.ctx, 1);
    /* the eye moved to the left mirror: the camera's axes are the matrix's columns (x: the car's left, seen backwards) */
    int32_t *const eye = (int32_t *)mirror->race->chase.position;
    const int32_t was[3] = { eye[0], eye[1], eye[2] };
    for (int k = 0; k < 3; ++k)
        eye[k] += (int32_t)(((int64_t)EYE_LEFT * own.matrix[3 * k] + (int64_t)EYE_UP * own.matrix[3 * k + 1] - (int64_t)EYE_AHEAD * own.matrix[3 * k + 2]) >> 16);
    o.transform(o.ctx);
    o.select(o.ctx);
    o.sky(o.ctx);
    o.scene(o.ctx, mirror_count);
    o.flip(o.ctx);
    o.view(o.ctx, 0);
    eye[0] = was[0], eye[1] = was[1], eye[2] = was[2];
    have_view = 1;
}

void door_mirror_draw(uint8_t *canvas, int width, int drop)
{
    if (glass == NULL || !have_view || own.picture == NULL || !drive_wide_dash_on()) { drive_light_world_shape(NULL, 0, 0); return; }
    const uint8_t *const from = own.picture + DRIVE_MIRROR_SHAPE_HEADER;
    const int pw = own.width, ph = own.height;
    const int *const column = screen_dash_rest_columns(width);
    static uint8_t *lit;
    static size_t lit_size;
    if (lit_size < (size_t)width * SCREEN_H) free(lit), lit_size = (size_t)width * SCREEN_H, lit = malloc(lit_size);
    if (lit != NULL) memset(lit, 0, (size_t)width * SCREEN_H);
    /* only the glass's box of the screen: its columns once, its rows as they come */
    int level = -1;   /* port (generated sky): the screen row the picture's skyline lands on */
    int left = width, right = 0;
    for (int x = 0; x < width; x++) {
        const int at = dash_wide_art_at(column[x], SCREEN_H / 2, width, drop);
        if (at >= 0 && at % DASH_WIDE_W >= gx0 && at % DASH_WIDE_W < gx0 + gw) left = x < left ? x : left, right = x + 1;
    }
    for (int y = 0; y < SCREEN_H && left < right; y++) {
        const int rest = screen_dash_rest_row(y);
        const int first = dash_wide_art_at(column[left], rest, width, drop);
        if (first < 0 || first / DASH_WIDE_W < gy0 || first / DASH_WIDE_W >= gy0 + gh) continue;
        if (level < 0 && (first / DASH_WIDE_W - gy0) * ph / gh >= own.level) level = y;
        for (int x = left; x < right; x++) {
            const int at = dash_wide_art_at(column[x], rest, width, drop);
            if (at < 0 || !glass[at]) continue;
            const int u = (at % DASH_WIDE_W - gx0) * pw / gw, v = (at / DASH_WIDE_W - gy0) * ph / gh;
            canvas[(size_t)y * width + x] = from[(size_t)v * pw + u];
            if (lit != NULL) lit[(size_t)y * width + x] = 1;
        }
    }
    if (level >= 0) gen_sky_race_mirror_at(GEN_SKY_MIRROR_DOOR, (float)level / SCREEN_H);
    drive_light_world_shape(lit, width, SCREEN_H);   /* the glass shows the 3D: the whole tint, not the dash's half */
}
