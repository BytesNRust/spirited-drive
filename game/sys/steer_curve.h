/* port (the Modern preset): a stick's steering through a linearity curve, onto the car's own analog steps (analog_steer.h). The race reads the pad's x as one of 65 steps; each is reached by the least
 * push of the stick, found through the game's own reading of it (joy_pad_read, calibrated as drive_joy.c does: the whole 16 bits, the middle at 0x8000), so the step asked for is the step the car gets. */
#ifndef TNFS_STEER_CURVE_H
#define TNFS_STEER_CURVE_H

enum { STEER_LINEARITY_MIN = 100, STEER_LINEARITY_MAX = 300 };   /* the exponent in percent: 100 the stick as it is */

/* The least push of the stick, -32768..32767 from its middle (the sign the side), that makes the race's steering position pos (-32..32). 0 for the dead centre and for the positions
 * the stick cannot hold apart: 1 and -1 (the pad's x skips the high side's zero step), and 29, whose word (0x3c) the race reads as the right key. */
int steer_curve_push(int pos);

/* The push for a stick offset s (-32768..32767, after the dead zone and the end stop): its share of the travel raised to linearity / 100, the step of the car's nearest to that share of the full lock. */
int steer_curve(int s, int linearity);

#endif
