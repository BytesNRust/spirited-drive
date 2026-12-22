#include "game/viewer/view_sparks.h"

#include "game/race/sparks_race.h"
#include "game/sys/port_settings.h"
#include "game/viewer/sparks_draw.h"
#include "viewer/view_spray.h"

static Sparks sparks;
static int drawing;   /* this frame's rows draw them */

void view_sparks_tick(const RaceState *race)
{
    if (port_sparks()) sparks_race_tick(&sparks, race);
}

void view_sparks_frame(void)
{
    drawing = port_sparks() && shadow_race != NULL;
    if (!drawing) return;
    const SparksHost host = { object_pixels.target, object_pixels.palette, world_screen, object_pixels.target->clip_bottom };
    sparks_draw_frame(&host, &sparks, (uint32_t)shadow_race->tick);
}

void view_sparks_row(int32_t node)
{
    if (drawing) sparks_draw_row(node);
}
