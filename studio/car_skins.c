/* See car_skins.h. */
#include "studio/car_skins.h"

#include "formats/car_kit_paths.h"
#include "formats/car_mask_codec.h"
#include "formats/car_piece.h"
#include "formats/kit_textures.h"
#include "formats/png.h"
#include "formats/shpi_exchange.h"
#include "studio/car_kit.h"
#include "studio/fsio.h"

#include <dirent.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const LEVEL[CAR_KIT_LEVELS] = { "near", "far" };
static const char *const SUFFIX[CAR_KIT_LEVELS] = { "", "_lo" };   /* of the far level's textures and masks, as the game reads them */
static const CarKitPath BANK[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };

/* 1 for a bank's picture; `label` gets its name without the NNNN_ order */
static int bank_picture(const char *file, char label[64])
{
    const char *dot = strrchr(file, '.');
    if (strchr(file, '/') != NULL || dot == NULL || strcmp(dot, ".png") != 0) return 0;
    const char *stem = file + (strspn(file, "0123456789") == 4 && file[4] == '_' ? 5 : 0);
    snprintf(label, 64, "%.*s", (int)(dot - stem), stem);
    return 1;
}

static const SetFile *in_skin(const FileSet *set, const char *skin, const char *file)
{
    char name[PATH_MAX];
    snprintf(name, sizeof name, "%s/%s", skin, file);
    return fileset_find(set, name);
}

/* the indexes of the PNG `f` in the bank's palette; malloc'd, `own` is the car's picture of that texture */
static uint8_t *indices_of(const SetFile *f, const SetFile *own, const uint8_t pal[768], ExchangeError *err)
{
    PngImage x, car;
    memset(&x, 0, sizeof x), memset(&car, 0, sizeof car);
    uint8_t *out = NULL, *rgba = NULL;
    if (png_read(own->data, own->size, &car) != PNG_OK || !car.indexed) exchange_fail(err, "%s: not an indexed PNG", own->name);
    else if (png_read(f->data, f->size, &x) != PNG_OK) exchange_fail(err, "skins/%s: not a readable PNG", f->name);
    else if (x.width != car.width || x.height != car.height) exchange_fail(err, "skins/%s is not the size of the texture it repaints", f->name);
    else {
        const size_t n = (size_t)x.width * x.height;
        out = malloc(n);
        if (out != NULL && x.indexed && memcmp(x.palette, pal, 768) == 0) memcpy(out, x.pixels, n);
        else if (out != NULL) {
            rgba = x.indexed ? malloc(n * 4) : NULL;
            for (size_t i = 0; rgba != NULL && i < n; ++i) {
                memcpy(rgba + 4 * i, x.palette + 3 * x.pixels[i], 3);
                rgba[4 * i + 3] = x.pixels[i] == 255 ? 0 : 255;
            }
            if (x.indexed && rgba == NULL) free(out), out = NULL;
            else (void)kit_texture_indices(x.indexed ? rgba : x.pixels, n, pal, car.pixels, out);
        }
        if (out == NULL) exchange_fail(err, "out of memory");
    }
    free(rgba), png_free(x.pixels), png_free(car.pixels);
    return out;
}

static int has_masks(const FileSet *pngs, const char *skin)
{
    const size_t n = strlen(skin);
    for (size_t i = 0; i < pngs->count; ++i) {
        const char *name = pngs->file[i].name;
        const size_t len = strlen(name);
        if (strncmp(name, skin, n) == 0 && name[n] == '/' && len > 9 && strcmp(name + len - 9, "_mask.png") == 0) return 1;
    }
    return 0;
}

/* the PSD of the bank's picture `own` in the skin, when the skin repaints it or masks it in its own way */
static int psd_of(const FileSet *pngs, const char *skin, int level, const SetFile *own, const char *label, const uint8_t pal[768],
                  const FileSet *car_masks, int own_masks, FileSet *out, ExchangeError *err)
{
    char file[80], mask_file[80], prefix[PATH_MAX];
    snprintf(file, sizeof file, "%s%s.png", label, SUFFIX[level]);
    snprintf(mask_file, sizeof mask_file, "%s%s_mask.png", label, SUFFIX[level]);
    const SetFile *png = in_skin(pngs, skin, file), *car = fileset_find(car_masks, mask_file),
                  *mask = own_masks ? in_skin(pngs, skin, mask_file) : car;
    const int masked_apart = own_masks && ((mask == NULL) != (car == NULL) ||
                                           (mask != NULL && (mask->size != car->size || memcmp(mask->data, car->data, car->size) != 0)));
    if (png == NULL && !masked_apart) return 1;
    FileSet bank, masks, textures;
    fileset_init(&bank), fileset_init(&masks), fileset_init(&textures);
    int ok = 1;
    uint32_t w = 0, h = 0;
    if (png != NULL) {
        uint8_t *indices = indices_of(png, own, pal, err), *bytes = NULL;
        size_t len = 0;
        ok = indices != NULL && png_size(own->data, own->size, &w, &h) == PNG_OK;
        if (ok && !(png_write_indexed(indices, w, h, pal, &bytes, &len) == PNG_OK && fileset_add(&bank, own->name, bytes, len)))
            exchange_fail(err, "out of memory"), ok = 0;
        png_free(bytes), free(indices);
    } else ok = fileset_add(&bank, own->name, own->data, own->size);
    ok = ok && (mask == NULL || fileset_add(&masks, mask_file, mask->data, mask->size));
    ok = ok && kit_textures_make(&textures, &bank, pal, &masks, SUFFIX[level], err);
    snprintf(prefix, sizeof prefix, "%s/%s/", skin, LEVEL[level]);
    ok = ok && fileset_move_prefixed(out, &textures, prefix);
    fileset_free(&bank), fileset_free(&masks), fileset_free(&textures);
    return ok;
}

