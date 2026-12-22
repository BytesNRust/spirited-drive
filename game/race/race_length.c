#include "game/race/race_length.h"

#include "game/race/track_traits.h"

#include <math.h>

enum {
    CD_NODE_DM = 0x30,     /* 0041f044, record +0x1c8: the exe's decimetres a node */
    DM_A_UNIT = 8          /* 10 dm / 1.25 */
};

static int32_t mean_spacing(const Tri *tri)
{
    double sum = 0;
    uint32_t taken = 0;
    for (uint32_t i = 0; i + 1 < tri->node_count; i++) {
        TriNode a, b;
        if (tri_node(tri, i, &a) != TRI_OK || tri_node(tri, i + 1, &b) != TRI_OK) continue;
        const double dx = (double)b.position.x - a.position.x, dy = (double)b.position.y - a.position.y, dz = (double)b.position.z - a.position.z;
        sum += sqrt(dx * dx + dy * dy + dz * dz);
        taken++;
    }
    const double mean = taken != 0 ? sum / taken : 0;
    return mean < INT32_MAX ? (int32_t)(mean + 0.5) : 0;   /* a broken file's: the CD's */
}

void race_length_set(RaceState *race, const Tri *tri)
{
    race->port_node_spacing = race->track >= TRACK_PICK_ADDED_FIRST && tri != NULL ? mean_spacing(tri) : 0;
}

int64_t race_length_dm(const RaceState *race, int32_t nodes)
{
    if (race->port_node_spacing == 0) return (int64_t)nodes * CD_NODE_DM;
    return (int64_t)nodes * race->port_node_spacing * DM_A_UNIT / 0x10000;
}
