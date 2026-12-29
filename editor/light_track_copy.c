/* See light_track_copy.h. */
#include "game/race/tunnel_lamps.h"
#include "game/race/track_node_light.h"
#include "game/race/track_light_file.h"
#include "light_track_copy.h"
#include "light_strip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef union {
    LightTrackBrightness b;
    LightTrackTone t;
    LightTrackLamp l;
    LightTrackRows r;
} Any;

static const char *const TIME_NAME[LT_TIMES] = { "Dawn", "Day", "Dusk", "Night" };

static int fail(char *why, size_t cap, const char *text)
{
    if (why != NULL && cap > 0) snprintf(why, cap, "%s", text);
    return 0;
}

// a copy of the file to change: replaces the file only when everything went through
static int clone(const LightTrack *f, LightTrack *out)
{
    size_t size = 0;
    char reason[LT_WHY];
    char *text = light_track_format(f, &size);
    if (text == NULL) return 0;
    const int ok = light_track_parse(text, size, f->nodes, out, reason, sizeof reason);
    free(text);
    return ok;
}

static int kind_ok(int kind) { return kind == LT_BRIGHTNESS || kind == LT_TONE || kind == LT_LAMP || kind == LT_ROWS; }

static int get_any(const LightTrack *f, int kind, int time, int i, Any *a)
{
    if (kind == LT_BRIGHTNESS) return light_track_get_brightness(f, time, i, &a->b);
    if (kind == LT_TONE) return light_track_get_tone(f, time, i, &a->t);
    if (kind == LT_ROWS) return light_track_get_rows(f, time, i, &a->r);
    return light_track_get_lamp(f, time, i, &a->l);
}

static int set_any(LightTrack *f, int kind, int time, int i, const Any *a, char *why, size_t cap)
{
    if (kind == LT_BRIGHTNESS) return light_track_set_brightness(f, time, i, &a->b, why, cap);
    if (kind == LT_TONE) return light_track_set_tone(f, time, i, &a->t, why, cap);
    if (kind == LT_ROWS) return light_track_set_rows(f, time, i, &a->r, why, cap);
    return light_track_set_lamp(f, time, i, &a->l, why, cap);
}

static unsigned lamp_mask(const LightTrackLamp *l) { return l->has_strip ? l->mask & LT_ALL_POINTS : 0; }

static int same_key(int kind, const Any *a, const Any *b)
{
    if (kind == LT_BRIGHTNESS) return a->b.from == b->b.from && a->b.to == b->b.to && a->b.mask == b->b.mask;
    if (kind == LT_TONE) return a->t.from == b->t.from && a->t.to == b->t.to && a->t.mask == b->t.mask;
    if (kind == LT_ROWS) return a->r.from == b->r.from && a->r.to == b->r.to;
    return a->l.node == b->l.node && a->l.has_strip == b->l.has_strip && lamp_mask(&a->l) == lamp_mask(&b->l);
}

static int same_value(int kind, const Any *a, const Any *b)
{
    if (kind == LT_BRIGHTNESS) return a->b.percent == b->b.percent;
    if (kind == LT_TONE) return a->t.percent == b->t.percent && strcmp(a->t.colour, b->t.colour) == 0;
    if (kind == LT_ROWS) return memcmp(a->r.value, b->r.value, sizeof a->r.value) == 0;
    return a->l.percent == b->l.percent && a->l.has_colour == b->l.has_colour && (!a->l.has_colour || strcmp(a->l.colour, b->l.colour) == 0) &&
           a->l.has_radius == b->l.has_radius && (!a->l.has_radius || a->l.radius == b->l.radius);
}

// another key that the order of the file could matter for: brightness shares nodes and points, a tone shares nodes (a node has one tone); lamps add up whatever their order
static int overlaps(int kind, const Any *a, const Any *b)
{
    if (kind == LT_BRIGHTNESS) return a->b.from <= b->b.to && b->b.from <= a->b.to && (a->b.mask & b->b.mask) != 0;
    if (kind == LT_TONE) return a->t.from <= b->t.to && b->t.from <= a->t.to;
    if (kind == LT_ROWS) return a->r.from <= b->r.to && b->r.from <= a->r.to;
    return 0;
}

