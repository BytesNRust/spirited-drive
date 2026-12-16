/* A blend over part of the frame's XRGB pixels, after the palette (the 8-bit frame holds no alpha). `blend` mixes `n` pixels of row `y` from column `x`, in
 * place, in the frame's coordinates; called only inside the rectangle, maybe from several threads at once. */
#ifndef TNFS_GAME_PLATFORM_OVERLAY_H
#define TNFS_GAME_PLATFORM_OVERLAY_H

#include <stdint.h>

typedef struct {
    int x, y, w, h;
    void (*blend)(const void *ctx, uint32_t *px, int x, int y, int n);
    const void *ctx;
} PlatformOverlay;

#endif
