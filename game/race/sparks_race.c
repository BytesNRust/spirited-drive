/* The race's cars to the sparks (race/sparks_race.h). */
#include "game/race/sparks_race.h"

#include "game/race/rain_spray.h"
#include "game/race/rally_gravel.h"

#include <stddef.h>

enum { LANDING_MARK = -1 };   /* car_vertical.c's: the tick a long jump ends */
enum { PHYSICS_DRIVING = 2 };

void sparks_race_tick(Sparks *s, const RaceState *race)
{
    const int32_t n = race->car_count < SPARKS_CARS ? race->car_count : SPARKS_CARS;
    for (int32_t i = 0; i < n; i++) {
        const Car *car = race->cars[i];
        if (car == NULL) continue;
        int32_t forward[2], wheel[2][3], right[2];
        const int32_t at[3] = { car->x, car->y, car->z };
        rain_spray_heading(car->use_matrix, car->yaw, car->matrix[6], car->matrix[8], forward);
        rain_spray_wheels(at, forward, wheel, right);
        SparksEmit e = { (int)i, (uint32_t)race->tick, car->node,
                         car->airborne_ticks == LANDING_MARK && car->off_road == 0 && race->port_rally_gravel == RALLY_GRAVEL_OFF,
                         (float)car->speed / 65536.0f, { 0 }, { 0 }, { (float)right[0] / 65536.0f, (float)right[1] / 65536.0f },
                         car->physics == PHYSICS_DRIVING && car->index >= 0 && car->index < RACE_CARS ? (int)race->port_scrape[car->index] : 0, (float)car->half_width / 131072.0f };   /* the car's half_width is the whole width, as the walls read it; only the driving tick writes the mark: a crashed or parked car keeps a stale one */
        for (int k = 0; k < 3; k++) e.at[k] = (float)at[k] / 65536.0f;
        e.at[1] = (float)wheel[0][1] / 65536.0f;   /* the road: the car's position is above it */
        e.forward[0] = -e.right[1], e.forward[1] = e.right[0];
        sparks_emit(s, &e);
    }
}
