/* port (BYTES-487): the sun's flare on the lens, over the generated sky's frame: a soft glow round the sun and a few faint ghosts toward the frame's
 * middle. Pure: the frame's pixels and the sky's plane, no screen. */
#ifndef TNFS_SUN_FLARE_H
#define TNFS_SUN_FLARE_H

#include <stdint.h>

/* percent (0..100) of the disc of radius `r` at (x, y) that shows the sky (the frame's `marker` pixels); what is outside `box` is hidden */
int sun_flare_seen(const uint8_t *pixels, int pitch, const int32_t box[4], int x, int y, int r, uint8_t marker);

/* percent of that disc the 2D layer drawn over the frame leaves open (its `key` pixels): the layer is `width` x `height`, one of its pixels over
 * `scale` x `scale` of the frame's; past the layer there is nothing over the sun */
int sun_flare_open(const uint8_t *layer, int width, int height, int scale, int x, int y, int r, uint8_t key);

typedef struct {
    uint8_t *pixels;            /* the frame's, in palette entries */
    int pitch;
    uint32_t *plane;            /* the sky under its marker pixels (XRGB), `stride` words a row */
    int stride;
    const int32_t *box;         /* left, top, right, bottom: nothing outside is touched */
    uint8_t marker;
    const uint8_t *palette;     /* as shown, 768 bytes */
    const uint8_t *usable;      /* 256: the entries a lit pixel may become */
} SunFlareFrame;

/* the flare of a sun of `colour` at (x, y) on a frame `height` rows high, at `percent` of its strength */
void sun_flare_draw(const SunFlareFrame *f, int x, int y, int height, const uint8_t colour[3], int percent);

#endif