int car_skins_psds(const FileSet *pngs, const FileSet banks[CAR_KIT_LEVELS], const FileSet *car_masks, FileSet *out, ExchangeError *err)
{
    int ok = 1;
    for (size_t i = 0; ok && i < pngs->count; ++i) {
        const char *name = pngs->file[i].name, *slash = strchr(name, '/');
        if (slash == NULL || !car_piece_skin_name_ok(name, (size_t)(slash - name))) continue;
        char skin[CAR_PIECE_SKIN_NAME_MAX + 1];
        snprintf(skin, sizeof skin, "%.*s", (int)(slash - name), name);
        int seen = 0;
        for (size_t k = 0; k < i && !seen; ++k) seen = strncmp(pngs->file[k].name, name, (size_t)(slash - name) + 1) == 0;
        if (seen) continue;
        const int own_masks = has_masks(pngs, skin);
        for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) {
            uint8_t pal[768];
            ok = shpi_flat_palette(&banks[l], pal, err);
            for (size_t t = 0; ok && t < banks[l].count; ++t) {
                char label[64];
                if (bank_picture(banks[l].file[t].name, label))
                    ok = psd_of(pngs, skin, l, &banks[l].file[t], label, pal, car_masks, own_masks, out, err);
            }
        }
    }
    return ok;
}

int car_skins_bring_over(const char *kit, ExchangeError *err)
{
    char old[PATH_MAX], kept[PATH_MAX], dir[PATH_MAX], to[PATH_MAX];
    snprintf(old, sizeof old, "%s/%s", kit, car_kit_path(CAR_KIT_SKINS));
    if (!fsio_exists(old)) return 1;
    snprintf(kept, sizeof kept, "%s.before-psd", old);
    if (fsio_exists(kept)) { exchange_fail(err, "%s: there is a skins.before-psd already: move it away", kit); return 0; }
    FileSet pngs, banks[CAR_KIT_LEVELS], masks, psds;
    fileset_init(&pngs), fileset_init(&banks[0]), fileset_init(&banks[1]), fileset_init(&masks), fileset_init(&psds);
    int ok = fsio_read_tree(old, &pngs, err);
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) {
        snprintf(dir, sizeof dir, "%s/%s", kit, car_kit_path(BANK[l]));
        ok = fsio_read_tree(dir, &banks[l], err);
    }
    snprintf(dir, sizeof dir, "%s/%s", kit, car_kit_path(CAR_KIT_GEN_CAR_MASKS));
    ok = ok && (!fsio_exists(dir) || fsio_read_tree(dir, &masks, err));
    ok = ok && car_skins_psds(&pngs, banks, &masks, &psds, err);
    snprintf(to, sizeof to, "%s/%s", kit, car_kit_path(CAR_KIT_SRC_SKINS));
    ok = ok && fsio_write_tree(to, &psds, 0, err);
    if (ok && rename(old, kept) != 0) exchange_fail(err, "cannot rename %s", old), ok = 0;
    fileset_free(&pngs), fileset_free(&banks[0]), fileset_free(&banks[1]), fileset_free(&masks), fileset_free(&psds);
    return ok;
}

