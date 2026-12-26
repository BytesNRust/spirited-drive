/* port (rival grip, Restomod): in rain and on snow the computer rivals lose grip as the player does. The exe's rivals read no grip:
 * they keep the share's square root of their target speed in bends and brake longer. Dry roads, police and traffic are the exe's.
 * A function of the race's state alone, so every machine of a link race and a replay compute the same. */
#ifndef TNFS_AI_GRIP_H
#define TNFS_AI_GRIP_H

#include "game/race/race_state.h"

enum { AI_GRIP_SNOW = 0x9400 };   /* 16.16: the rivals' share on snow, set so that they lose about the time the player does (measured on Alpine 3) */

/* The share (16.16, at most 1) of its dry grip a computer rival has where it is; 0x10000 when race->port_rival_grip is 0. */
int32_t ai_grip_share(const RaceState *race, const Car *car);
/* The share of its target speed the rival keeps: less than 1 only in bends, down to the grip share's square root in a sharp one. */
int32_t ai_grip_pace(const RaceState *race, const Car *car);

#endif
