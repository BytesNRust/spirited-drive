/* port (Restomod, police_car): which added car a police car looks like. Looks only: it keeps the original police car's size and
 * performance, so the race is the same. */
#ifndef TNFS_POLICE_LOOK_H
#define TNFS_POLICE_LOOK_H

#include <stdint.h>

#define POLICE_LOOK_RANDOM "random"
enum { POLICE_LOOK_MAX = 256 };   /* more added cars than the registry holds */

/* the added police car's number (car_registry.h) the police car in `slot` looks like, or -1 for the original. `choice` is the mode's
 * police_car: "" the track's, "random" one of the installed police cars by `seed` and `slot`, else an added police car's id.
 * `track` is what the race's track names (track_police_of): ids after commas, among which Default takes one of those installed and police */
int police_look_car(const char *choice, const char *track, uint32_t seed, int slot);

#endif
