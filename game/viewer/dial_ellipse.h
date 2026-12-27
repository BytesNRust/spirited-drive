/* The ellipse inscribed in a dial's rectangle (a round dial's box has the dash's art in its corners), asked of any pixel of the screen. */
#ifndef TNFS_DIAL_ELLIPSE_H
#define TNFS_DIAL_ELLIPSE_H

#include <stdint.h>

/* 64 bits: far from a dial the sum passes 32, and a `long` has 32 on Windows (issue #1232) */
static inline int dial_ellipse(int x, int y, int left, int top, int w, int h)
{
    if (w <= 0 || h <= 0) return 0;
    const int64_t dx = 2 * x + 1 - 2 * left - w, dy = 2 * y + 1 - 2 * top - h;
    return dx * dx * h * h + dy * dy * w * w <= (int64_t)w * w * h * h;
}

#endif
