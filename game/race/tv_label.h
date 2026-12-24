#ifndef TNFS_GAME_TV_LABEL_H
#define TNFS_GAME_TV_LABEL_H

/* port (tv_cameras): the camera button's words for the television's choices. The original's words are pictures (a
 * shape of 8-bit pixels: grain and anti-aliased ink) and it has no font for them; ours are spelled with letters cut from
 * those pictures, on the TAIL one's size, place and grain, so they read as the original's own. */

#include <stddef.h>
#include <stdint.h>

/* `words`: the panel's view words in the art's order (IN-CAR, BUMPER, TAIL, HELI, SKY, CHASE; the first is not read).
 * `text` spelled into `out`; 0, or -1 when `out` is too small, a letter is not to be had, the text does not fit or the
 * words are not laid out as expected */
int tv_label_shape(uint8_t *out, size_t size, const uint8_t *const *words, const char *text);

#endif
