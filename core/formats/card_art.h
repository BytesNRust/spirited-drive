/* A player's picture made into a card: cropped to the card's shape and resampled to its size, opaque. */
#ifndef TNFS_CARD_ART_H
#define TNFS_CARD_ART_H

#include "formats/png.h"

/* a tournament card's own picture, tournaments/<id>.png: its size and the most its file may be */
enum { CARD_ART_W = 284, CARD_ART_H = 117, CARD_ART_MAX = 1 << 20 };

/* `src` (RGBA, or indexed through its own palette) into `out` (w x h x 4, RGBA, alpha 255; what is see-through is mixed over black).
 * The part taken is w:h: at `zoom` 1 the largest that fits in `src`, smaller as it grows; `cx`, `cy` (0..1 of src) its centre, moved
 * so that it stays inside. */
void card_art_clamp(int src_w, int src_h, int w, int h, double zoom, double *cx, double *cy, double *step);
/* card_art_clamp is that part alone: `cx`, `cy` moved inside, `step` the source pixels a card pixel takes */
void card_art_fit(const PngImage *src, int w, int h, double zoom, double cx, double cy, uint8_t *out);

#endif
