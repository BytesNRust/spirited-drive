#include "game/viewer/view_roadblock.h"

#include "game/race/roadblock.h"
#include "game/race/spikes.h"
#include "game/viewer/roadblock_draw.h"
#include "viewer/view_spray.h"

enum { BLINK_SHIFT = 3 };   /* a strip not yet biting: a quarter of a second shown, a quarter not */

static int drawing;   /* this frame's rows draw them */

void view_roadblock_frame(void)
{
    drawing = 0;
    if (shadow_race == NULL || shadow_race->cops <= 1) return;
    for (int k = 0; k < ROADBLOCKS; k++) drawing |= shadow_race->pursuit.sites[k].burn != 0;
    for (int k = 0; k < RACE_CARS; k++) drawing |= shadow_race->pursuit.strips[k].laid;
    if (!drawing) return;
    const RoadblockHost host = { object_pixels.target, object_pixels.palette, world_screen };
    roadblock_draw_frame(&host);
}

void view_roadblock_row(int32_t node)
{
    if (!drawing) return;
    for (int k = 0; k < RACE_CARS; k++) {
        const SpikeStrip *const strip = &shadow_race->pursuit.strips[k];
        if (!strip->laid || strip->node != node || (strip->arming >> BLINK_SHIFT & 1)) continue;
        int32_t left[3], right[3];
        spikes_end(shadow_race, strip, 0, left);
        spikes_end(shadow_race, strip, 1, right);
        roadblock_draw_spikes(left, right);
    }
    for (int k = 0; k < ROADBLOCKS; k++) {
        const Roadblock *const site = &shadow_race->pursuit.sites[k];
        int32_t place[3];
        for (int i = 0; i < ROADBLOCK_PIECES; i++) {
            if (roadblock_node(site, ROADBLOCK_CONE) == node && roadblock_piece(shadow_race, site, ROADBLOCK_CONE, i, place)) roadblock_draw_cone(place, site->standing >> i & 1);
            if (roadblock_node(site, ROADBLOCK_FLARE) == node && roadblock_piece(shadow_race, site, ROADBLOCK_FLARE, i, place)) roadblock_draw_flare(place, (uint32_t)(shadow_race->tick + 4 * i));
        }
    }
}
