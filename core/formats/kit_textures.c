/* See kit_textures.h. */
#include "formats/kit_textures.h"

#include "formats/car_mask_codec.h"
#include "formats/car_texture.h"
#include "formats/png.h"
#include "formats/psd_mask.h"
#include "formats/psd_read.h"
#include "formats/psd_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TRANSPARENT = 255, ALPHA_OPAQUE = 128, MASK_OPACITY = 128, MAX_GROUPS = 64 };

static int holds(const uint8_t pal[768], int index, const uint8_t *px) { return memcmp(pal + 3 * index, px, 3) == 0; }

static uint8_t index_of(const uint8_t *px, const uint8_t pal[768], int base, size_t *moved)
{
    if (px[3] < ALPHA_OPAQUE) return TRANSPARENT;
    if (base >= 0 && base != TRANSPARENT && holds(pal, base, px)) return (uint8_t)base;
    for (int i = 0; i < TRANSPARENT; ++i)
        if (holds(pal, i, px)) return (uint8_t)i;
    if (moved != NULL) ++*moved;
    return car_texture_nearest(pal, px[0], px[1], px[2]);
}

size_t kit_texture_indices(const uint8_t *rgba, size_t n, const uint8_t pal[768], const uint8_t *base, uint8_t *indices)
{
    size_t moved = 0;
    for (size_t k = 0; k < n; ++k) indices[k] = index_of(rgba + 4 * k, pal, base != NULL ? base[k] : -1, &moved);
    return moved;
}

int kit_texture_needs_base(const uint8_t *indices, size_t n, const uint8_t pal[768])
{
    for (size_t k = 0; k < n; ++k) {
        if (indices[k] == TRANSPARENT) continue;
        const uint8_t px[4] = { pal[3 * indices[k]], pal[3 * indices[k] + 1], pal[3 * indices[k] + 2], 255 };
        if (index_of(px, pal, -1, NULL) != indices[k]) return 1;
    }
    return 0;
}

uint8_t *kit_texture_psd(const uint8_t *indices, uint32_t w, uint32_t h, const uint8_t pal[768], int mask_layer, const uint8_t *classes, size_t *len)
{
    if (w < 1 || h < 1 || w > 8192 || h > 8192) return NULL;
    const size_t n = (size_t)w * h;
    uint8_t *texture = malloc(n * 4), *mask = mask_layer && classes != NULL ? malloc(n * 4) : NULL, *out = NULL;
    if (texture != NULL && (!mask_layer || classes == NULL || mask != NULL)) {
        for (size_t k = 0; k < n; ++k) {
            memcpy(texture + 4 * k, pal + 3 * indices[k], 3);
            texture[4 * k + 3] = indices[k] == TRANSPARENT ? 0 : 255;
            if (mask != NULL) car_mask_class_colour(classes[k], mask + 4 * k);
        }
        const PsdOutLayer layers[2] = { { "texture", texture, 1, 255, 0 }, { "mask", mask, 1, MASK_OPACITY, 0 } };
        out = psd_write(layers, mask_layer ? 2 : 1, (int)w, (int)h, len);
    }
    free(texture), free(mask);
    return out;
}

/* 0 with `why` when a layer would be silently lost: paint showing outside `texture` and `mask`, or a layer mask on one of those */
static int nothing_ignored(const PsdFile *psd, const PsdLayer *texture, const PsdLayer *mask, const PsdLayer *colour, char *why, size_t cap)
{
    int hidden[MAX_GROUPS] = { 0 }, depth = 0;   /* top-down: a folder opens its group, its divider closes it */
    for (int i = psd->count - 1; i >= 0; --i) {
        const PsdLayer *l = &psd->layers[i];
        if (l->kind == PSD_LAYER_OPEN_FOLDER || l->kind == PSD_LAYER_CLOSED_FOLDER) {
            if (depth + 1 < MAX_GROUPS) ++depth, hidden[depth] = hidden[depth - 1] || l->hidden;
        } else if (l->kind == PSD_LAYER_DIVIDER) {
            if (depth > 0) --depth;
        } else if (l == texture || l == mask) {
            if (l->masked) return snprintf(why, cap, "\"%.40s\" has a layer mask: apply it, the mask is not read", l->name), 0;
        } else if (l != colour && !l->hidden && !hidden[depth] && l->right > l->left && l->bottom > l->top) {
            return snprintf(why, cap, "the layer \"%.40s\" would be ignored: merge it into \"texture\" or hide it", l->name), 0;
        }
    }
    return 1;
}

/* the layer over the canvas, clear where it has no pixels */
static uint8_t *on_canvas(const PsdFile *psd, const PsdLayer *l)
{
    uint8_t *out = calloc((size_t)psd->width * psd->height, 4);
    if (out == NULL || l->rgba == NULL) return out;
    const size_t stride = (size_t)(l->right - l->left) * 4;
    for (int y = l->top; y < l->bottom; ++y)
        for (int x = l->left; x < l->right; ++x)
            if (x >= 0 && y >= 0 && (uint32_t)x < psd->width && (uint32_t)y < psd->height)
                memcpy(out + 4 * ((size_t)y * psd->width + (size_t)x), l->rgba + (size_t)(y - l->top) * stride + (size_t)(x - l->left) * 4, 4);
    return out;
}

