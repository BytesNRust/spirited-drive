/* SPDX-License-Identifier: GPL-3.0-or-later */
/* --drive's dev starts (env only): the player, the police and a rival placed at a node of the road for the captures. Split from drive_run.c. */
#include "viewer/drive_run_private.h"

#include "game/race/ai_lanes.h"
#include "game/sys/fixed_math.h"
#include "game/sys/port_log.h"

#include <math.h>
#include <stdlib.h>

/* port (dev, env only): TNFS_START_NODE=N starts the player car on the road at node N (the road's centre, heading along it, standing), to
 * capture a place the grid is far from: a tunnel, a bridge. Unset, the race starts as it always does. */
/* a car at a (fractional) node of the road, its heading the road's */
void place_car(Car *car, RaceState *race, double where)
{
    const int32_t node = (int32_t)((uint32_t)where % race->tri->ring_nodes);
    car->node = node;
    car->progress = node;
    const char *const side = getenv("TNFS_START_SIDE");   /* port (dev, env only): TNFS_START_SIDE=M puts the car M metres (negative: left) across the road from its centre line, for the captures at the road's edge */
    car->ai_target_lateral = side != NULL ? (int32_t)(strtod(side, NULL) * 65536.0) : 0;
    car->steer = 0;
    ai_snap_to_road(car, race);
    car->yaw = (int32_t)((uint32_t)fx_atan2(car->matrix[6], car->matrix[8]) << 8);   /* as car_prepare takes the heading from the matrix */
    TriNode a, b;
    const double fraction = where - floor(where);
    if (fraction > 0 && tri_node(race->tri, (uint32_t)node, &a) == TRI_OK && tri_node(race->tri, ((uint32_t)node + 1) % race->tri->ring_nodes, &b) == TRI_OK) {
        car->x += (int32_t)(fraction * ((double)b.position.x - a.position.x));
        car->y += (int32_t)(fraction * ((double)b.position.y - a.position.y));
        car->z += (int32_t)(fraction * ((double)b.position.z - a.position.z));
    }
}

/* port (dev, env only): TNFS_POLICE_NEAR=N, in a --drive of race type 1 (the open road with its police car, police mode on): the police car is put N nodes
 * behind the player (6 for "1"; a negative N: that many ahead) and its chase started the exe's own way (ai_police.c: flags_175 bit 2 and the race's chase word 004c5cd8), so the chase view shows
 * it behind and the look back, its lights going */
static void police_near(RaceState *race, double player_node)
{
    const char *v = getenv("TNFS_POLICE_NEAR");
    Car *const cop = race->cars[race_police_slot(race)];
    if (v == NULL || cop == NULL || race->unknown_4fbab8 == 0) return;
    const int behind = atoi(v) == 1 || atoi(v) == 0 ? 6 : atoi(v);   /* a negative N puts it ahead, for a picture from the chase view */
    cop->zone = race->cars[0]->zone;
    ai_respawn(cop, race, (int32_t)player_node - behind, 1, 0, 0);   /* the exe's own placement of the police car (ai_manager.c place_police_car) */
    cop->flags_51a |= 4;      /* active */
    cop->flags_175 |= 4;      /* chasing */
    cop->flags_175 &= (uint8_t)~0x20;   /* not given up */
    cop->flags_176[0] &= (uint8_t)~8;   /* not lost */
    race->unknown_4c5cd8 = 1;
    port_log("TNFS_POLICE_NEAR: the police car at node %d, %d behind the player, chasing\n", cop->node, behind);
}

/* port (dev, env only): TNFS_POLICE_NEAR's chase is started once, and the police AI drops it within a few ticks (flags_175 bit 2), which stops its lights; kept each tick the lights keep flashing for the captures */
void police_keep(RaceState *race)
{
    Car *const cop = race->cars[race_police_slot(race)];
    if (getenv("TNFS_POLICE_NEAR") == NULL || cop == NULL || race->unknown_4fbab8 == 0) return;
    cop->flags_175 |= 4;
}

/* port (dev, env only): TNFS_RIVAL_BEHIND=N, in a --drive with a rival (--racers 2 or more, or TNFS_OPPONENT): the first rival (cars[1]) is put N nodes behind the player on the road,
 * active, so its headlights light the player's car (the headlight cone's captures). Negative N: that many ahead. Unset, or no rival, nothing changes. */
static void rival_behind(RaceState *race, double player_node)
{
    const char *v = getenv("TNFS_RIVAL_BEHIND");
    Car *const rival = race->cars[1];
    if (v == NULL || rival == NULL || race->car_count < 2) return;
    ai_respawn(rival, race, (int32_t)player_node - atoi(v), 1, 0, 1);
    rival->flags_51a |= 4;   /* active */
    port_log("TNFS_RIVAL_BEHIND: the rival at node %d, %d behind the player\n", rival->node, atoi(v));
}

void start_at_node(RaceState *race)
{
    const char *at = getenv("TNFS_START_NODE");
    Car *car = race->cars[0];
    if (car == NULL || race->tri == NULL || race->tri->ring_nodes == 0) return;
    if (at == NULL && getenv("TNFS_POLICE_NEAR") != NULL) {   /* the police next to where the player already is */
        police_near(race, (double)car->node);
        return;
    }
    if (at == NULL) {
        rival_behind(race, (double)car->node);
        return;
    }
    const double where = strtod(at, NULL);   /* a fraction goes on along the road: a car between two nodes */
    place_car(car, race, where);
    const char *const turn = getenv("TNFS_START_TURN");
    if (turn != NULL && turn[0] == '1') {   /* port (dev, env only): TNFS_START_TURN=1 turns the car round (half a turn about the vertical), for the headlight cone's U-turn captures */
        for (int row = 0; row < 3; row++) car->matrix[3 * row] = -car->matrix[3 * row], car->matrix[3 * row + 2] = -car->matrix[3 * row + 2];
        car->yaw = (int32_t)((uint32_t)car->yaw + 0x800000u) & 0xffffff;
    }
    if (turn != NULL && turn[0] == '2') {   /* port (dev, env only): TNFS_START_TURN=2 turns it a quarter, across the road */
        for (int row = 0; row < 3; row++) {
            const int32_t a = car->matrix[3 * row], c = car->matrix[3 * row + 2];
            car->matrix[3 * row] = c, car->matrix[3 * row + 2] = -a;
        }
        car->yaw = (int32_t)((uint32_t)car->yaw + 0x400000u) & 0xffffff;
    }
    port_log("TNFS_START_NODE: the player car at node %d\n", car->node);
    police_near(race, where);
    rival_behind(race, where);
}
