/* The headless screenshots' PPM writers (track_load.h): the pixels go out in runs of CHUNK, not one fwrite each (a frame is 300 000 of them) */
#include "viewer/track_load.h"

#include <stdio.h>

enum { CHUNK = 4096 };

/* The palette the pixel's mask picks: 1 world, 2 half, 3 lit (NULL: rgb), 4 + k the k-th colour palette (past them: mask 3's) */
static const uint8_t *mask_palette(uint8_t m, const uint8_t *rgb, const uint8_t *world_rgb, const uint8_t *half_rgb, const uint8_t *lit_rgb,
                                   const uint8_t *colour_rgb, int colours)
{
    if (m >= 4 && m - 4 < colours && colour_rgb != NULL) return colour_rgb + 768 * (m - 4);
    return m == 1 ? world_rgb : m == 2 ? half_rgb : m >= 3 && lit_rgb != NULL ? lit_rgb : rgb;
}

void track_viewer_image_rgb(const ViewerImage *im, int at, int run, uint8_t *out)
{
    for (int i = 0; i < run; i++) {
        const uint8_t *pal = im->mask == NULL ? im->rgb : mask_palette(im->mask[at + i], im->rgb, im->world, im->half, im->lit, im->colours, im->colour_count);
        const uint8_t *c = pal + 3 * im->pixels[at + i];
        out[3 * i] = c[0], out[3 * i + 1] = c[1], out[3 * i + 2] = c[2];
    }
}

/* `pixels` (w x h) through each pixel's palette: `rgb` alone when `mask` is NULL */
static int write_ppm(const char *path, const uint8_t *pixels, int w, int h, const uint8_t *rgb, const uint8_t *world_rgb, const uint8_t *half_rgb,
                     const uint8_t *lit_rgb, const uint8_t *mask, const uint8_t *colour_rgb, int colours)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    int ok = fprintf(f, "P6\n%d %d\n255\n", w, h) > 0;
    uint8_t out[CHUNK * 3];
    const int n = w * h;
    const ViewerImage im = { pixels, mask, rgb, world_rgb, half_rgb, lit_rgb, colour_rgb, w, h, colours };
    for (int at = 0; ok && at < n; at += CHUNK) {
        const int run = n - at < CHUNK ? n - at : CHUNK;
        track_viewer_image_rgb(&im, at, run, out);
        ok = fwrite(out, 3, (size_t)run, f) == (size_t)run;
    }
    return fclose(f) == 0 && ok;
}

int track_viewer_write_ppm_split(const char *path, const uint8_t *pixels, int w, int h, const uint8_t *rgb, const uint8_t *world_rgb,
                                 const uint8_t *half_rgb, const uint8_t *lit_rgb, const uint8_t *mask, const uint8_t *colour_rgb, int colours)
{
    return write_ppm(path, pixels, w, h, rgb, world_rgb, half_rgb, lit_rgb, mask, colour_rgb, colours);
}

int track_viewer_write_ppm(const char *path, const uint8_t *pixels, int w, int h, const uint8_t *rgb)
{
    return write_ppm(path, pixels, w, h, rgb, NULL, NULL, NULL, NULL, NULL, 0);
}
