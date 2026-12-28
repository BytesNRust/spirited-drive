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

/* pixel `i` of the picture as XRGB, before any overlay */
static uint32_t pixel_xrgb(const ViewerImage *im, int i)
{
    const uint8_t *pal = im->mask == NULL ? im->rgb : mask_palette(im->mask[i], im->rgb, im->world, im->half, im->lit, im->colours, im->colour_count);
    const uint8_t *c = pal + 3 * im->pixels[i];
    return (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
}

static void put_rgb(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 16), p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)v; }

/* an overlay that filters along whole rows: each row of the run made whole, its part of the run kept */
static void overlay_rows(const ViewerImage *im, int at, int run, uint8_t *out)
{
    const PlatformOverlay *o = im->overlay;
    const int width = im->width;
    if (width > PLATFORM_OVERLAY_ROW) return;
    for (int y = at / width; y * width < at + run; y++) {
        uint32_t line[PLATFORM_OVERLAY_ROW], above[PLATFORM_OVERLAY_ROW];
        for (int x = 0; x < width; x++) line[x] = pixel_xrgb(im, y * width + x), above[x] = pixel_xrgb(im, (y > 0 ? y - 1 : 0) * width + x);
        o->row(o->ctx, line, above, y, width);
        for (int x = 0; x < width; x++)
            if (y * width + x >= at && y * width + x < at + run) put_rgb(out + 3 * (y * width + x - at), line[x]);
    }
}

/* the overlay over the RGB24 pixels of a run from `at`, a row's part at a time */
static void overlay_rgb(const PlatformOverlay *o, int width, int at, int run, uint8_t *out)
{
    const int left = o->x > 0 ? o->x : 0, right = o->x + o->w < width ? o->x + o->w : width;
    for (int y = at / width; y * width < at + run; y++) {
        if (y < o->y || y >= o->y + o->h) continue;
        const int first = at - y * width > left ? at - y * width : left;
        const int last = at + run - y * width < right ? at + run - y * width : right;
        for (int x = first; x < last;) {
            uint32_t span[256];
            const int n = last - x < 256 ? last - x : 256;
            uint8_t *p = out + 3 * (y * width + x - at);
            for (int i = 0; i < n; i++) span[i] = (uint32_t)p[3 * i] << 16 | (uint32_t)p[3 * i + 1] << 8 | p[3 * i + 2];
            o->blend(o->ctx, span, x, y, n);
            for (int i = 0; i < n; i++) put_rgb(p + 3 * i, span[i]);
            x += n;
        }
    }
}

void track_viewer_image_rgb(const ViewerImage *im, int at, int run, uint8_t *out)
{
    for (int i = 0; i < run; i++) put_rgb(out + 3 * i, pixel_xrgb(im, at + i));
    if (im->overlay == NULL) return;
    if (im->overlay->row != NULL) overlay_rows(im, at, run, out);
    else overlay_rgb(im->overlay, im->width, at, run, out);
}

int track_viewer_write_ppm_image(const char *path, const ViewerImage *im)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    int ok = fprintf(f, "P6\n%d %d\n255\n", im->width, im->height) > 0;
    uint8_t out[CHUNK * 3];
    const int n = im->width * im->height;
    for (int at = 0; ok && at < n; at += CHUNK) {
        const int run = n - at < CHUNK ? n - at : CHUNK;
        track_viewer_image_rgb(im, at, run, out);
        ok = fwrite(out, 3, (size_t)run, f) == (size_t)run;
    }
    return fclose(f) == 0 && ok;
}

int track_viewer_write_ppm_split(const char *path, const uint8_t *pixels, int w, int h, const uint8_t *rgb, const uint8_t *world_rgb,
                                 const uint8_t *half_rgb, const uint8_t *lit_rgb, const uint8_t *mask, const uint8_t *colour_rgb, int colours)
{
    const ViewerImage im = { .pixels = pixels, .mask = mask, .rgb = rgb, .world = world_rgb, .half = half_rgb, .lit = lit_rgb,
                             .colours = colour_rgb, .width = w, .height = h, .colour_count = colours };
    return track_viewer_write_ppm_image(path, &im);
}

int track_viewer_write_ppm(const char *path, const uint8_t *pixels, int w, int h, const uint8_t *rgb)
{
    const ViewerImage im = { .pixels = pixels, .rgb = rgb, .width = w, .height = h };
    return track_viewer_write_ppm_image(path, &im);
}
