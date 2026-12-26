/* port (pedals_hud, Restomod): a small readout in the race of what the game gets from the player's controls -- the gas and the brake
 * as two bars and the steering as a wheel that turns -- so a player can see whether the controls are set up well. Drawn on a copy of
 * the composed frame, at its left edge; the race's buffers stay as they were. */
#ifndef TNFS_PEDALS_HUD_H
#define TNFS_PEDALS_HUD_H

#include "game/race/car_control.h"

#include <stdint.h>

/* The readout's place in a frame of `width` x `height`: its size follows the height (1 at 480 rows). `below` is the first row free
 * of whatever else is in that corner (the F12 stats), 0 for nothing: the readout moves down to clear it. */
void pedals_hud_rect(int width, int height, int below, int *x, int *y, int *w, int *h);

/* `frame` with the readout over it, on the module's own copy; `frame` itself when `on` is 0 or the frame is too large. */
const uint8_t *pedals_hud_compose(int on, const uint8_t *frame, int width, int height, const uint8_t palette[768],
                                  const CarInputShown *in, int below);

#endif