/* ---- the paint of a whole time: one line a node ------------------------------------------------------------------------------------------------------------------------------------------ */

static int find_paint(const LightTrack *f, int time, unsigned node, LightTrackPaint *out)
{
    for (int i = 0; light_track_get_paint(f, time, i, out); i++)
        if (out->node == node) return 1;
    return 0;
}

static int paint_plan(const LightTrack *f, int from_time, unsigned times, LightTrackCopyPlan *plan, char *why, size_t cap)
{
    if (light_track_count(f, from_time, LT_PAINT) == 0) {
        if (why != NULL && cap > 0) snprintf(why, cap, "there is no paint at %s", TIME_NAME[from_time]);
        return 0;
    }
    memset(plan, 0, sizeof *plan);
    plan->kind = LT_PAINT, plan->from_time = from_time;
    for (int t = 0; t < LT_TIMES; t++) {
        if (t == from_time || !((times >> t) & 1u)) continue;
        LightTrackCopyTime *to = &plan->to[t];
        int missing = 0;
        LightTrackPaint mine, theirs;
        for (int i = 0; light_track_get_paint(f, from_time, i, &mine); i++) {
            if (!find_paint(f, t, mine.node, &theirs)) missing++;
            else if (memcmp(mine.value, theirs.value, sizeof mine.value) != 0) to->clash++;
        }
        to->action = to->clash > 0 ? LT_COPY_CLASH : missing > 0 ? LT_COPY_ADD : LT_COPY_SAME;
    }
    return 1;
}

// the source's lines written at `t`: all of them when replacing, else those of the nodes `t` has no line for
static int paint_to_time(LightTrack *work, int from_time, int t, int replace, char *why, size_t cap)
{
    const int n = light_track_count(work, from_time, LT_PAINT);
    LightTrackPaint *v = malloc((size_t)n * sizeof *v), theirs;
    if (v == NULL) return fail(why, cap, "out of memory");
    int count = 0;
    for (int i = 0; i < n; i++)
        if (light_track_get_paint(work, from_time, i, &v[count]) && (replace || !find_paint(work, t, v[count].node, &theirs))) count++;
    const int ok = count == 0 || light_track_set_paint(work, t, v, count, why, cap);
    free(v);
    return ok;
}

// Which Rows line of `time` counts at each node (the last one over it), -1 where none does; NULL when out of memory
static int *rows_by_node(const LightTrack *f, int time)
{
    int *line = malloc((size_t)f->nodes * sizeof *line);
    if (line == NULL) return NULL;
    for (unsigned n = 0; n < f->nodes; n++) line[n] = -1;
    LightTrackRows r;
    for (int i = 0; light_track_get_rows(f, time, i, &r); i++)
        for (unsigned n = r.from; n <= r.to && n < f->nodes; n++) line[n] = i;
    return line;
}

static int same_rows_at(const LightTrack *f, int time, int line, int other_time, int other)
{
    LightTrackRows a, b;
    return light_track_get_rows(f, time, line, &a) && light_track_get_rows(f, other_time, other, &b) && memcmp(a.value, b.value, sizeof a.value) == 0;
}

// the paint and the Rows lines of `from_time` against each time's, node by node
static int retouch_plan(const LightTrack *f, int from_time, unsigned times, LightTrackCopyPlan *plan, char *why, size_t cap)
{
    if (light_track_count(f, from_time, LT_PAINT) + light_track_count(f, from_time, LT_ROWS) == 0) {
        if (why != NULL && cap > 0) snprintf(why, cap, "there are no retouches at %s", TIME_NAME[from_time]);
        return 0;
    }
    memset(plan, 0, sizeof *plan);
    plan->kind = LT_COPY_RETOUCHES, plan->from_time = from_time;
    int *mine_at = rows_by_node(f, from_time), ok = mine_at != NULL;
    for (int t = 0; ok && t < LT_TIMES; t++) {
        if (t == from_time || !((times >> t) & 1u)) continue;
        LightTrackCopyTime *to = &plan->to[t];
        int missing = 0;
        LightTrackPaint mine, theirs;
        for (int i = 0; light_track_get_paint(f, from_time, i, &mine); i++) {
            if (!find_paint(f, t, mine.node, &theirs)) missing++;
            else if (memcmp(mine.value, theirs.value, sizeof mine.value) != 0) to->clash++;
        }
        int *their_at = rows_by_node(f, t);
        if (their_at == NULL) {
            ok = 0;
            break;
        }
        for (unsigned n = 0; n < f->nodes; n++) {
            if (mine_at[n] < 0) continue;
            if (their_at[n] < 0) missing++;
            else if (!same_rows_at(f, from_time, mine_at[n], t, their_at[n])) to->overlaps++;
        }
        free(their_at);
        to->action = to->clash > 0 || to->overlaps > 0 ? LT_COPY_CLASH : missing > 0 ? LT_COPY_ADD : LT_COPY_SAME;
    }
    free(mine_at);
    return ok ? 1 : fail(why, cap, "out of memory");
}

