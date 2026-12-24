/* port (Restomod, police_car): which added car a police car looks like. Looks only: it keeps the original police car's size and
 * performance, so the race is the same. */
#ifndef TNFS_POLICE_LOOK_H
#define TNFS_POLICE_LOOK_H

#include <stdint.h>

#define POLICE_LOOK_RANDOM "random"
enum { POLICE_LOOK_MAX = 256 };   /* more added cars than the registry holds */

/* the added police car's number (car_registry.h) the police car in `slot` looks like, or -1 for the original. `choice` is the mode's
 * police_car: "" the track's (no track names one yet: the original), "random" one of the installed police cars by `seed` and `slot`,
 * else an added police car's id */
int police_look_car(const char *choice, uint32_t seed, int slot);

#endif
