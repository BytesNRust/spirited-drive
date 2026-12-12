/* port: the gear lever picture of the CD's joystick screen (FRONTEND/ART/JOYCAL.QFS, the screen itself dropped): the gate, with its title and its two
 * lines of text burnt in, and the knob that moved with the stick. The Calibrate page shows it for a gamepad. Put into another palette's colours, so
 * that it goes on over that screen without changing what is showing. */
#ifndef TNFS_LEVER_ART_H
#define TNFS_LEVER_ART_H

#include <stdint.h>

#include "game/frontend/config_bgnd.h"

enum {
    LEVER_W = 640, LEVER_H = 480, LEVER_KNOB = 101,
    LEVER_CLEAR = 255,                    /* the knob's transparent colour */
    LEVER_HOME_X = 271, LEVER_HOME_Y = 218,   /* the knob's top left with the stick at rest, as on the CD */
    LEVER_REACH_X = 94, LEVER_REACH_Y = 90    /* and how far it goes to the gate's outer slots and their ends */
};

/* the gate and the knob in `palette`'s indices (the knob's clear pixels stay LEVER_CLEAR); 0 when the CD's file is not there or not as expected */
int lever_art_load(ConfigBgndRead read, const uint8_t palette[768], uint8_t gate[LEVER_W * LEVER_H], uint8_t knob[LEVER_KNOB * LEVER_KNOB]);
/* the gate with the knob's top left at (x, y) */
void lever_art_frame(const uint8_t gate[LEVER_W * LEVER_H], const uint8_t knob[LEVER_KNOB * LEVER_KNOB], int x, int y, uint8_t frame[LEVER_W * LEVER_H]);

#endif