// The source's Rows lines written at `t` in the source's order, after `t`'s own, since a later line wins: replacing, each whole line (instead of one over the same nodes);
// else only the stretches of it where `t` has no Rows line.
static int rows_to_time(LightTrack *work, int from_time, int t, int replace, char *why, size_t cap)
{
    int *mine_at = rows_by_node(work, from_time), *their_at = rows_by_node(work, t);
    int ok = mine_at != NULL && their_at != NULL;
    if (!ok) fail(why, cap, "out of memory");
    LightTrackRows row, theirs;
    for (int i = 0; ok && light_track_get_rows(work, from_time, i, &row); i++) {
        unsigned n = row.from;
        while (ok && n <= row.to && n < work->nodes) {
            if (mine_at[n] != i || (!replace && their_at[n] >= 0)) {
                n++;
                continue;
            }
            if (replace) {
                for (int k = light_track_count(work, t, LT_ROWS) - 1; ok && k >= 0; k--)
                    if (light_track_get_rows(work, t, k, &theirs) && theirs.from == row.from && theirs.to == row.to) ok = light_track_remove(work, t, LT_ROWS, k, why, cap);
                if (ok) ok = light_track_set_rows(work, t, -1, &row, why, cap);
                break;
            }
            LightTrackRows piece = row;
            piece.from = n;
            while (n <= row.to && n < work->nodes && mine_at[n] == i && their_at[n] < 0) n++;
            piece.to = n - 1;
            ok = light_track_set_rows(work, t, -1, &piece, why, cap);
        }
    }
    free(mine_at);
    free(their_at);
    return ok;
}

int light_track_copy_plan(const LightTrack *f, int kind, int from_time, int index, unsigned times, LightTrackCopyPlan *plan, char *why, size_t cap)
{
    if (from_time < 0 || from_time >= LT_TIMES) return fail(why, cap, "no such time");
    if (kind == LT_PAINT) return paint_plan(f, from_time, times, plan, why, cap);
    if (kind == LT_COPY_RETOUCHES) return retouch_plan(f, from_time, times, plan, why, cap);
    if (!kind_ok(kind)) return fail(why, cap, "only Brightness, Tone, Lamps, rows and paint lines are copied");
    Any src;
    if (!get_any(f, kind, from_time, index, &src)) return fail(why, cap, "there is no such line");
    memset(plan, 0, sizeof *plan);
    plan->kind = kind, plan->from_time = from_time, plan->index = index;
    for (int t = 0; t < LT_TIMES; t++) {
        if (t == from_time || !((times >> t) & 1u)) continue;
        LightTrackCopyTime *to = &plan->to[t];
        to->action = LT_COPY_ADD, to->clash = -1;
        const int n = light_track_count(f, t, kind);
        for (int i = 0; i < n; i++) {
            Any other;
            if (!get_any(f, kind, t, i, &other)) continue;
            if (same_key(kind, &src, &other)) {
                to->action = same_value(kind, &src, &other) ? LT_COPY_SAME : LT_COPY_CLASH;
                to->clash = i;
                to->overlaps = 0;
                break;
            }
            to->overlaps += overlaps(kind, &src, &other);
        }
    }
    return 1;
}

