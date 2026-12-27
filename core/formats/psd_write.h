/* A writer of the PSDs Studio makes (psd_read.h reads them): version 1, 8 bits, RGB, raw layers of the whole canvas. Pure. */
#ifndef TNFS_PSD_WRITE_H
#define TNFS_PSD_WRITE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *name;      /* at most 255 bytes */
    const uint8_t *rgba;   /* w x h x 4; NULL: every pixel clear (alpha 0, white) */
    int alpha;             /* 1: the layer keeps its transparency; 0: an opaque layer, its alpha ignored */
    int opacity;           /* 0..255 */
    int lock;              /* 1: locked in the paint program */
} PsdOutLayer;

/* The PSD of `count` layers (the bottom one first) on a w x h canvas, the merged picture among it: the bottom layer's colours with the ones over it
 * blended at their alpha and opacity. malloc'd; NULL when a side is not 1..8192, count is not 1..16 or memory is out. */
uint8_t *psd_write(const PsdOutLayer *layers, int count, int w, int h, size_t *len);

/* A mask to paint: a locked layer `base` of `rgba` and over it the layer "mask" at half opacity (`mask` NULL: clear). */
uint8_t *psd_write_masked(const char *base, const uint8_t *rgba, const uint8_t *mask, int w, int h, size_t *len);

#endif
