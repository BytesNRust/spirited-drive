#include "game/race/race_state.h"

#include <string.h>

enum { TV_FULL = 0xc0000, TV_FADE = 0x960000, TV_SILENT = 0xc80000, GAIN_ONE = 0x10000, NEAREST = 2 };  /* 12, 150 and 200 m */

int32_t race_listener_distance(const RaceListener *l, int32_t distance, int32_t range)
{
    if (!l->tv) return distance;
    if (distance >= TV_SILENT) return range;
    int64_t gain = distance <= TV_FULL ? GAIN_ONE : (int64_t)TV_FULL * GAIN_ONE / distance;
    if (distance > TV_FADE) gain = gain * (TV_SILENT - distance) / (TV_SILENT - TV_FADE);
    const int32_t at = range - (int32_t)(gain * range / GAIN_ONE);
    return at < NEAREST ? NEAREST : at;
}

RaceListener race_listener(const RaceState *race)
{
    if (race->port_listener.on) return race->port_listener;
    RaceListener l = { .heading = race->chase.angles[1], .node = race->chase.node, .kind = race->chase.kind };
    memcpy(l.position, race->chase.position, sizeof l.position);
    return l;
}