int light_track_copy_apply(LightTrack *f, const LightTrackCopyPlan *plan, int replace, LightTrackCopyResult *result, char *why, size_t cap)
{
    LightTrackCopyResult done = { 0, 0, 0, 0 };
    Any src;
    memset(&src, 0, sizeof src);
    const int retouches = plan->kind == LT_COPY_RETOUCHES, paint = plan->kind == LT_PAINT || retouches;
    if (!paint && (!kind_ok(plan->kind) || !get_any(f, plan->kind, plan->from_time, plan->index, &src))) return fail(why, cap, "there is no such line");
    LightTrack work;
    char reason[LT_WHY];
    if (!clone(f, &work)) return fail(why, cap, "out of memory");
    for (int t = 0; t < LT_TIMES; t++) {
        const LightTrackCopyTime *to = &plan->to[t];
        int ok = 1;
        if (paint && (to->action == LT_COPY_ADD || to->action == LT_COPY_CLASH)) {
            const int over = replace && to->action == LT_COPY_CLASH;
            if (light_track_count(&work, plan->from_time, LT_PAINT) > 0) ok = paint_to_time(&work, plan->from_time, t, over, reason, sizeof reason);
            if (ok && retouches) ok = rows_to_time(&work, plan->from_time, t, over, reason, sizeof reason);
            if (to->action == LT_COPY_ADD) done.added += ok;
            else if (replace) done.replaced += ok;
            else done.skipped++;
        } else if (to->action == LT_COPY_ADD) ok = set_any(&work, plan->kind, t, -1, &src, reason, sizeof reason), done.added += ok;
        else if (to->action == LT_COPY_SAME) done.same++;
        else if (to->action == LT_COPY_CLASH && replace) ok = set_any(&work, plan->kind, t, to->clash, &src, reason, sizeof reason), done.replaced += ok;
        else if (to->action == LT_COPY_CLASH) done.skipped++;
        if (!ok) {
            light_track_free(&work);
            if (why != NULL && cap > 0) snprintf(why, cap, "Not copied to %s: %s", TIME_NAME[t], reason);
            return 0;
        }
    }
    light_track_free(f);
    *f = work;
    if (result != NULL) *result = done;
    return 1;
}

static void strip_words(unsigned mask, int has_strip, char *out, size_t cap)
{
    char t[48];
    if (!has_strip || (mask & LT_ALL_POINTS) == LT_ALL_POINTS || !light_strip_text(mask, t, sizeof t)) out[0] = '\0';
    else snprintf(out, cap, " %s", t);
}

int light_track_copy_key_text(const LightTrack *f, int kind, int time, int index, char *out, size_t cap)
{
    Any a;
    char strip[56];
    if (cap > 0) out[0] = '\0';
    if (kind == LT_COPY_RETOUCHES) {
        if (light_track_count(f, time, LT_PAINT) + light_track_count(f, time, LT_ROWS) == 0) return 0;
        snprintf(out, cap, "of %s", TIME_NAME[time]);
        return 1;
    }
    if (kind == LT_PAINT) {
        const int n = light_track_count(f, time, LT_PAINT);
        if (n == 0) return 0;
        snprintf(out, cap, "of %d node%s", n, n == 1 ? "" : "s");
        return 1;
    }
    if (!kind_ok(kind) || !get_any(f, kind, time, index, &a)) return 0;
    if (kind == LT_LAMP) {
        strip_words(a.l.mask, a.l.has_strip, strip, sizeof strip);
        snprintf(out, cap, "node %u%s", a.l.node, strip);
    } else if (kind == LT_ROWS) {
        snprintf(out, cap, "%u..%u", a.r.from, a.r.to);
    } else {
        const unsigned from = kind == LT_BRIGHTNESS ? a.b.from : a.t.from, to = kind == LT_BRIGHTNESS ? a.b.to : a.t.to, mask = kind == LT_BRIGHTNESS ? a.b.mask : a.t.mask;
        strip_words(mask, 1, strip, sizeof strip);
        snprintf(out, cap, "%u-%u%s", from, to, strip);
    }
    return 1;
}

