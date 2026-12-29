/* port: window_marks.h */
#include "game/race/window_marks.h"

#include "formats/png.h"
#include "game/sys/port_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
static void make_dir(const char *path) { (void)_mkdir(path); }
#else
#include <sys/stat.h>
static void make_dir(const char *path) { (void)mkdir(path, 0755); }
#endif

static const uint8_t COLOUR[4] = { 236, 190, 96, 255 }, GREEN[4] = { 0, 255, 0, 255 };

static uint8_t *slurp(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 0 ? malloc((size_t)n) : NULL;
    if (d != NULL && fread(d, 1, (size_t)n, f) != (size_t)n) free(d), d = NULL;
    fclose(f);
    *size = d != NULL ? (size_t)n : 0;
    return d;
}

/* the picture already at `path`, as RGBA at the texture's size (nearest neighbour); transparent where there is none */
static void existing(const char *path, int width, int height, uint8_t *rgba)
{
    memset(rgba, 0, (size_t)width * (size_t)height * 4);
    size_t size = 0;
    uint8_t *file = slurp(path, &size);
    PngImage img;
    if (file == NULL) return;
    if (png_read(file, size, &img) == PNG_OK) {
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                const size_t at = ((size_t)y * img.height / (size_t)height) * img.width + (size_t)x * img.width / (size_t)width;
                uint8_t *out = rgba + 4 * ((size_t)y * (size_t)width + (size_t)x);
                if (img.indexed) memcpy(out, img.palette + 3 * img.pixels[at], 3), out[3] = 255;
                else memcpy(out, img.pixels + 4 * at, 4);
            }
        png_free(img.pixels);
    }
    free(file);
}

static int painted(const uint8_t *t) { return t[3] >= 128 && (t[0] >= 128 || t[1] >= 128 || t[2] >= 128); }

static int write_file(const char *path, const uint8_t *rgba, int width, int height)
{
    uint8_t *png = NULL;
    size_t len = 0;
    int ok = 0;
    if (png_write_rgba(rgba, (uint32_t)width, (uint32_t)height, &png, &len) == PNG_OK) {
        FILE *f = fopen(path, "wb");
        if (f != NULL) ok = fwrite(png, 1, len, f) == len, ok = fclose(f) == 0 && ok;
    }
    png_free(png);
    return ok;
}

int window_marks_write(const char *dir, const char *track, int scenery, const uint8_t *before, const uint8_t *after, int width, int height)
{
    const size_t n = (size_t)width * (size_t)height;
    uint8_t *mask = malloc(n * 4), *colour = malloc(n * 4);
    char path[800], colour_path[800], folder[760];
    snprintf(folder, sizeof folder, "%s/%s", dir, track);
    make_dir(dir);
    make_dir(folder);
    snprintf(path, sizeof path, "%s/scenery_%02d.png", folder, scenery);
    snprintf(colour_path, sizeof colour_path, "%s/scenery_%02d_color.png", folder, scenery);
    int ok = mask != NULL && colour != NULL;
    size_t marked = 0, kept = 0;
    if (ok) {
        existing(path, width, height, mask);
        existing(colour_path, width, height, colour);
        for (size_t i = 0; i < n; i++) {
            if (before[i] == after[i]) continue;
            if (painted(mask + 4 * i) && memcmp(mask + 4 * i, GREEN, 4) != 0) {
                memset(colour + 4 * i, 0, 4);
                kept++;
                continue;
            }
            memcpy(mask + 4 * i, GREEN, 4);
            memcpy(colour + 4 * i, COLOUR, 4);
            marked++;
        }
        ok = marked == 0 || (write_file(path, mask, width, height) && write_file(colour_path, colour, width, height));
        port_log("window_marks: %s: %zu texels lit, %zu already painted and left as they were%s\n", path, marked, kept, ok ? "" : ": NOT WRITTEN");
    }
    free(mask), free(colour);
    return ok;
}
