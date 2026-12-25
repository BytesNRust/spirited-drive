/* See dash_psd.h. */
#include "dash_psd.h"

#include "formats/car_kit_paths.h"
#include "formats/dash_png.h"
#include "formats/fsh.h"
#include "formats/png.h"
#include "formats/psd_mask.h"
#include "formats/wide_dash.h"
#include "psd_manifest.h"
#include "track_mask_make_psd.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { DP_W = 640, DP_H = 480, DP_PATH = 1024, DP_PNG_MAX = 4 * 1024 * 1024 };

static void paint(uint8_t *to, int r, int g, int b)
{
    to[0] = (uint8_t)r, to[1] = (uint8_t)g, to[2] = (uint8_t)b, to[3] = 255;
}

/* game/viewer's ellipse in a box, at the pixel's centre */
static int in_ellipse(int x, int y, int left, int top, int w, int h)
{
    if (w <= 0 || h <= 0) return 0;
    const long long dx = 2 * x + 1 - 2 * left - w, dy = 2 * y + 1 - 2 * top - h;
    return dx * dx * h * h + dy * dy * w * w <= (long long)w * w * h * h;
}

/* a dial as the game lights it with no mask: its face inside (bright marks lit), its rim as the dash's art */
static void paint_dial(const Fsh *bank, const char *name, uint8_t *mask)
{
    uint32_t at = 0;
    FshEntry e;
    if (fsh_find(bank, name, &at) != FSH_OK || fsh_entry(bank, at, &e) != FSH_OK) return;
    const int left = (int16_t)e.misc[2], top = (int16_t)e.misc[3], w = e.width, h = e.height;
    for (int y = top; y < top + h; y++)
        for (int x = left; x < left + w; x++) {
            if (x < 0 || y < 0 || x >= DP_W || y >= DP_H || !in_ellipse(x, y, left, top, w, h)) continue;
            uint8_t *to = mask + 4 * ((size_t)y * DP_W + (size_t)x);
            if (in_ellipse(x, y, left + w / 12, top + h / 12, w - w / 6, h - h / 6)) paint(to, 0, 255, 0);
            else paint(to, 0, 0, 255);
        }
}

/* the car's own mask into the layer, colour for colour and of any size, as the game takes it (dash_mask_parse, nearest pixel); black (unmarked) stays unpainted.
 * 1 when the PNG was read */
static int paint_png(const uint8_t *png, size_t len, uint8_t *mask)
{
    PngImage img;
    if (png == NULL || png_read(png, len, &img) != PNG_OK) return 0;
    for (size_t y = 0; y < DP_H; y++)
        for (size_t x = 0; x < DP_W; x++) {
            const size_t at = y * img.height / DP_H * img.width + x * img.width / DP_W;
            const uint8_t *c = img.indexed ? img.palette + 3 * img.pixels[at] : img.pixels + 4 * at;
            const int clear = (!img.indexed && img.pixels[4 * at + 3] < 128) || (c[0] < 64 && c[1] < 64 && c[2] < 64);
            if (!clear) paint(mask + 4 * (y * DP_W + x), c[0], c[1], c[2]);
        }
    png_free(img.pixels);
    return 1;
}

/* the mask layer of the car's screen (640 x 480, clear on entry) as it starts: `mask_png`, else the two dials' own rule. 1 when the PNG was used */
static int start_mask(const Fsh *bank, const uint8_t *mask_png, size_t mask_len, uint8_t *mask)
{
    const int used = paint_png(mask_png, mask_len, mask);
    if (!used) paint_dial(bank, "tach", mask), paint_dial(bank, "sped", mask);
    return used;
}

