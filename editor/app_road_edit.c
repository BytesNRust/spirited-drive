/* Editing the trace's points on the App: add, insert and remove a point, and its height, width, surface and bank (split from app.c). */
#include "app.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_status(App *a, const char *text)
{
    snprintf(a->status, sizeof a->status, "%s", text);
}

/* a copy of the trace's points with `point` put at `index` (0..count: index == count appends) */
static TracePoint *points_with(const App *a, int index, TracePoint point)
{
    TracePoint *more = malloc(sizeof *more * (size_t)(a->trace.count + 1));
    if (more == NULL) return NULL;
    memcpy(more, a->trace.points, sizeof *more * (size_t)index);
    more[index] = point;
    memcpy(more + index + 1, a->trace.points + index, sizeof *more * (size_t)(a->trace.count - index));
    return more;
}

static void put_points(App *a, TracePoint *points, int count, int selected)
{
    free(a->trace.points);
    a->trace.points = points;
    a->trace.count = count;
    a->selected = selected;
    a->scenery_sel = -1;   // a new point is what was chosen last
    a->dirty = 1;
}

/* the point after the last one, along the last segment */
static TracePoint extension(const App *a)
{
    const TracePoint *last = &a->trace.points[a->trace.count - 1], *prev = &a->trace.points[a->trace.count - 2];
    const double dx = last->x - prev->x, dz = last->z - prev->z, len = hypot(dx, dz);
    TracePoint p = *last;
    if (len > 0) {
        p.x += dx / len * APP_NEW_STEP;
        p.z += dz / len * APP_NEW_STEP;
    } else {
        p.z += APP_NEW_STEP;
    }
    return p;
}

static int can_add(App *a)
{
    if (a->trace.count < PROJECT_POINTS_MAX) return 1;
    set_status(a, "the trace has the most points it can hold");
    return 0;
}

void app_add_point(App *a)
{
    if (a->kind != APP_KIND_TRACK) return;
    if (!can_add(a)) return;
    TracePoint *more = points_with(a, a->trace.count, extension(a));
    if (more == NULL) {
        set_status(a, "out of memory");
        return;
    }
    put_points(a, more, a->trace.count + 1, a->trace.count);
    set_status(a, "point added at the end");
}

void app_insert_point(App *a)
{
    if (a->kind != APP_KIND_TRACK) return;
    if (a->selected < 0) {
        set_status(a, "select a point first (click it)");
        return;
    }
    if (a->selected == a->trace.count - 1) {
        app_add_point(a);
        return;
    }
    if (!can_add(a)) return;
    const TracePoint *p = &a->trace.points[a->selected], *q = &a->trace.points[a->selected + 1];
    const TracePoint mid = { .x = (p->x + q->x) / 2, .z = (p->z + q->z) / 2, .h = track_trace_height_at(a->trace.points, a->trace.count, a->selected, 0.5) };   /* on the curve: no height moves */
    TracePoint *more = points_with(a, a->selected + 1, mid);
    if (more == NULL) {
        set_status(a, "out of memory");
        return;
    }
    track_trace_keys_insert_point(a->trace.keys, a->trace.key_count, a->selected + 1);   // the keys stay on their points
    put_points(a, more, a->trace.count + 1, a->selected + 1);
    set_status(a, "point inserted after the selected one");
}

int app_insert_point_at(App *a, int seg, double frac)
{
    if (a->kind != APP_KIND_TRACK) return 0;
    if (seg < 0 || seg + 1 >= a->trace.count || !(frac >= APP_INSERT_MARGIN && frac <= 1 - APP_INSERT_MARGIN)) {
        set_status(a, "click a place on the profile between two points first");
        return 0;
    }
    if (!can_add(a)) return 0;
    const TracePoint *p = &a->trace.points[seg], *q = &a->trace.points[seg + 1];
    const TracePoint at = { .x = p->x + frac * (q->x - p->x), .z = p->z + frac * (q->z - p->z), .h = track_trace_height_at(a->trace.points, a->trace.count, seg, frac) };   /* on the curve: no height moves */
    TracePoint *more = points_with(a, seg + 1, at);
    if (more == NULL) {
        set_status(a, "out of memory");
        return 0;
    }
    track_trace_keys_insert_point(a->trace.keys, a->trace.key_count, seg + 1);   // the keys stay on their points
    put_points(a, more, a->trace.count + 1, seg + 1);
    set_status(a, "point inserted at the clicked place");
    return 1;
}

void app_profile_place(App *a, int seg, double frac)
{
    a->profile_place.set = 1;
    a->profile_place.seg = seg;
    a->profile_place.frac = frac;
}

int app_insert_here(App *a)
{
    if (!a->profile_place.set) {
        set_status(a, "click a place on the profile between two points first");
        return 0;
    }
    const int done = app_insert_point_at(a, a->profile_place.seg, a->profile_place.frac);
    if (done) a->profile_place.set = 0;
    return done;
}

void app_set_point_height(App *a, int point, double metres)
{
    if (a->kind != APP_KIND_TRACK || point < 0 || point >= a->trace.count || !(fabs(metres) <= 1e9)) return;   /* not a number: nothing */
    double want = round(metres / TRACE_HEIGHT_STEP_M) * TRACE_HEIGHT_STEP_M;
    want = want > TRACE_HEIGHT_MAX_M ? TRACE_HEIGHT_MAX_M : want < -TRACE_HEIGHT_MAX_M ? -TRACE_HEIGHT_MAX_M : want;
    if (a->trace.points[point].h == want) return;   // the same: nothing changed
    a->trace.points[point].h = want;
    a->dirty = 1;
}

