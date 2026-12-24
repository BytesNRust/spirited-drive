#include "game/race/roadblock.h"

#include <stdlib.h>

enum {
    ACTIVE = 4,              /* flags_51a */
    BURN_LEAST = 150,        /* five seconds ... */
    BURN_SPREAD = 901,       /* ... to thirty five */
    ALL_STANDING = 7,
    MOVING = 0x10000,        /* a car under 1 m/s knocks nothing down */
    CONE_HALF = 0x3000       /* 19 cm */
};

int roadblock_room(const RaceState *race)
{
    for (int k = 0; k < ROADBLOCKS; k++)
        if (race->pursuit.sites[k].burn == 0) return 1;
    return 0;
}

void roadblock_lay(RaceState *race, int32_t node, int32_t middle, int32_t apart)
{
    for (int k = 0; k < ROADBLOCKS; k++) {
        Roadblock *const site = &race->pursuit.sites[k];
        if (site->burn != 0) continue;
        *site = (Roadblock){ node, middle, apart, (uint16_t)(BURN_LEAST + race_random(race) % BURN_SPREAD), ALL_STANDING };
        return;
    }
}

int32_t roadblock_lateral(const Roadblock *site, int i)
{
    return site->middle + (i - 1) * site->apart;
}

int32_t roadblock_node(const Roadblock *site, RoadblockKind kind)
{
    const int32_t node = site->node - (kind == ROADBLOCK_CONE ? ROADBLOCK_CONE_NODES : ROADBLOCK_FLARE_NODES);
    return node > 0 ? node : 0;
}

static void knock(RaceState *race, Roadblock *site)
{
    const int32_t node = roadblock_node(site, ROADBLOCK_CONE);
    for (int32_t c = 0; c < RACE_CARS; c++) {
        const Car *car = race->cars[c];
        if (car == NULL || !(car->flags_51a & ACTIVE) || car->node != node || abs(car->speed) < MOVING) continue;
        for (int i = 0; i < ROADBLOCK_PIECES; i++)
            if (abs(car->road_lateral - roadblock_lateral(site, i)) < car->body_extent_a + CONE_HALF) site->standing &= (uint8_t)~(1u << i);
    }
}

void roadblock_step(RaceState *race, uint32_t held)
{
    for (int k = 0; k < ROADBLOCKS; k++) {
        Roadblock *const site = &race->pursuit.sites[k];
        if (site->burn == 0) continue;
        if (site->standing != 0) knock(race, site);
        if (!(held >> k & 1)) site->burn--;
    }
}

int roadblock_piece(const RaceState *race, const Roadblock *site, RoadblockKind kind, int i, int32_t place[3])
{
    if (site->burn == 0 || i < 0 || i >= ROADBLOCK_PIECES) return 0;
    const TriNode at = race_node(race, roadblock_node(site, kind));
    const int32_t side = roadblock_lateral(site, i) >> 8;
    place[0] = at.position.x + side * (at.z_orientation * 2 >> 8);   /* the node's vector across the road (ai_road_frame) */
    place[1] = at.position.y + side * (at.slant_b * 2 >> 8);
    place[2] = at.position.z + side * (at.x_orientation * 2 >> 8);
    return 1;
}
