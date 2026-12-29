/* See light_clip.h. */
#include "light_clip.h"

#include "light_band.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int clip_fail(char *why, size_t cap, const char *text)
{
    if (why != NULL && cap > 0) snprintf(why, cap, "%s", text);
    return 0;
}

static int on_road(const LightSel *s, unsigned nodes)
{
    return s->from <= s->to && s->to < nodes && s->r0 >= 0 && s->r0 <= s->r1 && s->r1 < LT_POINTS;
}

int light_clip_copy(LightClip *c, const LightTrack *f, int time, const unsigned char *made, unsigned nodes, const LightSel *s)
{
    light_clip_free(c);
    if (!on_road(s, nodes)) return 0;
    const unsigned n = s->to - s->from + 1;
    unsigned char *out = malloc((size_t)nodes * LT_POINTS), *marks = malloc((size_t)nodes * LT_POINTS), *value = malloc((size_t)n * LT_POINTS);
    const int ok = out != NULL && marks != NULL && value != NULL;
    if (ok) {
        light_band_cells(f, time, made, nodes, out, marks);
        memcpy(value, out + (size_t)s->from * LT_POINTS, (size_t)n * LT_POINTS);
        *c = (LightClip){ n, s->r0, s->r1, value };
    } else {
        free(value);
    }
    free(out), free(marks);
    return ok;
}

void light_clip_free(LightClip *c)
{
    free(c->value);
    *c = (LightClip){ 0, 0, 0, NULL };
}

unsigned light_clip_lands(const LightClip *c, unsigned at, unsigned nodes, int circuit)
{
    if (at >= nodes) return 0;
    const unsigned room = circuit ? nodes : nodes - at;
    return c->nodes < room ? c->nodes : room;
}

int light_clip_paste(LightTrack *f, int time, const unsigned char *made, unsigned nodes, const LightClip *c, unsigned at, int circuit, char *why, size_t cap)
{
    const unsigned n = light_clip_lands(c, at, nodes, circuit);
    if (n == 0) return clip_fail(why, cap, "nothing to paste there");
    unsigned char *base = malloc((size_t)nodes * LT_POINTS), *marks = malloc((size_t)nodes * LT_POINTS);
    int *paint = malloc((size_t)nodes * LT_POINTS * sizeof *paint);
    LightTrackPaint *v = malloc((size_t)n * sizeof *v);
    int ok = base != NULL && marks != NULL && paint != NULL && v != NULL;
    if (ok) {
        light_band_base(f, time, made, nodes, base, marks);
        light_track_paint_offsets(f, time, nodes, paint);
        for (unsigned k = 0; k < n; k++) {
            const unsigned node = (at + k) % nodes;
            v[k].node = node;
            memcpy(v[k].value, paint + (size_t)node * LT_POINTS, sizeof v[k].value);
            for (int r = c->r0; r <= c->r1; r++) {
                const int p = light_band_row_point[r];
                v[k].value[p] = (int)c->value[(size_t)k * LT_POINTS + p] - (int)base[(size_t)node * LT_POINTS + p];
            }
        }
        ok = light_track_set_paint(f, time, v, (int)n, why, cap);
    } else {
        clip_fail(why, cap, "out of memory");
    }
    free(base), free(marks), free(paint), free(v);
    return ok;
}

/* the offsets of the selected cells to 0 */
static int delete_paint(LightTrack *f, int time, unsigned nodes, const LightSel *s, char *why, size_t cap)
{
    const unsigned n = s->to - s->from + 1;
    int *paint = malloc((size_t)nodes * LT_POINTS * sizeof *paint);
    LightTrackPaint *v = malloc((size_t)n * sizeof *v);
    int changed = 0, ok = paint != NULL && v != NULL;
    if (ok) {
        light_track_paint_offsets(f, time, nodes, paint);
        for (unsigned node = s->from; node <= s->to; node++) {
            LightTrackPaint *const one = &v[changed];
            one->node = node;
            memcpy(one->value, paint + (size_t)node * LT_POINTS, sizeof one->value);
            int any = 0;
            for (int r = s->r0; r <= s->r1; r++) {
                any |= one->value[light_band_row_point[r]] != 0;
                one->value[light_band_row_point[r]] = 0;
            }
            changed += any;
        }
        if (changed > 0) ok = light_track_set_paint(f, time, v, changed, why, cap);
    } else {
        clip_fail(why, cap, "out of memory");
    }
    free(paint), free(v);
    return ok;
}