/* the skin's level: the textures that have a PSD, made into `out` as the piece names them, `painted` getting their mask file names */
static int make_level(const char *kit, const char *skin, int level, const FileSet *bank, FileSet *out, FileSet *painted, ExchangeError *err)
{
    char dir[PATH_MAX], name[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/%s/%s/%s", kit, car_kit_path(CAR_KIT_SRC_SKINS), skin, LEVEL[level]);
    if (!fsio_exists(dir)) return 1;
    FileSet src, part, masks;
    fileset_init(&src), fileset_init(&part), fileset_init(&masks);
    uint8_t pal[768];
    char label[64];
    int ok = fsio_read_tree(dir, &src, err) && shpi_flat_palette(bank, pal, err);
    for (size_t i = 0; ok && i < bank->count; ++i) {
        const SetFile *f = &bank->file[i];
        const char *dot = strrchr(f->name, '.');
        if (!bank_picture(f->name, label)) continue;
        snprintf(name, sizeof name, "%.*s.psd", (int)(dot - f->name), f->name);
        if (fileset_find(&src, name) == NULL) continue;
        ok = fileset_add(&part, f->name, f->data, f->size);
        snprintf(name, sizeof name, "%s%s_mask.png", label, SUFFIX[level]);
        ok = ok && (fileset_find(painted, name) != NULL || fileset_add(painted, name, (const uint8_t *)"", 0));
    }
    if (ok && !kit_textures_convert(&part, pal, &src, SUFFIX[level], &masks, NULL, err)) {
        char why[sizeof err->message];
        memcpy(why, err->message, sizeof why);
        exchange_fail(err, "%s/%s/%s/%s", car_kit_path(CAR_KIT_SRC_SKINS), skin, LEVEL[level], why);
        ok = 0;
    }
    for (size_t i = 0; ok && i < part.count; ++i) {
        if (!bank_picture(part.file[i].name, label)) continue;
        snprintf(name, sizeof name, "%s/%s%s.png", skin, label, SUFFIX[level]);
        ok = fileset_add(out, name, part.file[i].data, part.file[i].size);
    }
    for (size_t i = 0; ok && i < masks.count; ++i) {
        snprintf(name, sizeof name, "%s/%s", skin, masks.file[i].name);
        ok = fileset_add(out, name, masks.file[i].data, masks.file[i].size);
    }
    fileset_free(&src), fileset_free(&part), fileset_free(&masks);
    return ok;
}

/* the car's masks of the textures the skin has no PSD of; a skin left with no mask at all, on a car that has some, gets one that paints nothing, so
 * the game does not fall back to the car's */
static int car_masks_into(const char *skin, const FileSet *banks, const FileSet *car_masks, const FileSet *painted, FileSet *out, ExchangeError *err)
{
    char name[PATH_MAX], file[80], label[64];
    const SetFile *any = NULL;
    uint32_t any_w = 0, any_h = 0;
    int ok = 1;
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l)
        for (size_t i = 0; ok && i < banks[l].count; ++i) {
            if (!bank_picture(banks[l].file[i].name, label)) continue;
            snprintf(file, sizeof file, "%s%s_mask.png", label, SUFFIX[l]);
            const SetFile *m = fileset_find(car_masks, file);
            if (m == NULL) continue;
            if (any == NULL && png_size(m->data, m->size, &any_w, &any_h) == PNG_OK) any = m;
            snprintf(name, sizeof name, "%s/%s", skin, file);
            if (fileset_find(painted, file) == NULL && fileset_find(out, name) == NULL) ok = fileset_add(out, name, m->data, m->size);
        }
    const size_t n = strlen(skin);
    for (size_t i = 0; i < out->count; ++i) {
        const size_t len = strlen(out->file[i].name);
        if (strncmp(out->file[i].name, skin, n) == 0 && out->file[i].name[n] == '/' && len > 9 && strcmp(out->file[i].name + len - 9, "_mask.png") == 0) return ok;
    }
    if (!ok || any == NULL) return ok;
    uint8_t *none = calloc(any_w, any_h), *bytes = NULL;
    size_t len = 0;
    snprintf(name, sizeof name, "%s/%s", skin, any->name);
    if (none == NULL || !car_mask_write_grey(none, (int)any_w, (int)any_h, &bytes, &len) || !fileset_add(out, name, bytes, len))
        exchange_fail(err, "out of memory"), ok = 0;
    free(none), png_free(bytes);
    return ok;
}

static int same_set(const FileSet *a, const FileSet *b)
{
    if (a->count != b->count) return 0;
    for (size_t i = 0; i < a->count; ++i) {
        const SetFile *f = fileset_find(b, a->file[i].name);
        if (f == NULL || f->size != a->file[i].size || memcmp(f->data, a->file[i].data, f->size) != 0) return 0;
    }
    return 1;
}

