/* See light_rows.h. */
#include "light_rows.h"

#include <stdio.h>
#include <string.h>

static int fail(char *why, size_t cap, const char *text)
{
    if (why != NULL && cap > 0) snprintf(why, cap, "%s", text);
    return 0;
}

static int covers(const LightTrackRows *r, unsigned node) { return r->from <= node && node <= r->to; }

int light_rows_line(const LightTrack *f, int time, unsigned node)
{
    for (int i = light_track_count(f, time, LT_ROWS) - 1; i >= 0; i--) {
        LightTrackRows r;
        if (light_track_get_rows(f, time, i, &r) && covers(&r, node)) return i;
    }
    return -1;
}

int light_rows_set_value(LightTrack *f, int time, unsigned node, int point, unsigned value, const unsigned char *made, char *why, size_t cap)
{
    if (node >= f->nodes || point < 0 || point >= LT_POINTS || value > 255) return fail(why, cap, "the values of a rows line are 0..255, on a node of the track");
    LightTrackRows r;
    const int line = light_rows_line(f, time, node);
    const int have = line >= 0 && light_track_get_rows(f, time, line, &r);
    if (!have) {
        if (made == NULL) return fail(why, cap, "take a photo first: the row's other values are the game's");
        memcpy(r.value, made, sizeof r.value);
    }
    const int own = have && r.from == node && r.to == node;
    r.from = r.to = node;
    r.value[point] = (unsigned char)value;
    return light_track_set_rows(f, time, own ? line : -1, &r, why, cap);
}

int light_rows_revert(LightTrack *f, int time, unsigned node, char *why, size_t cap)
{
    int removed = 0;
    for (int i = light_track_count(f, time, LT_ROWS) - 1; i >= 0; i--) {
        LightTrackRows r;
        if (!light_track_get_rows(f, time, i, &r) || !covers(&r, node)) continue;
        if (!light_track_remove(f, time, LT_ROWS, i, why, cap)) return -1;
        removed++;
    }
    return removed;
}

int light_rows_read_dump(const char *path, unsigned nodes, char letter, unsigned char *out)
{
    FILE *const in = fopen(path, "rb");
    if (in == NULL) return 0;
    unsigned next = 0;
    unsigned node, v[LT_POINTS];
    int tunnel;
    char time = letter;
    if (fscanf(in, " time %c", &time) != 1) rewind(in);
    while (time == letter && next < nodes &&
           fscanf(in, " node %u %u %u %u %u %u %u %u %u %u %u %u %d", &node, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10], &tunnel) == 2 + LT_POINTS &&
           node == next) {
        for (int p = 0; p < LT_POINTS; p++) out[(size_t)next * LT_POINTS + (size_t)p] = (unsigned char)(v[p] > 255 ? 255 : v[p]);
        next++;
    }
    fclose(in);
    return nodes > 0 && next == nodes;
}