static int painted(const PsdLayer *l)
{
    const size_t n = l != NULL && l->rgba != NULL ? (size_t)(l->right - l->left) * (size_t)(l->bottom - l->top) : 0;
    for (size_t k = 0; k < n; ++k)
        if (l->rgba[4 * k + 3] != 0) return 1;
    return 0;
}

/* `track`: a "color" (or "colour") layer, a track mask's night colour (psd_mask.h), is let be */
static int read_psd(const uint8_t *bytes, size_t len, uint32_t w, uint32_t h, int track, KitPsd *out, char *why, size_t why_cap)
{
    static const char *const WANT[] = { "texture", "mask", "color", "colour" };
    memset(out, 0, sizeof *out);
    PsdFile psd;
    if (!psd_parse(bytes, len, WANT, 2, &psd, why, why_cap)) return 0;
    const PsdLayer *texture = psd_find_layer(&psd, &WANT[0], 1), *mask = psd_find_layer(&psd, &WANT[1], 1), *colour = track ? psd_find_layer(&psd, &WANT[2], 2) : NULL;
    int ok = 0;
    if (psd.width != w || psd.height != h)
        snprintf(why, why_cap, "the PSD is %ux%u and the texture %ux%u: resize it in Studio", (unsigned)psd.width, (unsigned)psd.height, (unsigned)w, (unsigned)h);
    else if (texture == NULL)
        snprintf(why, why_cap, "no layer named \"texture\"");
    else if (nothing_ignored(&psd, texture, mask, colour, why, why_cap)) {
        ok = (out->rgba = on_canvas(&psd, texture)) != NULL;
        if (!ok) snprintf(why, why_cap, "out of memory");
    }
    const int has_mask = ok && painted(mask);
    psd_free(&psd);
    uint32_t mw, mh;
    if (has_mask && !psd_car_mask_bytes(bytes, len, &out->mask, &mw, &mh, why, why_cap)) ok = 0;
    if (!ok) kit_psd_free(out);
    return ok;
}

int kit_psd_read(const uint8_t *bytes, size_t len, uint32_t w, uint32_t h, KitPsd *out, char *why, size_t why_cap)
{
    return read_psd(bytes, len, w, h, 0, out, why, why_cap);
}

int kit_psd_read_track(const uint8_t *bytes, size_t len, uint32_t w, uint32_t h, KitPsd *out, char *why, size_t why_cap)
{
    return read_psd(bytes, len, w, h, 1, out, why, why_cap);
}

void kit_psd_free(KitPsd *psd)
{
    free(psd->rgba), free(psd->mask);
    memset(psd, 0, sizeof *psd);
}

/* the indexes of NAME.base.png, or NULL with *bad 0 when there is none */
static uint8_t *base_of(const FileSet *src, const char *stem, uint32_t w, uint32_t h, int *bad)
{
    char name[300];
    snprintf(name, sizeof name, "%s.base.png", stem);
    const SetFile *f = fileset_find(src, name);
    *bad = 0;
    if (f == NULL) return NULL;
    PngImage img;
    *bad = 1;
    if (png_read(f->data, f->size, &img) != PNG_OK) return NULL;
    uint8_t *out = img.indexed && img.width == w && img.height == h ? malloc((size_t)w * h) : NULL;
    if (out != NULL) memcpy(out, img.pixels, (size_t)w * h), *bad = 0;
    png_free(img.pixels);
    return out;
}

/* the game's name of a texture: its bank file's without the NNNN_ (0002_frnt is frnt) */
static const char *label_of(const char *stem)
{
    return strlen(stem) > 5 && strspn(stem, "0123456789") == 4 && stem[4] == '_' ? stem + 5 : stem;
}

/* 1 for a texture a mask is painted on: not the shadow, the wheels and tyres, or the bank's other entries */
static int takes_mask(const char *label)
{
    static const char *const NOT[] = { "shad", "circ", "whls" };
    static const char *const NOT_STARTING[] = { "_", "tir", "tyr", "rty" };
    for (size_t i = 0; i < sizeof NOT / sizeof NOT[0]; ++i)
        if (strcmp(label, NOT[i]) == 0) return 0;
    for (size_t i = 0; i < sizeof NOT_STARTING / sizeof NOT_STARTING[0]; ++i)
        if (strncmp(label, NOT_STARTING[i], strlen(NOT_STARTING[i])) == 0) return 0;
    return 1;
}

