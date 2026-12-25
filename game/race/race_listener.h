/* port: where the race's sounds are heard from. Off (the zero state) the race's own camera hears, as the original; on, the replay's television camera does
 * (drive_tv_listen), and on a television shot the loudness follows its own distance curve (race_listener_distance). */
#ifndef TNFS_RACE_LISTENER_H
#define TNFS_RACE_LISTENER_H

#include <stdint.h>

struct RaceState;

typedef struct {
    int32_t on;           /* 1: this is the listener, not the race's camera */
    int32_t tv;           /* 1: a television shot (its own distance curve); 0: an original view, the original's rules from the point it sees from */
    int32_t position[3];  /* 16.16 m */
    int32_t heading;      /* 24-bit, as the chase camera's angles[1] */
    int32_t node;
    int32_t kind;         /* as the chase camera's kind: 1 and below hears from inside the car */
    int32_t road_panned;  /* the road noise's voice was panned for a television shot: centre it again once */
} RaceListener;

/* The distance to hand to the original's loudness lines, which fall evenly from full at 0 to silence at `range`. On a television shot: the distance at which
 * those lines give the television curve's level for `distance` (full up to 12 m, then 12 / distance, fading out between 150 and 200 m); never under 2, so a
 * near car keeps its side. Otherwise `distance` itself. */
int32_t race_listener_distance(const RaceListener *l, int32_t distance, int32_t range);

/* who hears the race: its `port_listener` while that is on, else its camera */
RaceListener race_listener(const struct RaceState *race);

#endif