/* dash_psd_bytes, saying whether `mask_png` is what the mask layer holds */
static uint8_t *psd_bytes(const uint8_t *fsh, size_t fsh_len, const uint8_t *mask_png, size_t mask_len, int *used, size_t *psd_len, char *why, size_t why_cap)
{
    uint8_t *screen = malloc((size_t)DP_W * DP_H * 4), *mask = calloc((size_t)DP_W * DP_H, 4), *psd = NULL;
    ExchangeError err = { { 0 } };
    Fsh bank;
    if (screen == NULL || mask == NULL) snprintf(why, why_cap, "out of memory");
    else if (!wide_dash_screen(fsh, fsh_len, screen, &err) || fsh_open(&bank, fsh, fsh_len) != FSH_OK) snprintf(why, why_cap, "%s", err.message);
    else {
        *used = start_mask(&bank, mask_png, mask_len, mask);
        psd = track_mask_psd_layers("dash", screen, mask, DP_W, DP_H, psd_len);
        if (psd == NULL) snprintf(why, why_cap, "out of memory");
    }
    free(screen), free(mask);
    return psd;
}

uint8_t *dash_psd_bytes(const uint8_t *fsh, size_t fsh_len, const uint8_t *mask_png, size_t mask_len, size_t *psd_len, char *why, size_t why_cap)
{
    int used = 0;
    return psd_bytes(fsh, fsh_len, mask_png, mask_len, &used, psd_len, why, why_cap);
}

/* the whole file, NULL when it is not there or too big to be a mask */
static uint8_t *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    uint8_t *data = f != NULL ? malloc(DP_PNG_MAX + 1) : NULL;
    *len = data != NULL ? fread(data, 1, DP_PNG_MAX + 1, f) : 0;
    if (f != NULL) fclose(f);
    if (*len == 0 || *len > DP_PNG_MAX) free(data), data = NULL, *len = 0;
    return data;
}

/* `data` at `dest` through `tmp`, never over a file that is there; 0 leaves neither */
static int write_new(const char *tmp, const char *dest, const uint8_t *data, size_t len)
{
    FILE *f = fopen(tmp, "wb");
    int ok = f != NULL && fwrite(data, 1, len, f) == len;
    if (f != NULL && fclose(f) != 0) ok = 0;
    if (ok) ok = access(dest, F_OK) != 0 && rename(tmp, dest) == 0;
    if (!ok) unlink(tmp);
    return ok;
}

int dash_psd_create(const char *kit, const uint8_t *fsh, size_t fsh_len, const char *manifest, char *why, size_t why_cap)
{
    char src[DP_PATH], dir[DP_PATH], dest[DP_PATH + 16], tmp[DP_PATH + 16], gen[DP_PATH], png_path[DP_PATH + 16];
    snprintf(src, sizeof src, "%s/art-source", kit);
    snprintf(dir, sizeof dir, "%s/%s", kit, car_kit_path(CAR_KIT_SRC_MASKS));
    snprintf(dest, sizeof dest, "%s/dash.psd", dir);
    snprintf(tmp, sizeof tmp, "%s/.dash.psd.part", dir);
    snprintf(gen, sizeof gen, "%s/%s", kit, car_kit_path(CAR_KIT_GEN_DASH_MASKS));
    snprintf(png_path, sizeof png_path, "%s/dash_mask.png", gen);
    if (access(dest, F_OK) == 0) return snprintf(why, why_cap, "dash.psd is already in %s: Studio does not overwrite a PSD", car_kit_path(CAR_KIT_SRC_MASKS)), 0;
    size_t png_len = 0, psd_len = 0;
    uint8_t *png = slurp(png_path, &png_len);
    int had = 0;   /* one that did not go into the PSD stays as edited by hand: a conversion asks before replacing it */
    uint8_t *psd = psd_bytes(fsh, fsh_len, png, png_len, &had, &psd_len, why, why_cap);
    free(png);
    if (psd == NULL) return 0;
    const int ok = (mkdir(src, 0755) == 0 || errno == EEXIST) && (mkdir(dir, 0755) == 0 || errno == EEXIST) && write_new(tmp, dest, psd, psd_len);
    free(psd);
    if (!ok) return snprintf(why, why_cap, "dash.psd could not be written in %s: %s", car_kit_path(CAR_KIT_SRC_MASKS), strerror(errno)), 0;
    if (had) {   /* the car's mask is in the PSD now: converting the painted PSD replaces it */
        Manifest m;
        if (manifest_load(manifest, &m) && manifest_record(&m, gen, "dash_mask.png")) manifest_save(manifest, &m);
    }
    why[0] = '\0';
    return 1;
}

