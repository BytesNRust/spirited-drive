#include "track_undo.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A Trace is copied field by field below, its three arrays made again: a field added to it must be copied and compared here too (the points
 * and keys themselves are copied and compared byte for byte, so what is added to TracePoint or TraceKey needs nothing here). */
#if UINTPTR_MAX == 0xffffffffffffffffu
typedef char trace_fields_check[sizeof(Trace) == 64 ? 1 : -1];   /* points, count, width, keys, key_count, key_cap, closed, scenery, scenery_count: a new field fails here */
#endif

static void snap_free(TrackSnap *s)
{
    free(s->trace.points), free(s->trace.keys), free(s->trace.scenery);
    memset(s, 0, sizeof *s);
}

/* `to` made a copy of `project` and `trace` (its arrays its own, the keys' room just what they need); 0 when memory is out, `to` emptied */
static int snap_take(TrackSnap *to, const Project *project, const Trace *trace)
{
    snap_free(to);
    to->project = *project;
    to->trace.count = trace->count;
    to->trace.width = trace->width;
    to->trace.closed = trace->closed;
    to->trace.key_count = to->trace.key_cap = trace->key_count;
    to->trace.scenery_count = trace->scenery_count;
    const size_t scenery = sizeof *trace->scenery * (size_t)(trace->scenery_count > 0 ? trace->scenery_count : 0);
    const size_t points = sizeof *trace->points * (size_t)(trace->count > 0 ? trace->count : 0);
    const size_t keys = sizeof *trace->keys * (size_t)(trace->key_count > 0 ? trace->key_count : 0);
    to->trace.points = points > 0 ? malloc(points) : NULL;
    to->trace.keys = keys > 0 ? malloc(keys) : NULL;
    to->trace.scenery = scenery > 0 ? malloc(scenery) : NULL;
    if ((points > 0 && to->trace.points == NULL) || (keys > 0 && to->trace.keys == NULL) || (scenery > 0 && to->trace.scenery == NULL)) {
        snap_free(to);
        return 0;
    }
    if (points > 0) memcpy(to->trace.points, trace->points, points);
    if (keys > 0) memcpy(to->trace.keys, trace->keys, keys);
    if (scenery > 0) memcpy(to->trace.scenery, trace->scenery, scenery);
    return 1;
}

static int project_same(const Project *a, const Project *b)
{
    return strcmp(a->id, b->id) == 0 && strcmp(a->name, b->name) == 0 && strcmp(a->author, b->author) == 0 && strcmp(a->stem, b->stem) == 0
           && strcmp(a->licence, b->licence) == 0 && strcmp(a->description, b->description) == 0 && strcmp(a->art, b->art) == 0 && strcmp(a->edge, b->edge) == 0
           && strcmp(a->road, b->road) == 0 && strcmp(a->traits_from, b->traits_from) == 0 && strcmp(a->times, b->times) == 0 && strcmp(a->length, b->length) == 0
           && strcmp(a->laps, b->laps) == 0 && strcmp(a->traffic, b->traffic) == 0 && strcmp(a->police, b->police) == 0 && strcmp(a->ground, b->ground) == 0
           && strcmp(a->sound_gravel, b->sound_gravel) == 0 && strcmp(a->sound_water, b->sound_water) == 0 && strcmp(a->rally_dust, b->rally_dust) == 0 && strcmp(a->police_car, b->police_car) == 0
           && strcmp(a->start, b->start) == 0 && strcmp(a->run_off, b->run_off) == 0 && strcmp(a->splits, b->splits) == 0
           && strcmp(a->models_removed, b->models_removed) == 0;
}

static int item_same(const TrackSceneryItem *a, const TrackSceneryItem *b)
{
    return a->node == b->node && a->picture == b->picture && a->side_m == b->side_m && a->height_m == b->height_m && a->turn_deg == b->turn_deg;
}

static int snap_is(const TrackSnap *s, const Project *project, const Trace *trace)
{
    const Trace *t = &s->trace;
    if (!project_same(&s->project, project) || t->count != trace->count || t->key_count != trace->key_count || t->scenery_count != trace->scenery_count) return 0;
    for (int i = 0; i < t->scenery_count; ++i)   /* by field: an item has padding */
        if (!item_same(&t->scenery[i], &trace->scenery[i])) return 0;
    if (memcmp(&t->width, &trace->width, sizeof t->width) != 0 || t->closed != trace->closed) return 0;
    if (t->count > 0 && memcmp(t->points, trace->points, sizeof *t->points * (size_t)t->count) != 0) return 0;
    return t->key_count == 0 || memcmp(t->keys, trace->keys, sizeof *t->keys * (size_t)t->key_count) == 0;
}

