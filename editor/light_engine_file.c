/* see light_engine_file.h */
#include "light_engine_file.h"

#include "game/race/track_light_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The original tracks' tunnels whose textures are darker than the open road's: the road inside over the road outside, day art (measured by tools/tunnel_gain_table.c). A tunnel not here is at 1. */
static const struct { const char *track; unsigned from, to; double ratio; } RATIOS[] = {
    { "AL1", 1596, 1607, 0.33 },
    { "AL1", 1836, 1847, 0.33 },
    { "AL2", 724, 812, 0.74 },
    { "AL3", 616, 639, 0.25 },
    { "AL3", 1080, 1119, 0.25 },
    { "AL3", 1240, 1303, 0.25 },
    { "AL3", 1488, 1560, 0.41 },
    { "AL3", 1680, 1692, 0.53 },
    { "AL3", 1811, 1852, 0.25 },
    { "CL2", 1144, 1175, 0.90 },
    { "CL2", 1464, 1575, 0.90 },
    { "CY1", 500, 503, 0.57 },
    { "CY1", 508, 511, 0.57 },
    { "CY1", 1064, 1172, 0.70 },
    { "CY1", 1460, 1463, 0.57 },
    { "CY1", 1468, 1471, 0.57 },
    { "CY2", 336, 347, 0.61 },
    { "CY2", 364, 371, 0.63 },
    { "CY2", 592, 767, 0.71 },
    { "CY2", 988, 995, 0.63 },
    { "CY2", 1012, 1023, 0.61 },
    { "CY2", 1244, 1247, 0.58 },
    { "CY2", 1340, 1343, 0.60 },
    { "CY2", 1364, 1367, 0.60 },
    { "CY2", 1476, 1479, 0.58 },
    { "CY2", 1540, 1543, 0.61 },
    { "CY2", 1548, 1551, 0.61 },
    { "CY2", 1572, 1575, 0.61 },
    { "TR3", 76, 107, 0.31 },
    { "TR3", 328, 351, 0.31 },
    { "TR6", 199, 546, 0.22 },
    { "TR7", 1, 62, 0.48 },
    { "TR7", 571, 609, 0.86 },
    { "TR7", 1011, 1023, 0.61 },
};

/* the ratio of the table's row that shares the most nodes with the tunnel, 1 with none */
static double ratio_of(const char *track, unsigned from, unsigned to)
{
    double ratio = 1.0;
    unsigned most = 0;
    for (size_t i = 0; i < sizeof RATIOS / sizeof RATIOS[0]; i++) {
        if (strcmp(RATIOS[i].track, track) != 0 || RATIOS[i].to < from || RATIOS[i].from > to) continue;
        const unsigned shared = (to < RATIOS[i].to ? to : RATIOS[i].to) - (from > RATIOS[i].from ? from : RATIOS[i].from) + 1;
        if (shared > most) most = shared, ratio = RATIOS[i].ratio;
    }
    return ratio;
}

/* one tunnel at one time: a look over the whole tunnel carries the lowered Light and lamps; looks over parts of it are lowered too and put after it, so that they still win there. 1, or 0 with `why`. */
static int lower(LightTrack *f, int time, const LightTrackTunnel *t, double ratio, char *why, size_t cap)
{
    LightTrackLook usual = { 0 }, whole = { 0 }, part[LT_MAX_PER_TIME];
    int at = -1, parts = 0;
    LightTrackLook v;
    for (int i = 0; light_track_get_look(f, time, i, &v); i++) {
        if (!v.has_nodes) usual = v;
        else if (v.from == t->from && v.to == t->to) whole = v, at = i;
        else if (v.from >= t->from && v.to <= t->to && parts < LT_MAX_PER_TIME) part[parts++] = v;
    }
    const double light = whole.has_light ? whole.light : usual.has_light ? usual.light : TRACK_LIGHT_DEFAULT_LOOK;
    const double lamps = whole.has_lamps ? whole.lamps : usual.has_lamps ? usual.lamps : 100.0;
    whole.has_nodes = 1, whole.from = t->from, whole.to = t->to;
    if (!t->lit) whole.has_light = 1, whole.light = light * ratio;   /* a hall has no Light of its own */
    whole.has_lamps = 1, whole.lamps = lamps * ratio;
    for (int k = 0; k < parts; k++) {
        for (int i = 0; light_track_get_look(f, time, i, &v); i++) {
            if (!v.has_nodes || v.from != part[k].from || v.to != part[k].to) continue;
            if (!light_track_remove(f, time, LT_LOOK, i, why, cap)) return 0;
            if (i < at) at--;
            break;
        }
    }
    if (!light_track_set_look(f, time, at, &whole, why, cap)) return 0;
    for (int k = 0; k < parts; k++) {
        if (part[k].has_light) part[k].light *= ratio;
        if (part[k].has_lamps) part[k].lamps *= ratio;
        if (!light_track_set_look(f, time, -1, &part[k], why, cap)) return 0;
    }
    return 1;
}

int light_engine_file_convert(LightTrack *f, char *why, size_t cap)
{
    size_t size = 0;
    char *const before = light_track_format(f, &size);
    if (before == NULL) return snprintf(why, cap, "out of memory"), -1;
    int lowered = 0, ok = 1;
    LightTrackTunnel t;
    for (int i = 0; ok && light_track_get_tunnel(f, i, &t); i++) {
        const double ratio = ratio_of(f->track, t.from, t.to);
        if (ratio >= 1.0) continue;
        for (int time = 0; ok && time < LT_TIMES; time++)
            if (light_track_has_time(f, time)) ok = lower(f, time, &t, ratio, why, cap);
        lowered++;
    }
    if (!ok) {
        LightTrack again;
        char reason[LT_WHY];
        if (light_track_parse(before, size, f->nodes, &again, reason, sizeof reason)) light_track_free(f), *f = again;
    }
    free(before);
    return ok ? lowered : -1;
}

static int chosen;

void light_engine_pref_set(int engine) { chosen = engine == 1 || engine == 2 ? engine : 0; }
int light_engine_pref(void) { return chosen; }

char *light_engine_pref_env(void)
{
    static char *const ENV[] = { NULL, "TNFS_LIGHT_ENGINE=1", "TNFS_LIGHT_ENGINE=2" };
    return ENV[chosen];
}
