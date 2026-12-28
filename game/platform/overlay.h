/* A blend over part of the frame's XRGB pixels, after the palette (the 8-bit frame holds no alpha). `blend` mixes `n` pixels of row `y` from column `x`, in
 * place, in the frame's coordinates; called only inside the rectangle, maybe from several threads at once.
 * `row`, when set, is called instead for an overlay that filters along a whole row (its rectangle the whole frame): `px` the row's `width` pixels,
 * blended in place, and `above` the row over it as the frame has it, before any overlay (row 0: itself). `blend` is then not called. */
#ifndef TNFS_GAME_PLATFORM_OVERLAY_H
#define TNFS_GAME_PLATFORM_OVERLAY_H

#include <stdint.h>

typedef struct {
    int x, y, w, h;
    void (*blend)(const void *ctx, uint32_t *px, int x, int y, int n);
    const void *ctx;
    void (*row)(const void *ctx, uint32_t *px, const uint32_t *above, int y, int width);
} PlatformOverlay;

enum { PLATFORM_OVERLAY_ROW = 8192 };   /* the widest row `row` is called for; wider frames are left as they are */

#endif
