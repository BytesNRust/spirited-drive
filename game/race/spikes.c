#include "game/race/spikes.h"

#include "game/race/pursuit.h"
#include "game/sys/port_log.h"

#include <stdlib.h>

enum {
    ACTIVE = 4,                  /* flags_51a */
    MOVING = 0x10000,
    BOTH = SPIKES_LEFT | SPIKES_RIGHT,
    ONE_SIDE_GRIP = 192, BOTH_GRIP = 144,   /* of 256 */
    ONE_SIDE_DRAG = 16, BOTH_DRAG = 8,      /* the speed lost a second, one part in so many: 2.5 and 5 m/s2 at 40 m/s */
    DRIFT = 0x22222,             /* three degrees a second ... */
    DRIFT_FULL_SPEED = 20,       /* ... from 20 m/s */
    ONE_SIDE_SPEED = 0x260000,   /* a computer's racer: 38 m/s, 28 with both */
    BOTH_SPEED = 0x1c0000
};

void spikes_lay(RaceState *race, int32_t slot, int32_t width)
{
    if (slot < 0 || slot >= RACE_CARS || race->cars[slot] == NULL) return;  /* port guard */
    const Car *cop = race->cars[slot];
    race->pursuit.strips[slot] = (SpikeStrip){ cop->node, cop->road_lateral, width / 2, SPIKES_ARMING, 1 };
    port_log("pursuit: slot %d lays spikes at node %d\n", slot, cop->node);
}

int spikes_armed(const SpikeStrip *strip)
{
    return strip->laid && strip->arming == 0;
}

/* The sides of the car whose wheels are on the strip. */
static int sides_on(const SpikeStrip *strip, const Car *car)
{
    const int32_t off = car->road_lateral - strip->lateral;
    return (abs(off - car->body_extent_a) < strip->half ? SPIKES_LEFT : 0) | (abs(off + car->body_extent_a) < strip->half ? SPIKES_RIGHT : 0);
}

static void bite(RaceState *race, SpikeStrip *strip)
{
    for (int32_t r = 0; r <= RACE_PLAYERS; r++) {
        const Car *car = race->cars[r];
        if (car == NULL || race_is_police(race, r) || pursuit_ignores(race, r)) continue;
        if (!(car->flags_51a & ACTIVE) || car->node != strip->node || abs(car->speed) < MOVING) continue;
        const int sides = sides_on(strip, car);
        if (sides == 0) continue;
        race->pursuit.flat[r] |= (uint8_t)sides;
        race->pursuit.flat_steps[r] = SPIKES_FLAT_STEPS;
        strip->laid = 0;
        port_log("pursuit: car %d has flat tyres, sides %d\n", r, sides);
        return;
    }
}

/* Nodes between the patrol and its strip, the short way round a loop. */
static int32_t nodes_off(const RaceState *race, const Car *cop, const SpikeStrip *strip)
{
    const int32_t off = abs(cop->node - strip->node);
    return race->loop_nodes > 0 && off > race->loop_nodes / 2 ? race->loop_nodes - off : off;
}

void spikes_step(RaceState *race)
{
    for (int32_t i = 0; i < RACE_CARS; i++) {
        if (race->pursuit.flat_steps[i] != 0 && --race->pursuit.flat_steps[i] == 0) race->pursuit.flat[i] = 0;
        SpikeStrip *const strip = &race->pursuit.strips[i];
        if (!strip->laid) continue;
        if (race->cars[i] == NULL || nodes_off(race, race->cars[i], strip) >= SPIKES_AWAY_NODES) {
            strip->laid = 0;
        } else if (strip->arming != 0) {
            strip->arming--;
        } else {
            bite(race, strip);
        }
    }
}

int spikes_flat(const RaceState *race, int32_t slot)
{
    return slot >= 0 && slot < RACE_CARS ? race->pursuit.flat[slot] : 0;
}

int32_t spikes_grip(const RaceState *race, const Car *car, int32_t load)
{
    const int flat = spikes_flat(race, car->index);
    return flat == 0 ? load : load / 256 * (flat == BOTH ? BOTH_GRIP : ONE_SIDE_GRIP);
}

int32_t spikes_drag(const RaceState *race, const Car *car)
{
    const int flat = spikes_flat(race, car->index);
    return flat == 0 ? 0 : -car->local_velocity_z / (flat == BOTH ? BOTH_DRAG : ONE_SIDE_DRAG);
}

int32_t spikes_drift(const RaceState *race, const Car *car)
{
    const int flat = spikes_flat(race, car->index);
    if ((flat != SPIKES_LEFT && flat != SPIKES_RIGHT) || car->on_ground == 0) return 0;
    int32_t metres = car->local_velocity_z >> 16;
    if (metres > DRIFT_FULL_SPEED) metres = DRIFT_FULL_SPEED;
    if (metres < 0) metres = 0;
    const int32_t turn = DRIFT / DRIFT_FULL_SPEED * metres;
    return flat == SPIKES_LEFT ? -turn : turn;
}

int32_t spikes_speed(const RaceState *race, const Car *car, int32_t speed)
{
    const int flat = spikes_flat(race, car->index);
    const int32_t most = flat == BOTH ? BOTH_SPEED : ONE_SIDE_SPEED;
    return flat != 0 && speed > most ? most : speed;
}

void spikes_end(const RaceState *race, const SpikeStrip *strip, int right, int32_t place[3])
{
    const TriNode at = race_node(race, strip->node);
    const int32_t side = (strip->lateral + (right ? strip->half : -strip->half)) >> 8;
    place[0] = at.position.x + side * (at.z_orientation * 2 >> 8);   /* as roadblock_piece */
    place[1] = at.position.y + side * (at.slant_b * 2 >> 8);
    place[2] = at.position.z + side * (at.x_orientation * 2 >> 8);
}