int light_track_copy_value_text(const LightTrack *f, int kind, int time, int index, char *out, size_t cap)
{
    Any a;
    if (cap > 0) out[0] = '\0';
    if (!kind_ok(kind) || !get_any(f, kind, time, index, &a)) return 0;
    if (kind == LT_BRIGHTNESS) snprintf(out, cap, "%u %%", a.b.percent);
    else if (kind == LT_TONE) snprintf(out, cap, "%s %u %%", a.t.colour, a.t.percent);
    else if (kind == LT_ROWS) {
        for (int p = 0; p < LT_POINTS; p++) snprintf(out + strlen(out), cap - strlen(out), "%s%u", p > 0 ? " " : "", a.r.value[p]);
    } else {
        snprintf(out, cap, "%u %%", a.l.percent);
        if (a.l.has_colour) snprintf(out + strlen(out), cap - strlen(out), " %s", a.l.colour);
        if (a.l.has_radius) snprintf(out + strlen(out), cap - strlen(out), " radius %u", a.l.radius);
    }
    return 1;
}

int light_track_copy_key(const LightTrack *f, int kind, int time, int index, unsigned key[3])
{
    Any a;
    if (!kind_ok(kind) || !get_any(f, kind, time, index, &a)) return 0;
    if (kind == LT_BRIGHTNESS) key[0] = a.b.from, key[1] = a.b.to, key[2] = a.b.mask;
    else if (kind == LT_TONE) key[0] = a.t.from, key[1] = a.t.to, key[2] = a.t.mask;
    else if (kind == LT_ROWS) key[0] = a.r.from, key[1] = a.r.to, key[2] = 0;
    else key[0] = a.l.node, key[1] = (unsigned)a.l.has_strip, key[2] = lamp_mask(&a.l);
    return 1;
}

// ---- the Tunnels table ------------------------------------------------------------------------------------------------------------------------------------------------------------

static int look_over(const LightTrack *f, int time, unsigned from, unsigned to)
{
    const int n = light_track_count(f, time, LT_LOOK);
    for (int j = 0; j < n; j++) {
        LightTrackLook v;
        if (light_track_get_look(f, time, j, &v) && v.has_nodes && v.from == from && v.to == to) return j;
    }
    return -1;
}

int light_track_look_rows(const LightTrack *f, LightTrackLookRow *rows, int cap)
{
    int count = 0;
    const int tunnels = light_track_count(f, LT_TIME_FACTS, LT_TUNNEL);
    for (int i = 0; i < tunnels && count < cap; i++) {
        LightTrackTunnel t;
        if (!light_track_get_tunnel(f, i, &t)) continue;
        LightTrackLookRow *r = &rows[count++];
        *r = (LightTrackLookRow){ i, t.from, t.to, t.lit, { -1, -1, -1, -1 } };
        for (int time = 0; time < LT_TIMES; time++) r->look[time] = look_over(f, time, t.from, t.to);
    }
    const int facts = count;
    for (int time = 0; time < LT_TIMES; time++) {
        const int n = light_track_count(f, time, LT_LOOK);
        for (int j = 0; j < n; j++) {
            LightTrackLook v;
            if (!light_track_get_look(f, time, j, &v) || !v.has_nodes) continue;
            int at = -1;
            for (int k = 0; k < count && at < 0; k++)
                if (rows[k].from == v.from && rows[k].to == v.to) at = k;
            if (at >= 0 && at < facts) continue;   // a tunnel's own look: the row has it
            if (at < 0) {
                if (count >= cap) continue;
                at = count++;
                rows[at] = (LightTrackLookRow){ -1, v.from, v.to, 0, { -1, -1, -1, -1 } };
            }
            if (rows[at].look[time] < 0) rows[at].look[time] = j;
        }
    }
    return count;
}

void light_track_default_looks(const LightTrack *f, int look[LT_TIMES])
{
    for (int time = 0; time < LT_TIMES; time++) {
        look[time] = -1;
        const int n = light_track_count(f, time, LT_LOOK);
        for (int j = 0; j < n; j++) {
            LightTrackLook v;
            if (light_track_get_look(f, time, j, &v) && !v.has_nodes) look[time] = j;
        }
    }
}

