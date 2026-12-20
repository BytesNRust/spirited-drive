/* The key list's edits (track_trace.h): find, set and clear a key's width and surface, and move the keys with the points. Split out of
 * track_trace.c, no behaviour change. */
#include "formats/track_trace.h"
#include "formats/track_trace_internal.h"

#include <stdlib.h>
#include <string.h>

/* ---- the key list's edits ---- */

int track_trace_key_find(const TraceKey *keys, int count, int point)
{
    for (int i = 0; i < count; ++i)
        if (keys[i].point == point) return i;
    return -1;
}

/* the index of the key on `point`, a new empty one (the list kept ascending) when there is none; -1 when out of memory */
static int key_slot(TraceKey **keys, int *count, int *cap, int point)
{
    int at = track_trace_key_find(*keys, *count, point);
    if (at < 0) {
        if (*count == *cap) {
            const int grown = *cap == 0 ? 8 : *cap * 2;
            TraceKey *more = realloc(*keys, sizeof *more * (size_t)grown);
            if (more == NULL) return -1;
            *keys = more;
            *cap = grown;
        }
        at = *count;
        while (at > 0 && (*keys)[at - 1].point > point) {
            (*keys)[at] = (*keys)[at - 1];
            --at;
        }
        memset(&(*keys)[at], 0, sizeof **keys);   // every value of a new key unset, the sides too
        (*keys)[at].point = point;
        ++*count;
    }
    return at;
}

int track_trace_key_set_width(TraceKey **keys, int *count, int *cap, int point, double metres)
{
    const int at = key_slot(keys, count, cap, point);
    if (at < 0) return 0;
    (*keys)[at].has |= TRACE_KEY_WIDTH;
    (*keys)[at].width_m = metres;
    return 1;
}

static void key_remove_at(TraceKey *keys, int *count, int at)
{
    for (int i = at; i + 1 < *count; ++i) keys[i] = keys[i + 1];
    --*count;
}

void track_trace_key_clear_width(TraceKey *keys, int *count, int point)
{
    const int at = track_trace_key_find(keys, *count, point);
    if (at < 0) return;
    keys[at].has &= ~(unsigned)TRACE_KEY_WIDTH;
    keys[at].width_m = 0;
    if (keys[at].has == 0) key_remove_at(keys, count, at);   // no other value set (the next steps' bits will say): the key is nothing
}

int track_trace_key_set_surface(TraceKey **keys, int *count, int *cap, int point, int side, TraceSurface surface)
{
    if ((side != TRACK_GEN_LEFT && side != TRACK_GEN_RIGHT) || !track_trace_surface_known(surface)) return 0;
    int at = track_trace_key_find(*keys, *count, point);
    if (at < 0 && surface == TRACE_SURFACE_INHERIT) return 1;   // inheriting where no key is: nothing to do
    if (at < 0 && (at = key_slot(keys, count, cap, point)) < 0) return 0;
    TraceKey *k = &(*keys)[at];
    *(side == TRACK_GEN_LEFT ? &k->shoulder_l_surface : &k->shoulder_r_surface) = surface;
    if (k->shoulder_l_surface == TRACE_SURFACE_INHERIT && k->shoulder_r_surface == TRACE_SURFACE_INHERIT) k->has &= ~(unsigned)TRACE_KEY_SHOULDER_SURFACE;
    else k->has |= TRACE_KEY_SHOULDER_SURFACE;
    if (k->has == 0) key_remove_at(*keys, count, at);   // it sets nothing any more
    return 1;
}

void track_trace_keys_insert_point(TraceKey *keys, int count, int index)
{
    for (int i = 0; i < count; ++i)
        if (keys[i].point >= index) ++keys[i].point;
}

void track_trace_keys_remove_point(TraceKey *keys, int *count, int index)
{
    const int at = track_trace_key_find(keys, *count, index);
    if (at >= 0) key_remove_at(keys, count, at);
    for (int i = 0; i < *count; ++i)
        if (keys[i].point > index) --keys[i].point;
}
