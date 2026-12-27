/* See card_art.h. */
#include "formats/card_art.h"

#include <math.h>

enum { SAMPLES_MOST = 8 };   /* a side: a picture up to 8 times the card is averaged whole */

/* the pixel (x, y) of `src` over black, added to `sum` */
static void add(const PngImage *src, int x, int y, unsigned sum[3])
{
    const size_t at = (size_t)y * src->width + (size_t)x;
    const uint8_t *p = src->indexed ? src->palette + 3 * src->pixels[at] : src->pixels + 4 * at;
    const unsigned alpha = src->indexed ? 255u : p[3];
    for (int c = 0; c < 3; c++) sum[c] += (p[c] * alpha + 127u) / 255u;
}

static double within(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

void card_art_clamp(int src_w, int src_h, int w, int h, double zoom, double *cx, double *cy, double *step)
{
    const double sw = src_w, sh = src_h;
    *step = (sw / w < sh / h ? sw / w : sh / h) / within(zoom, 1.0, 64.0);
    const double half_x = *step * w / 2.0 / sw, half_y = *step * h / 2.0 / sh;
    *cx = within(*cx, half_x, 1.0 - half_x), *cy = within(*cy, half_y, 1.0 - half_y);
}

void card_art_fit(const PngImage *src, int w, int h, double zoom, double cx, double cy, uint8_t *out)
{
    const double sw = src->width, sh = src->height;
    double step;
    card_art_clamp((int)src->width, (int)src->height, w, h, zoom, &cx, &cy, &step);
    const double left = cx * sw - step * w / 2.0, top = cy * sh - step * h / 2.0;
    const int n = (int)within(ceil(step), 1.0, SAMPLES_MOST);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned sum[3] = { 0 };
            for (int j = 0; j < n; j++)
                for (int i = 0; i < n; i++)
                    add(src, (int)within(left + (x + (i + 0.5) / n) * step, 0.0, sw - 1.0),
                        (int)within(top + (y + (j + 0.5) / n) * step, 0.0, sh - 1.0), sum);
            uint8_t *d = out + 4 * ((size_t)y * w + x);
            for (int c = 0; c < 3; c++) d[c] = (uint8_t)((sum[c] + (unsigned)(n * n) / 2u) / (unsigned)(n * n));
            d[3] = 255;
        }
}