static int convert_one(SetFile *png, const uint8_t pal[768], const FileSet *src, const SetFile *psd, const char *stem, const char *mask_suffix,
                       FileSet *masks, uint32_t *moved, ExchangeError *err)
{
    uint32_t w = 0, h = 0;
    if (png_size(png->data, png->size, &w, &h) != PNG_OK) { exchange_fail(err, "%s: not a PNG", png->name); return 0; }
    KitPsd read;
    char why[128] = "";
    if (!kit_psd_read(psd->data, psd->size, w, h, &read, why, sizeof why)) { exchange_fail(err, "%s: %s", psd->name, why); return 0; }
    int bad = 0;
    uint8_t *base = base_of(src, stem, w, h, &bad);
    uint8_t *indices = bad ? NULL : malloc((size_t)w * h), *bytes = NULL, *mask = NULL;
    size_t len = 0, mask_len = 0;
    int ok = indices != NULL;
    if (ok) {
        const size_t nearest = kit_texture_indices(read.rgba, (size_t)w * h, pal, base, indices);
        if (moved != NULL) *moved += (uint32_t)nearest;
        ok = png_write_indexed(indices, w, h, pal, &bytes, &len) == PNG_OK;
    }
    if (ok && read.mask != NULL) {
        char name[300];
        snprintf(name, sizeof name, "%s%s_mask.png", label_of(stem), mask_suffix);
        /* two textures of one name share the mask file: the first one's */
        ok = fileset_find(masks, name) != NULL || (car_mask_write_grey(read.mask, (int)w, (int)h, &mask, &mask_len) && fileset_add(masks, name, mask, mask_len));
    }
    if (ok) free(png->data), png->data = bytes, png->size = len;
    else free(bytes), exchange_fail(err, bad ? "%s: its .base.png is not an indexed PNG of its size" : "%s: cannot be converted", psd->name);
    png_free(mask);
    free(base), free(indices);
    kit_psd_free(&read);
    return ok;
}

int kit_textures_convert(FileSet *bank, const uint8_t pal[768], const FileSet *src, const char *mask_suffix, FileSet *masks, uint32_t *moved,
                         ExchangeError *err)
{
    for (size_t i = 0; i < src->count; ++i) {
        const char *name = src->file[i].name, *dot = strchr(name, '.');
        if (dot == NULL || strcmp(dot, ".psd") != 0 || (size_t)(dot - name) > 250) continue;
        char stem[256], png_name[264];
        snprintf(stem, sizeof stem, "%.*s", (int)(dot - name), name);
        snprintf(png_name, sizeof png_name, "%s.png", stem);
        SetFile *png = (SetFile *)fileset_find(bank, png_name);
        if (png == NULL) { exchange_fail(err, "%s: the bank has no texture %s", name, stem); return 0; }
        if (!convert_one(png, pal, src, &src->file[i], stem, mask_suffix, masks, moved, err)) return 0;
    }
    return 1;
}

/* NAME.psd (and NAME.base.png) of the bank's bitmap `png` */
static int make_one(FileSet *textures, const SetFile *png, const PngImage *img, const uint8_t pal[768], const FileSet *masks, const char *stem,
                    const char *mask_suffix, ExchangeError *err)
{
    char name[300];
    snprintf(name, sizeof name, "%s%s_mask.png", label_of(stem), mask_suffix);
    const SetFile *m = fileset_find(masks, name);
    const int mask_layer = m != NULL || takes_mask(label_of(stem));   /* a mask there is is never dropped */
    const size_t n = (size_t)img->width * img->height;
    uint8_t *classes = m != NULL ? malloc(n) : NULL, *psd = NULL;
    size_t len = 0;
    if (m != NULL && (classes == NULL || !car_mask_parse(m->data, m->size, (int)img->width, (int)img->height, classes))) {
        free(classes);
        exchange_fail(err, "%s: not a mask that reads", m->name);
        return 0;
    }
    psd = kit_texture_psd(img->pixels, img->width, img->height, pal, mask_layer, classes, &len);
    free(classes);
    snprintf(name, sizeof name, "%s.psd", stem);
    int ok = psd != NULL && fileset_add(textures, name, psd, len);
    free(psd);
    if (ok && kit_texture_needs_base(img->pixels, n, pal)) {
        snprintf(name, sizeof name, "%s.base.png", stem);
        ok = fileset_add(textures, name, png->data, png->size);
    }
    if (!ok) exchange_fail(err, "%s: cannot make its PSD", png->name);
    return ok;
}

int kit_textures_make(FileSet *textures, const FileSet *bank, const uint8_t pal[768], const FileSet *masks, const char *mask_suffix, ExchangeError *err)
{
    for (size_t i = 0; i < bank->count; ++i) {
        const char *name = bank->file[i].name, *dot = strchr(name, '.');
        if (dot == NULL || strcmp(dot, ".png") != 0 || (size_t)(dot - name) > 250) continue;
        char stem[256];
        snprintf(stem, sizeof stem, "%.*s", (int)(dot - name), name);
        PngImage img;
        if (png_read(bank->file[i].data, bank->file[i].size, &img) != PNG_OK) { exchange_fail(err, "%s: not a PNG", name); return 0; }
        const int ok = img.indexed ? make_one(textures, &bank->file[i], &img, pal, masks, stem, mask_suffix, err)
                                   : (exchange_fail(err, "%s: not an indexed PNG", name), 0);
        png_free(img.pixels);
        if (!ok) return 0;
    }
    return 1;
}