/* `project` and `trace` set to `s` (the trace's arrays made again); 0 when memory is out, nothing changed */
static int snap_put(const TrackSnap *s, Project *project, Trace *trace)
{
    TrackSnap copy = { 0 };
    if (!snap_take(&copy, &s->project, &s->trace)) return 0;
    free(trace->points), free(trace->keys), free(trace->scenery);
    *project = copy.project;
    *trace = copy.trace;
    return 1;
}

int track_undo_open(TrackUndo *u, const Project *project, const Trace *trace)
{
    memset(u, 0, sizeof *u);
    u->undo = calloc(TRACK_UNDO_MAX, sizeof *u->undo);
    u->redo = calloc(TRACK_UNDO_MAX, sizeof *u->redo);
    if (u->undo == NULL || u->redo == NULL || !snap_take(&u->now, project, trace) || !snap_take(&u->saved, project, trace)) {
        track_undo_free(u);
        return 0;
    }
    u->open = 1;
    return 1;
}

void track_undo_free(TrackUndo *u)
{
    for (int i = 0; i < u->undo_count; i++) snap_free(&u->undo[i]);
    for (int i = 0; i < u->redo_count; i++) snap_free(&u->redo[i]);
    free(u->undo), free(u->redo);
    snap_free(&u->now), snap_free(&u->saved);
    memset(u, 0, sizeof *u);
}

static void redo_clear(TrackUndo *u)
{
    for (int i = 0; i < u->redo_count; i++) snap_free(&u->redo[i]);
    u->redo_count = 0;
}

/* `s` moved onto the top of `stack` (the oldest falls off a full one); `s` is left empty */
static void push(TrackSnap *stack, int *count, TrackSnap *s)
{
    if (*count == TRACK_UNDO_MAX) {
        snap_free(&stack[0]);
        memmove(&stack[0], &stack[1], sizeof *stack * (TRACK_UNDO_MAX - 1));
        memset(&stack[TRACK_UNDO_MAX - 1], 0, sizeof *stack);
        --*count;
    }
    stack[(*count)++] = *s;
    memset(s, 0, sizeof *s);
}

int track_undo_commit(TrackUndo *u, const Project *project, const Trace *trace)
{
    if (!u->open || snap_is(&u->now, project, trace)) return 0;
    TrackSnap next = { 0 };
    if (!snap_take(&next, project, trace)) return 0;
    push(u->undo, &u->undo_count, &u->now);
    u->now = next;
    redo_clear(u);
    return 1;
}

/* the top of `from` becomes the project, the state now goes on `to` */
static int step(TrackUndo *u, TrackSnap *from, int *from_count, TrackSnap *to, int *to_count, Project *project, Trace *trace)
{
    if (*from_count == 0 || !snap_put(&from[*from_count - 1], project, trace)) return 0;
    push(to, to_count, &u->now);
    u->now = from[--*from_count];
    memset(&from[*from_count], 0, sizeof *from);
    return 1;
}

int track_undo_undo(TrackUndo *u, Project *project, Trace *trace)
{
    if (!u->open) return 0;
    track_undo_commit(u, project, trace);   /* a change not yet taken is what this takes back */
    return step(u, u->undo, &u->undo_count, u->redo, &u->redo_count, project, trace);
}

int track_undo_redo(TrackUndo *u, Project *project, Trace *trace)
{
    if (!u->open || !snap_is(&u->now, project, trace)) return 0;   /* a change not yet taken: it is the newest, nothing to redo over it */
    return step(u, u->redo, &u->redo_count, u->undo, &u->undo_count, project, trace);
}

int track_undo_can_undo(const TrackUndo *u, const Project *project, const Trace *trace)
{
    return u->open && (u->undo_count > 0 || !snap_is(&u->now, project, trace));
}

int track_undo_can_redo(const TrackUndo *u)
{
    return u->open && u->redo_count > 0;
}

int track_undo_saved(TrackUndo *u, const Project *project, const Trace *trace)
{
    return u->open && snap_take(&u->saved, project, trace);
}

int track_undo_modified(const TrackUndo *u, const Project *project, const Trace *trace)
{
    return u->open && !snap_is(&u->saved, project, trace);
}

static int scenery_same(const Trace *a, const Trace *b)
{
    for (int i = 0; i < a->scenery_count; ++i)
        if (!item_same(&a->scenery[i], &b->scenery[i])) return 0;
    return 1;
}