void light_track_shown_default(const LightTrack *f, int time, LightTrackShown *out)
{
    *out = (LightTrackShown){ .light = TRACK_LIGHT_DEFAULT_LOOK, .lamps = 100.0, .reach = TUNNEL_LAMP_REACH, .walls = TRACK_NODE_LIGHT_WALL_PERCENT, .rgb = { 1.0f, 1.0f, 1.0f } };
    int row[LT_TIMES];
    light_track_default_looks(f, row);
    LightTrackLook d;
    if (row[time] < 0 || !light_track_get_look(f, time, row[time], &d)) return;
    if (d.has_light) out->light = d.light;
    if (d.has_lamps) out->lamps = d.lamps;
    if (d.has_reach) out->reach = d.reach;
    if (d.has_walls) out->walls = d.walls;
    if (d.has_colour) out->has_colour = light_track_colour_rgb(d.colour, out->rgb);
}

// the looks over [from, to] of every time, moved to [nf, nt]; 0 with `why` when one is refused
static int move_looks(LightTrack *work, const int look[LT_TIMES], unsigned nf, unsigned nt, char *why, size_t cap)
{
    for (int time = 0; time < LT_TIMES; time++) {
        LightTrackLook v;
        if (look[time] < 0 || !light_track_get_look(work, time, look[time], &v)) continue;
        v.from = nf, v.to = nt;
        if (!light_track_set_look(work, time, look[time], &v, why, cap)) return 0;
    }
    return 1;
}

int light_track_move_tunnel(LightTrack *f, int i, const LightTrackTunnel *want, char *why, size_t cap)
{
    LightTrackTunnel old;
    if (!light_track_get_tunnel(f, i, &old)) return fail(why, cap, "there is no such tunnel");
    LightTrackTunnel own = *want;
    const LightTrackTunnel *t = &own;
    if (!own.has_gradient && old.has_gradient) own.has_gradient = 1, own.gradient = old.gradient;   // the gradient is the tunnel's own: moving or changing its kind keeps it
    int look[LT_TIMES];
    for (int time = 0; time < LT_TIMES; time++) look[time] = look_over(f, time, old.from, old.to);
    LightTrack work;
    if (!clone(f, &work)) return fail(why, cap, "out of memory");
    const int moves = old.from != t->from || old.to != t->to;
    char reason[LT_WHY];
    int ok;
    // the tunnel must hold its looks: widening it goes first, narrowing it goes after the looks have moved in
    if (!moves) ok = light_track_set_tunnel(&work, i, t, reason, sizeof reason);
    else if (light_track_set_tunnel(&work, i, t, reason, sizeof reason)) ok = move_looks(&work, look, t->from, t->to, reason, sizeof reason);
    else ok = move_looks(&work, look, t->from, t->to, reason, sizeof reason) && light_track_set_tunnel(&work, i, t, reason, sizeof reason);
    if (!ok) {
        light_track_free(&work);
        return fail(why, cap, reason);
    }
    light_track_free(f);
    *f = work;
    return 1;
}

int light_track_remove_tunnel(LightTrack *f, int i, char *why, size_t cap)
{
    LightTrackTunnel old;
    if (!light_track_get_tunnel(f, i, &old)) return fail(why, cap, "there is no such tunnel");
    LightTrack work;
    if (!clone(f, &work)) return fail(why, cap, "out of memory");
    char reason[LT_WHY];
    int ok = 1;
    for (int time = 0; time < LT_TIMES && ok; time++) {
        const int j = look_over(&work, time, old.from, old.to);
        if (j >= 0) ok = light_track_remove(&work, time, LT_LOOK, j, reason, sizeof reason);
    }
    if (ok) ok = light_track_remove(&work, LT_TIME_FACTS, LT_TUNNEL, i, reason, sizeof reason);
    if (!ok) {
        light_track_free(&work);
        return fail(why, cap, reason);
    }
    light_track_free(f);
    *f = work;
    return 1;
}

int light_track_remove_looks(LightTrack *f, unsigned from, unsigned to, char *why, size_t cap)
{
    LightTrack work;
    if (!clone(f, &work)) return fail(why, cap, "out of memory");
    char reason[LT_WHY];
    int ok = 1;
    for (int time = 0; time < LT_TIMES && ok; time++) {
        const int j = look_over(&work, time, from, to);
        if (j >= 0) ok = light_track_remove(&work, time, LT_LOOK, j, reason, sizeof reason);
    }
    if (!ok) {
        light_track_free(&work);
        return fail(why, cap, reason);
    }
    light_track_free(f);
    *f = work;
    return 1;
}