/* <kit>/<folder of `which`>/<stem><tail> */
static void wide_path(char *out, size_t cap, const char *kit, CarKitPath which, const char *stem, const char *tail)
{
    snprintf(out, cap, "%s/%s/%s%s", kit, car_kit_path(which), stem, tail);
}

/* the kit's picture over `canvas` (the PSD's lower layer); none, or not the size: the canvas as it was */
static void composite(const char *path, uint8_t *canvas)
{
    size_t len = 0;
    uint8_t *data = slurp(path, &len);
    PngImage img = { 0 };
    if (data != NULL && png_read(data, len, &img) == PNG_OK && !img.indexed && img.width == WIDE_DASH_W && img.height == WIDE_DASH_H)
        for (size_t i = 0; i < (size_t)WIDE_DASH_W * WIDE_DASH_H; i++) {
            const uint8_t *q = img.pixels + 4 * i;
            for (int c = 0; c < 3; c++) canvas[4 * i + c] = (uint8_t)((q[c] * q[3] + canvas[4 * i + c] * (255 - q[3])) / 255);
        }
    png_free(img.pixels);
    free(data);
}

int dash_psd_wide_create(const char *kit, const char *stem, const uint8_t *fsh, size_t fsh_len, char *why, size_t why_cap)
{
    char dest[DP_PATH], tmp[DP_PATH + 16], dir[DP_PATH], src[DP_PATH], art[DP_PATH], mask_path[DP_PATH];
    snprintf(src, sizeof src, "%s/art-source", kit);
    snprintf(dir, sizeof dir, "%s/%s", kit, car_kit_path(CAR_KIT_SRC_DASH_WIDE));
    wide_path(dest, sizeof dest, kit, CAR_KIT_SRC_DASH_WIDE, stem, ".psd");
    snprintf(tmp, sizeof tmp, "%s.part", dest);
    wide_path(art, sizeof art, kit, CAR_KIT_GEN_DASH_WIDE, stem, ".png");
    wide_path(mask_path, sizeof mask_path, kit, CAR_KIT_GEN_DASH_WIDE, stem, "_mask.png");
    if (access(dest, F_OK) == 0) return snprintf(why, why_cap, "%s.psd is already in %s: Studio does not overwrite a PSD", stem, car_kit_path(CAR_KIT_SRC_DASH_WIDE)), 0;
    const size_t n = (size_t)WIDE_DASH_W * WIDE_DASH_H;
    uint8_t *screen = malloc((size_t)DP_W * DP_H * 4), *small = calloc((size_t)DP_W * DP_H, 4), *canvas = calloc(n, 4), *mask = calloc(n, 4), *psd = NULL;
    size_t psd_len = 0, png_len = 0;
    ExchangeError err = { { 0 } };
    Fsh bank;
    if (screen == NULL || small == NULL || canvas == NULL || mask == NULL) snprintf(why, why_cap, "out of memory");
    else if (!wide_dash_screen(fsh, fsh_len, screen, &err) || fsh_open(&bank, fsh, fsh_len) != FSH_OK) snprintf(why, why_cap, "%s", err.message);
    else {
        uint8_t *png = slurp(mask_path, &png_len);
        PngImage img = { 0 };
        const int own = png != NULL && png_read(png, png_len, &img) == PNG_OK && img.width == WIDE_DASH_W && img.height == WIDE_DASH_H;
        for (size_t i = 0; own && i < n; i++) {   /* the car's own wide mask, colour for colour */
            const uint8_t *c = img.indexed ? img.palette + 3 * img.pixels[i] : img.pixels + 4 * i;
            if (c[0] >= 64 || c[1] >= 64 || c[2] >= 64) paint(mask + 4 * i, c[0], c[1], c[2]);
        }
        png_free(img.pixels);
        free(png);
        if (!own) {
            size_t small_len = 0;
            char flat[DP_PATH];
            snprintf(flat, sizeof flat, "%s/%s/dash_mask.png", kit, car_kit_path(CAR_KIT_GEN_DASH_MASKS));
            uint8_t *dash = slurp(flat, &small_len);
            start_mask(&bank, dash, small_len, small);
            free(dash);
        }
        for (size_t y = 0; y < DP_H; y++) {
            const size_t to = 4 * ((y + WIDE_DASH_Y) * WIDE_DASH_W + WIDE_DASH_X);
            memcpy(canvas + to, screen + 4 * y * DP_W, 4 * (size_t)DP_W);
            if (!own) memcpy(mask + to, small + 4 * y * DP_W, 4 * (size_t)DP_W);
        }
        composite(art, canvas);
        psd = track_mask_psd_layers("dash", canvas, mask, WIDE_DASH_W, WIDE_DASH_H, &psd_len);
        if (psd == NULL) snprintf(why, why_cap, "out of memory");
    }
    free(screen), free(small), free(canvas), free(mask);
    if (psd == NULL) return 0;
    const int ok = (mkdir(src, 0755) == 0 || errno == EEXIST) && (mkdir(dir, 0755) == 0 || errno == EEXIST) && write_new(tmp, dest, psd, psd_len);
    free(psd);
    if (!ok) return snprintf(why, why_cap, "%s.psd could not be written in %s: %s", stem, car_kit_path(CAR_KIT_SRC_DASH_WIDE), strerror(errno)), 0;
    why[0] = '\0';
    return 1;
}