int car_skins_make(const char *kit, const FileSet banks[CAR_KIT_LEVELS], ExchangeError *err)
{
    char dir[PATH_MAX], masks_dir[PATH_MAX];
    FileSet masks, out, was;
    fileset_init(&masks), fileset_init(&out), fileset_init(&was);
    snprintf(masks_dir, sizeof masks_dir, "%s/%s", kit, car_kit_path(CAR_KIT_GEN_CAR_MASKS));
    int ok = !fsio_exists(masks_dir) || fsio_read_tree(masks_dir, &masks, err);
    char names[CAR_PIECE_SKINS_MAX][CAR_PIECE_SKIN_NAME_MAX + 1];
    const int count = car_kit_skins(kit, names, CAR_PIECE_SKINS_MAX);
    for (int s = 0; ok && s < count; ++s) {
        FileSet painted;
        fileset_init(&painted);
        for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) ok = make_level(kit, names[s], l, &banks[l], &out, &painted, err);
        ok = ok && car_masks_into(names[s], banks, &masks, &painted, &out, err);
        fileset_free(&painted);
    }
    snprintf(dir, sizeof dir, "%s/%s", kit, car_kit_path(CAR_KIT_GEN_SKINS));
    ok = ok && (!fsio_exists(dir) || fsio_read_tree(dir, &was, err));
    if (ok && !same_set(&was, &out)) {
        if (fsio_exists(dir) && !fsio_remove_tree(dir)) exchange_fail(err, "cannot empty %s", dir), ok = 0;
        ok = ok && fsio_write_tree(dir, &out, 0, err);
    }
    fileset_free(&masks), fileset_free(&out), fileset_free(&was);
    return ok;
}

void car_skins_forget(const char *kit, const char *name)
{
    char dir[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/%s/%s", kit, car_kit_path(CAR_KIT_GEN_SKINS), name);
    if (car_piece_skin_name_ok(name, strlen(name)) && fsio_exists(dir)) (void)fsio_remove_tree(dir);
}

/* the car's PSDs (and their .base.png) of one level, for a new skin; saved copies stay behind */
static int copy_level(const char *kit, int level, FileSet *out, ExchangeError *err)
{
    char dir[PATH_MAX], name[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/%s/%s", kit, car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[level]);
    if (!fsio_exists(dir)) return 1;
    FileSet src;
    fileset_init(&src);
    int ok = fsio_read_tree(dir, &src, err);
    for (size_t i = 0; ok && i < src.count; ++i) {
        const char *file = src.file[i].name, *dot = strchr(file, '.');
        if (strchr(file, '/') != NULL || dot == NULL || (strcmp(dot, ".psd") != 0 && strcmp(dot, ".base.png") != 0)) continue;
        snprintf(name, sizeof name, "%s/%s", LEVEL[level], file);
        ok = fileset_add(out, name, src.file[i].data, src.file[i].size);
    }
    fileset_free(&src);
    return ok;
}

int car_kit_skin_new(const char *kit, const char *name, ExchangeError *err)
{
    if (!car_piece_skin_name_ok(name, strlen(name))) { exchange_fail(err, "'%s' is not a skin's name: 1 to %d of a-z, 0-9 and '-'", name, CAR_PIECE_SKIN_NAME_MAX); return 0; }
    if (!car_skins_bring_over(kit, err)) return 0;
    char dir[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/%s/%s", kit, car_kit_path(CAR_KIT_SRC_SKINS), name);
    if (fsio_exists(dir)) { exchange_fail(err, "there is a skin '%s' already", name); return 0; }
    char names[CAR_PIECE_SKINS_MAX][CAR_PIECE_SKIN_NAME_MAX + 1];
    if (car_kit_skins(kit, names, CAR_PIECE_SKINS_MAX) >= CAR_PIECE_SKINS_MAX) { exchange_fail(err, "a car holds %d skins", CAR_PIECE_SKINS_MAX); return 0; }
    FileSet out;
    fileset_init(&out);
    int ok = 1;
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) ok = copy_level(kit, l, &out, err);
    if (ok && out.count == 0) exchange_fail(err, "%s: the kit has no textures", kit), ok = 0;
    ok = ok && fsio_write_tree(dir, &out, 0, err) && car_kit_apply_textures(kit, err);
    fileset_free(&out);
    return ok;
}

int car_kit_skins(const char *kit, char (*names)[CAR_PIECE_SKIN_NAME_MAX + 1], int max)
{
    char skins[PATH_MAX];
    snprintf(skins, sizeof skins, "%s/%s", kit, car_kit_path(CAR_KIT_SRC_SKINS));
    DIR *d = opendir(skins);
    if (d == NULL) return 0;
    int count = 0;
    for (const struct dirent *e; count < max && (e = readdir(d)) != NULL;) {
        if (!car_piece_skin_name_ok(e->d_name, strlen(e->d_name))) continue;
        int at = count;   /* in order: readdir's is not kept */
        while (at > 0 && strcmp(names[at - 1], e->d_name) > 0) memcpy(names[at], names[at - 1], sizeof names[0]), --at;
        snprintf(names[at], sizeof names[0], "%s", e->d_name);
        ++count;
    }
    closedir(d);
    return count;
}
