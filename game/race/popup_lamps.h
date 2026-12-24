/* Pop-up headlights: how far up a car's lids are. They follow the headlights: up while these are on, and down a few seconds after they go off, so a short tunnel does not
 * make them bounce. Visual only: nothing in the simulation, the replay or the network reads it. */
#ifndef TNFS_GAME_RACE_POPUP_LAMPS_H
#define TNFS_GAME_RACE_POPUP_LAMPS_H

#include <stdint.h>

typedef struct {
    int32_t tick;        /* the last tick stepped */
    int32_t hold_until;  /* stay up until this tick, after the headlights went off */
    int32_t weight;      /* 0 = down .. 0x10000 = up */
    int stepped;
} Popup;

/* One step at race tick `tick`, `lit` = the car's headlights are on. A zeroed Popup starts where the headlights say (no movement on the first step), and so does one whose
 * tick goes backwards (a new race, a replay from the start). Returns the weight, for object3d_morph_part. */
int32_t popup_step(Popup *p, int lit, int32_t tick);

#endif