int dash_psd_wide_convert(const char *kit, const char *stem, char *why, size_t why_cap)
{
    char psd[DP_PATH], out[DP_PATH], tmp[DP_PATH + 16], dir[DP_PATH], gen[DP_PATH];
    wide_path(psd, sizeof psd, kit, CAR_KIT_SRC_DASH_WIDE, stem, ".psd");
    wide_path(out, sizeof out, kit, CAR_KIT_GEN_DASH_WIDE, stem, "_mask.png");
    struct stat from, to;
    if (stat(psd, &from) != 0 || (stat(out, &to) == 0 && to.st_mtime >= from.st_mtime)) return 0;
    uint8_t *classes = NULL, *png = NULL;
    uint32_t w = 0, h = 0;
    size_t len = 0;
    char reason[200] = "";
    if (!psd_dash_mask(psd, &classes, NULL, &w, &h, reason, sizeof reason)) return snprintf(why, why_cap, "%s.psd: %s", stem, reason), -1;
    if (w != WIDE_DASH_W || h != WIDE_DASH_H) return free(classes), snprintf(why, why_cap, "%s.psd is %u x %u, not %d x %d", stem, w, h, WIDE_DASH_W, WIDE_DASH_H), -1;
    snprintf(gen, sizeof gen, "%s/art-generated", kit);
    snprintf(dir, sizeof dir, "%s/%s", kit, car_kit_path(CAR_KIT_GEN_DASH_WIDE));
    snprintf(tmp, sizeof tmp, "%s.part", out);
    int ok = dash_png_write(classes, (int)w, (int)h, &png, &len) && (mkdir(gen, 0755) == 0 || errno == EEXIST) && (mkdir(dir, 0755) == 0 || errno == EEXIST);
    free(classes);
    if (ok) unlink(out), ok = write_new(tmp, out, png, len);
    png_free(png);
    if (!ok) return snprintf(why, why_cap, "%s_mask.png could not be written in %s", stem, car_kit_path(CAR_KIT_GEN_DASH_WIDE)), -1;
    why[0] = '\0';
    return 1;
}