/* `r` as it is over nodes from..to */
static int add_rows(LightTrack *f, int time, const LightTrackRows *r, unsigned from, unsigned to, char *why, size_t cap)
{
    LightTrackRows one = *r;
    one.from = from, one.to = to;
    return light_track_set_rows(f, time, -1, &one, why, cap);
}

/* one `rows` line added again without the selected cells: as it was outside the stretch; inside, gone when all the points are selected, else the made light in the selected ones (a line per run of
 * nodes with the same values) */
static int add_split(LightTrack *f, int time, const unsigned char *made, const LightTrackRows *r, const LightSel *s, char *why, size_t cap)
{
    if (r->to < s->from || r->from > s->to) return add_rows(f, time, r, r->from, r->to, why, cap);
    if (r->from < s->from && !add_rows(f, time, r, r->from, s->from - 1, why, cap)) return 0;
    if (s->r0 > 0 || s->r1 < LT_POINTS - 1) {
        const unsigned from = r->from > s->from ? r->from : s->from, to = r->to < s->to ? r->to : s->to;
        LightTrackRows run = *r;
        run.from = from;
        for (unsigned node = from; node <= to; node++) {
            LightTrackRows here = *r;
            for (int row = s->r0; row <= s->r1; row++) here.value[light_band_row_point[row]] = made[(size_t)node * LT_POINTS + light_band_row_point[row]];
            if (node > from && memcmp(here.value, run.value, sizeof run.value) != 0) {
                if (!add_rows(f, time, &run, run.from, node - 1, why, cap)) return 0;
                run.from = node;
            }
            memcpy(run.value, here.value, sizeof run.value);
        }
        if (!add_rows(f, time, &run, run.from, to, why, cap)) return 0;
    }
    return r->to <= s->to || add_rows(f, time, r, s->to + 1, r->to, why, cap);
}

/* the `rows` lines from the first one over the stretch on are taken out and added again, so they keep the order the game applies them in */
static int delete_rows(LightTrack *f, int time, const unsigned char *made, const LightSel *s, char *why, size_t cap)
{
    const int count = light_track_count(f, time, LT_ROWS);
    LightTrackRows r;
    int first = 0;
    while (first < count && light_track_get_rows(f, time, first, &r) && (r.to < s->from || r.from > s->to)) first++;
    if (first == count) return 1;
    LightTrackRows *kept = malloc((size_t)(count - first) * sizeof *kept);
    if (kept == NULL) return clip_fail(why, cap, "out of memory");
    int ok = 1;
    for (int i = first; ok && i < count; i++) ok = light_track_get_rows(f, time, i, &kept[i - first]);
    for (int i = count - 1; ok && i >= first; i--) ok = light_track_remove(f, time, LT_ROWS, i, why, cap);
    for (int i = 0; ok && i < count - first; i++) ok = add_split(f, time, made, &kept[i], s, why, cap);
    free(kept);
    return ok;
}

int light_clip_delete(LightTrack *f, int time, const unsigned char *made, unsigned nodes, const LightSel *s, char *why, size_t cap)
{
    if (!on_road(s, nodes)) return clip_fail(why, cap, "that stretch is not on the road");
    size_t size = 0;
    char *const before = light_track_format(f, &size);   /* a failure halfway leaves the file as it was */
    if (before == NULL) return clip_fail(why, cap, "out of memory");
    const int ok = delete_paint(f, time, nodes, s, why, cap) && delete_rows(f, time, made, s, why, cap);
    LightTrack was;
    char reason[LT_WHY];
    if (!ok && light_track_parse(before, size, f->nodes, &was, reason, sizeof reason)) {
        light_track_free(f);
        *f = was;
    }
    free(before);
    return ok;
}
