/* See dash_psd.h. */
#include "dash_psd.h"

#include "formats/car_kit_paths.h"
#include "formats/fsh.h"
#include "formats/png.h"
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

/* dash_psd_bytes, saying whether `mask_png` is what the mask layer holds */
static uint8_t *psd_bytes(const uint8_t *fsh, size_t fsh_len, const uint8_t *mask_png, size_t mask_len, int *used, size_t *psd_len, char *why, size_t why_cap)
{
    uint8_t *screen = malloc((size_t)DP_W * DP_H * 4), *mask = calloc((size_t)DP_W * DP_H, 4), *psd = NULL;
    ExchangeError err = { { 0 } };
    Fsh bank;
    if (screen == NULL || mask == NULL) snprintf(why, why_cap, "out of memory");
    else if (!wide_dash_screen(fsh, fsh_len, screen, &err) || fsh_open(&bank, fsh, fsh_len) != FSH_OK) snprintf(why, why_cap, "%s", err.message);
    else {
        *used = paint_png(mask_png, mask_len, mask);
        if (!*used) paint_dial(&bank, "tach", mask), paint_dial(&bank, "sped", mask);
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
    int ok = (mkdir(src, 0755) == 0 || errno == EEXIST) && (mkdir(dir, 0755) == 0 || errno == EEXIST);
    FILE *f = ok ? fopen(tmp, "wb") : NULL;
    ok = f != NULL && fwrite(psd, 1, psd_len, f) == psd_len;
    if (f != NULL && fclose(f) != 0) ok = 0;
    free(psd);
    if (ok) ok = access(dest, F_OK) != 0 && rename(tmp, dest) == 0;
    if (!ok) return snprintf(why, why_cap, "dash.psd could not be written in %s: %s", car_kit_path(CAR_KIT_SRC_MASKS), strerror(errno)), unlink(tmp), 0;
    if (had) {   /* the car's mask is in the PSD now: converting the painted PSD replaces it */
        Manifest m;
        if (manifest_load(manifest, &m) && manifest_record(&m, gen, "dash_mask.png")) manifest_save(manifest, &m);
    }
    why[0] = '\0';
    return 1;
}