/* a width for a key: inside the road's range and a whole byte, a quarter of a metre */
static double key_metres(double metres)
{
    const double m = metres < TRACE_ROAD_MIN_M ? TRACE_ROAD_MIN_M : metres > TRACE_ROAD_MAX_M ? TRACE_ROAD_MAX_M : metres;
    return round(m * TRACE_WIDTH_PER_METRE) / TRACE_WIDTH_PER_METRE;
}

void app_set_point_width(App *a, int point, double metres)
{
    if (a->kind != APP_KIND_TRACK || point < 0 || point >= a->trace.count) return;
    TraceKey v;
    memset(&v, 0, sizeof v);
    v.has = TRACE_KEY_WIDTH, v.width_m = key_metres(metres);
    app_set_scoped(a, point, &v);
}

void app_clear_point_width(App *a, int point)
{
    if (a->kind != APP_KIND_TRACK) return;
    const int before = a->trace.key_count;
    const int at = track_trace_key_find(a->trace.keys, a->trace.key_count, point);
    const int had = at >= 0 && (a->trace.keys[at].has & TRACE_KEY_WIDTH);
    track_trace_key_clear_width(a->trace.keys, &a->trace.key_count, point);
    if (had || a->trace.key_count != before) a->dirty = 1;
}

void app_set_point_surface(App *a, int point, int side, TraceSurface surface)
{
    if (a->kind != APP_KIND_TRACK || point < 0 || point >= a->trace.count) return;
    if (surface == TRACE_SURFACE_INHERIT) {   // inherit again: that side's key goes
        const int at = track_trace_key_find(a->trace.keys, a->trace.key_count, point);
        if (at < 0 || !(a->trace.keys[at].has & TRACE_KEY_SHOULDER_SURFACE)) return;   // nothing to inherit again
        const TraceSurface now = side == TRACK_GEN_LEFT ? a->trace.keys[at].shoulder_l_surface : a->trace.keys[at].shoulder_r_surface;
        if (now == TRACE_SURFACE_INHERIT) return;
        track_trace_key_set_surface(&a->trace.keys, &a->trace.key_count, &a->trace.key_cap, point, side, surface);
        a->dirty = 1;
        return;
    }
    if ((side != TRACK_GEN_LEFT && side != TRACK_GEN_RIGHT) || (surface != TRACE_SURFACE_VERGE && surface != TRACE_SURFACE_TARMAC)) return;
    TraceKey v;
    memset(&v, 0, sizeof v);
    v.has = TRACE_KEY_SHOULDER_SURFACE;
    *(side == TRACK_GEN_LEFT ? &v.shoulder_l_surface : &v.shoulder_r_surface) = surface;
    app_set_scoped(a, point, &v);
}

int app_tarmac_art_note(const App *a, char *text, size_t cap)
{
    if (a->kind != APP_KIND_TRACK || a->art_generic) return 0;
    for (int i = 0; i < a->trace.key_count; ++i) {
        const TraceKey *k = &a->trace.keys[i];
        if ((k->has & TRACE_KEY_SHOULDER_SURFACE) && (k->shoulder_l_surface == TRACE_SURFACE_TARMAC || k->shoulder_r_surface == TRACE_SURFACE_TARMAC)) {
            snprintf(text, cap, "an asphalt shoulder (Road profile) draws with bank 4 of the art (%s), which is asphalt only in Studio's own GENERIC.FAM: check it in the game",
                     a->project.art);
            return 1;
        }
    }
    return 0;
}

void app_set_point_bank(App *a, int point, double degrees)
{
    if (a->kind != APP_KIND_TRACK || point < 0 || point >= a->trace.count || !isfinite(degrees)) return;
    const double most = TRACE_BANK_INPUT_MAX_DEG;
    TraceKey v;
    memset(&v, 0, sizeof v);
    v.has = TRACE_KEY_BANK, v.bank_deg = round((degrees < -most ? -most : degrees > most ? most : degrees) * 10) / 10;
    app_set_scoped(a, point, &v);
}

void app_clear_point_bank(App *a, int point)
{
    if (a->kind != APP_KIND_TRACK) return;
    const int at = track_trace_key_find(a->trace.keys, a->trace.key_count, point);
    if (at < 0 || !(a->trace.keys[at].has & TRACE_KEY_BANK)) return;
    track_trace_key_clear_bank(a->trace.keys, &a->trace.key_count, point);
    a->dirty = 1;
}

void app_remove_point(App *a)
{
    if (a->kind != APP_KIND_TRACK) return;
    if (a->selected < 0) {
        set_status(a, "select a point first (click it)");
        return;
    }
    if (a->trace.count <= TRACE_POINTS_MIN) {
        char text[64];
        snprintf(text, sizeof text, "a trace keeps %d points", TRACE_POINTS_MIN);
        set_status(a, text);
        return;
    }
    TracePoint *fewer = malloc(sizeof *fewer * (size_t)(a->trace.count - 1));
    if (fewer == NULL) {
        set_status(a, "out of memory");
        return;
    }
    memcpy(fewer, a->trace.points, sizeof *fewer * (size_t)a->selected);
    memcpy(fewer + a->selected, a->trace.points + a->selected + 1, sizeof *fewer * (size_t)(a->trace.count - a->selected - 1));
    const int next = a->selected < a->trace.count - 1 ? a->selected : a->trace.count - 2;
    track_trace_keys_remove_point(a->trace.keys, &a->trace.key_count, a->selected);   // its key goes with it
    put_points(a, fewer, a->trace.count - 1, next);
    set_status(a, "point removed");
}
