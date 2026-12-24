#ifndef TNFS_GAME_TV_LABEL_H
#define TNFS_GAME_TV_LABEL_H

/* port (tv_cameras): the camera button's words for the television's choices. The original's words are pictures (a
 * shape of 8-bit pixels: grain and anti-aliased ink); ours takes one's size, place, grain and ink and draws its own
 * letters, so it sits in the button as they do. */

#include <stddef.h>
#include <stdint.h>

/* `word`'s shape with `text` for its word, into `out`; 0, or -1 when `out` is too small, a letter is not drawn here or
 * the text does not fit */
int tv_label_shape(uint8_t *out, size_t size, const uint8_t *word, const char *text);

#endif