/* what changed from the project (bp, bt) to the project (ap, at), in the user's words */
static void describe(const Project *bp, const Trace *bt, const Project *ap, const Trace *at, char *out, size_t cap)
{
    if (bt->closed != at->closed) {
        snprintf(out, cap, "%s the road", at->closed ? "Close" : "Open");
    } else if (bt->count != at->count) {   /* points added or removed: the first place the two differ is the one (or the first of them) */
        const int more = at->count > bt->count, n = more ? at->count - bt->count : bt->count - at->count, low = more ? bt->count : at->count;
        int at_i = 0;
        while (at_i < low && memcmp(&bt->points[at_i], &at->points[at_i], sizeof *bt->points) == 0) at_i++;
        if (n == 1) snprintf(out, cap, "%s point %d", more ? "Add" : "Remove", at_i);
        else snprintf(out, cap, "%s %d points", more ? "Add" : "Remove", n);
        return;
    }
    if (bt->closed != at->closed) return;
    int changed = 0, first = -1, heights_only = 1;
    for (int i = 0; i < bt->count; i++) {
        if (memcmp(&bt->points[i], &at->points[i], sizeof *bt->points) == 0) continue;
        if (first < 0) first = i;
        changed++;
        if (bt->points[i].x != at->points[i].x || bt->points[i].z != at->points[i].z) heights_only = 0;
    }
    if (changed == 1) snprintf(out, cap, "%s point %d", heights_only ? "Change height of" : "Move", first);
    else if (changed > 1) snprintf(out, cap, "%s %d points", heights_only ? "Change heights of" : "Move", changed);
    else if (memcmp(&bt->width, &at->width, sizeof bt->width) != 0) snprintf(out, cap, "Change road width");
    else if (bt->key_count != at->key_count || (bt->key_count > 0 && memcmp(bt->keys, at->keys, sizeof *bt->keys * (size_t)bt->key_count) != 0)) {
        /* the keys that differ: those past the common ones when their number changed (set or put back to inherit), else the ones with other bytes */
        int key_at = -1, keys_changed = 0;
        if (bt->key_count != at->key_count) {
            const Trace *more = at->key_count > bt->key_count ? at : bt, *less = more == at ? bt : at;
            int i = 0;
            while (i < less->key_count && memcmp(&more->keys[i], &less->keys[i], sizeof *more->keys) == 0) i++;
            key_at = more->keys[i].point, keys_changed = more->key_count - less->key_count;
        } else {
            for (int i = 0; i < bt->key_count; i++)
                if (memcmp(&bt->keys[i], &at->keys[i], sizeof *bt->keys) != 0 && keys_changed++ == 0) key_at = bt->keys[i].point;
        }
        if (keys_changed == 1) snprintf(out, cap, "Change road profile at point %d", key_at);
        else snprintf(out, cap, "Change road profile at %d points", keys_changed);
    } else if (bt->scenery_count != at->scenery_count) {
        const int n = at->scenery_count - bt->scenery_count;
        if (n == 1 || n == -1) snprintf(out, cap, "%s an object", n > 0 ? "Add" : "Remove");
        else snprintf(out, cap, "%s %d objects", n > 0 ? "Add" : "Remove", n > 0 ? n : -n);
    } else if (!scenery_same(bt, at)) snprintf(out, cap, "Change an object");
    else if (strcmp(bp->name, ap->name) != 0) snprintf(out, cap, "Rename the project");
    else if (strcmp(bp->edge, ap->edge) != 0) snprintf(out, cap, "Change the off-road ground");
    else if (strcmp(bp->models_removed, ap->models_removed) != 0) snprintf(out, cap, "%s a 3D model", project_models_removed(ap) > project_models_removed(bp) ? "Take out" : "Bring back");
    else snprintf(out, cap, "Change project settings");
}

void track_undo_label(const TrackUndo *u, const Project *project, const Trace *trace, int redo, char *out, size_t cap)
{
    if (cap > 0) out[0] = '\0';
    if (!u->open || cap == 0) return;
    const int held = snap_is(&u->now, project, trace);   /* a change not yet taken is what an undo takes back, to the step last taken */
    if (redo) {
        if (u->redo_count > 0 && held) describe(&u->now.project, &u->now.trace, &u->redo[u->redo_count - 1].project, &u->redo[u->redo_count - 1].trace, out, cap);
    } else if (!held) {
        describe(&u->now.project, &u->now.trace, project, trace, out, cap);
    } else if (u->undo_count > 0) {
        describe(&u->undo[u->undo_count - 1].project, &u->undo[u->undo_count - 1].trace, project, trace, out, cap);
    }
}
