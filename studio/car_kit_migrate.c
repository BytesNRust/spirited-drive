#include "studio/car_kit_migrate.h"

#include "formats/car_kit_paths.h"
#include "formats/car_mask_codec.h"
#include "formats/kit_textures.h"
#include "formats/png.h"
#include "formats/psd_mask.h"
#include "formats/shpi_exchange.h"
#include "studio/car_card.h"
#include "studio/car_kit.h"
#include "studio/dash_piece.h"
#include "studio/dash_psd.h"
#include "studio/fsio.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const LEVEL[2] = { "near", "far" };
static const char *const SUFFIX[2] = { "", "_lo" };
static const char OLD_ART[] = "../../model/";

static int starts(const char *s, const char *prefix) { return strncmp(s, prefix, strlen(prefix)) == 0; }

static int ends(const char *s, const char *suffix)
{
    const size_t n = strlen(s), m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

/* the name `old` has in the new layout, in `out` */
static void new_name(const char *old, char *out, size_t cap)
{
    for (int l = 0; l < 2; ++l) {
        char bank[64];
        snprintf(bank, sizeof bank, "model/%s/bank/", LEVEL[l]);
        if (starts(old, bank)) { snprintf(out, cap, "art-generated/%s", old); return; }
    }
    const char *mesh = "art-source/mesh/";
    if (starts(old, mesh) && ends(old, ".png")) { snprintf(out, cap, "art-generated/mesh-preview/%s", old + strlen(mesh)); return; }
    snprintf(out, cap, "%s", old);
}

/* a mesh's MTL with its pictures named where they are now: the banks under art-generated, the preview PNGs out of the mesh folder */
static uint8_t *rewrite_mtl(const uint8_t *data, size_t size, size_t *out_size)
{
    size_t lines = 1;
    for (size_t i = 0; i < size; ++i) lines += data[i] == '\n';
    uint8_t *out = malloc(size + lines * 48 + 1);
    if (out == NULL) return NULL;
    size_t n = 0;
    for (size_t at = 0; at < size;) {
        const uint8_t *nl = memchr(data + at, '\n', size - at);
        const size_t len = nl != NULL ? (size_t)(nl - data) - at + 1 : size - at;
        const char *line = (const char *)data + at;
        size_t text = len;
        while (text > 0 && (line[text - 1] == '\n' || line[text - 1] == '\r')) --text;
        size_t name = text;
        while (name > 0 && line[name - 1] != ' ' && line[name - 1] != '\t') --name;
        const char *insert = NULL;
        size_t drop = 0;
        if (len > 4 && strncmp(line, "map_", 4) == 0 && name > 0) {
            const size_t file = text - name;
            if (file > strlen(OLD_ART) && strncmp(line + name, OLD_ART, strlen(OLD_ART)) == 0) insert = "../../art-generated/model/", drop = strlen(OLD_ART);
            else if (file > 4 && memchr(line + name, '/', file) == NULL && strncmp(line + text - 4, ".png", 4) == 0) insert = "../../art-generated/mesh-preview/";
        }
        if (insert != NULL) {
            memcpy(out + n, line, name), n += name;
            memcpy(out + n, insert, strlen(insert)), n += strlen(insert);
            memcpy(out + n, line + name + drop, len - name - drop), n += len - name - drop;
        } else {
            memcpy(out + n, line, len), n += len;
        }
        at += len;
    }
    *out_size = n;
    return out;
}

/* the kit copied to `tmp` in the new layout, without what a build left */
static int copy_kit(const char *kit, const char *tmp, ExchangeError *err)
{
    FileSet was, now;
    fileset_init(&was), fileset_init(&now);
    int ok = fsio_read_tree(kit, &was, err);
    for (size_t i = 0; ok && i < was.count; ++i) {
        const SetFile *f = &was.file[i];
        if (starts(f->name, "build/")) continue;
        char name[PATH_MAX];
        new_name(f->name, name, sizeof name);
        if (starts(f->name, "art-source/mesh/") && ends(f->name, ".mtl")) {
            size_t size = 0;
            uint8_t *data = rewrite_mtl(f->data, f->size, &size);
            ok = data != NULL && fileset_add_owned(&now, name, data, size);
            if (!ok) free(data);
        } else {
            ok = fileset_add(&now, name, f->data, f->size);
        }
        if (!ok) exchange_fail(err, "cannot copy %s", f->name);
    }
    ok = ok && fsio_write_tree(tmp, &now, 0, err);
    fileset_free(&was), fileset_free(&now);
    return ok;
}

/* 1 when both hold the same indexes */
static int same_indexes(const SetFile *a, const SetFile *b)
{
    PngImage x, y;
    memset(&x, 0, sizeof x), memset(&y, 0, sizeof y);
    const int same = png_read(a->data, a->size, &x) == PNG_OK && png_read(b->data, b->size, &y) == PNG_OK && x.indexed && y.indexed && x.width == y.width &&
                     x.height == y.height && memcmp(x.pixels, y.pixels, (size_t)x.width * x.height) == 0;
    png_free(x.pixels), png_free(y.pixels);
    return same;
}

/* the bank's PNGs written as the build sees them: one a person saved in colours becomes indexed, with the pixels the old build made of it */
static int normalise(const char *dir, const FileSet *bank, FileSet *out, ExchangeError *err)
{
    uint8_t *shpi = NULL;
    size_t len = 0;
    ImportStats stats;
    memset(&stats, 0, sizeof stats);
    int ok = shpi_from_flat(bank, NULL, &shpi, &len, &stats, err) && shpi_export(shpi, len, NULL, out, err);
    for (size_t i = 0; ok && i < bank->count; ++i) {
        const SetFile *was = &bank->file[i], *made = fileset_find(out, was->name);
        if (!ends(was->name, ".png") || made == NULL || same_indexes(was, made)) continue;
        char path[PATH_MAX];
        snprintf(path, sizeof path, "%s/%s", dir, was->name);
        ok = fsio_write_file(path, made->data, made->size, 1, err);
    }
    free(shpi);
    return ok;
}

/* 1 when the mask layer of the PSD says what the mask file does */
static int psd_agrees(const uint8_t *psd, size_t psd_len, const SetFile *png)
{
    uint8_t *grey = NULL;
    uint32_t w = 0, h = 0;
    char why[120];
    if (!psd_car_mask_bytes(psd, psd_len, &grey, &w, &h, why, sizeof why)) return 0;
    uint8_t *classes = malloc((size_t)w * h);
    const int same = classes != NULL && car_mask_parse(png->data, png->size, (int)w, (int)h, classes) && memcmp(classes, grey, (size_t)w * h) == 0;
    free(classes), free(grey);
    return same;
}

/* art-source/masks/<label>.psd of the textures of one level: gone where there is a mask file (the file is what was built), kept beside the texture's PSD
 * where no build has made one */
static int old_mask_psds(const char *tmp, int level, const FileSet *bank, const FileSet *masks, ExchangeError *err)
{
    for (size_t i = 0; i < bank->count; ++i) {
        const char *stem = bank->file[i].name, *label = stem;
        if (!ends(stem, ".png")) continue;
        if (strspn(stem, "0123456789") == 4 && stem[4] == '_') label += 5;
        const int len = (int)(strlen(label) - 4);
        char rel[PATH_MAX], path[PATH_MAX], mask[PATH_MAX];
        snprintf(rel, sizeof rel, "art-source/masks/%.*s%s.psd", len, label, SUFFIX[level]);
        if (!fsio_find_ci(tmp, rel, path, sizeof path)) continue;
        size_t size = 0;
        uint8_t *psd = fsio_read_file(path, &size, err);
        if (psd == NULL) return 0;
        snprintf(mask, sizeof mask, "%.*s%s_mask.png", len, label, SUFFIX[level]);
        const SetFile *png = fileset_find(masks, mask);
        int ok = 1;
        if (png == NULL) {
            char kept[PATH_MAX];
            snprintf(kept, sizeof kept, "%s/%s/%s/%.*s.unused-mask.psd", tmp, car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[level], (int)(strlen(stem) - 4), stem);
            ok = fsio_write_file(kept, psd, size, 0, err);
            printf("%s has no mask file: kept as %s, its mask is not used\n", rel, kept + strlen(tmp) + 1);
        } else if (!psd_agrees(psd, size, png)) {
            printf("%s says other than %s: the mask file is what stays (the PSD is in the old kit)\n", rel, mask);
        }
        free(psd);
        if (ok && !fsio_remove(path)) { exchange_fail(err, "cannot remove %s", path); ok = 0; }
        if (!ok) return 0;
    }
    return 1;
}

/* art-source/textures made in the copy from its banks and mask files */
static int make_textures(const char *tmp, ExchangeError *err)
{
    static const CarKitPath BANK[2] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };
    char dir[PATH_MAX], out[PATH_MAX];
    FileSet masks;
    fileset_init(&masks);
    snprintf(dir, sizeof dir, "%s/%s", tmp, car_kit_path(CAR_KIT_GEN_CAR_MASKS));
    int ok = !fsio_exists(dir) || fsio_read_tree(dir, &masks, err);
    for (int l = 0; ok && l < 2; ++l) {
        uint8_t pal[768];
        FileSet bank, seen, textures;
        fileset_init(&bank), fileset_init(&seen), fileset_init(&textures);
        snprintf(dir, sizeof dir, "%s/%s", tmp, car_kit_path(BANK[l]));
        snprintf(out, sizeof out, "%s/%s/%s", tmp, car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[l]);
        ok = fsio_read_tree(dir, &bank, err) && normalise(dir, &bank, &seen, err) && shpi_flat_palette(&seen, pal, err) &&
             kit_textures_make(&textures, &seen, pal, &masks, SUFFIX[l], err) && fsio_write_tree(out, &textures, 0, err) &&
             old_mask_psds(tmp, l, &seen, &masks, err);
        fileset_free(&bank), fileset_free(&seen), fileset_free(&textures);
    }
    fileset_free(&masks);
    return ok;
}

/* 1 when the two folders' files are the same, byte for byte */
static int same_tree(const char *a, const char *b, const char *what, ExchangeError *err)
{
    FileSet x, y;
    fileset_init(&x), fileset_init(&y);
    int ok = (!fsio_exists(a) || fsio_read_tree(a, &x, err)) && (!fsio_exists(b) || fsio_read_tree(b, &y, err));
    for (size_t i = 0; ok && i < x.count; ++i) {
        const SetFile *f = fileset_find(&y, x.file[i].name);
        ok = f != NULL && f->size == x.file[i].size && memcmp(f->data, x.file[i].data, f->size) == 0;
        if (!ok) exchange_fail(err, "%s/%s would not be as it was: the kit is not changed", what, x.file[i].name);
    }
    for (size_t i = 0; ok && i < y.count; ++i) {
        ok = fileset_find(&x, y.file[i].name) != NULL;
        if (!ok) exchange_fail(err, "%s/%s would be new: the kit is not changed", what, y.file[i].name);
    }
    fileset_free(&x), fileset_free(&y);
    return ok;
}

/* a dash mask of the copy with no PSD to paint it gets one, made from the car's dashboard on the CD in `cd` (NULL: none). One that cannot be made is
 * said and left as the PNG it is: it never fails the migration */
static void dash_psd_for(const char *tmp, const char *cd, const char *stem, const uint8_t **bank, size_t *bank_len, uint8_t **own, ExchangeError *why)
{
    const char *name = stem != NULL ? stem : "dash";
    if (*own == NULL && cd != NULL) {
        ModInfo info;
        if (car_card_read_info(tmp, &info, why)) *own = piece_dash_bank(tmp, cd, info.stem, info.dash_from, bank_len, why);
        *bank = *own;
    }
    char said[200] = "";
    int ok = 0;
    if (*own != NULL) ok = stem != NULL ? dash_psd_wide_create(tmp, stem, *bank, *bank_len, said, sizeof said) : dash_psd_create(tmp, *bank, *bank_len, said, sizeof said);
    else snprintf(said, sizeof said, "%s", cd != NULL ? why->message : "give the original game's files with --cd");
    if (!ok)
        printf("%s%s_mask.png has no %s.psd (%s): open the kit in Studio and make its dash PSD (needs the original game files)\n", stem != NULL ? stem : "", stem != NULL ? "" : "dash",
               name, said);
}

static int dash_psds(const char *tmp, const char *cd, ExchangeError *err)
{
    char path[PATH_MAX], psd[PATH_MAX];
    const uint8_t *bank = NULL;
    uint8_t *own = NULL;
    size_t bank_len = 0;
    ExchangeError why = { { 0 } };
    snprintf(path, sizeof path, "%s/%s/dash_mask.png", tmp, car_kit_path(CAR_KIT_GEN_DASH_MASKS));
    snprintf(psd, sizeof psd, "%s/%s/dash.psd", tmp, car_kit_path(CAR_KIT_SRC_MASKS));
    if (fsio_exists(path) && !fsio_exists(psd)) dash_psd_for(tmp, cd, NULL, &bank, &bank_len, &own, &why);
    FileSet wide;
    fileset_init(&wide);
    snprintf(path, sizeof path, "%s/%s", tmp, car_kit_path(CAR_KIT_GEN_DASH_WIDE));
    const int ok = !fsio_exists(path) || fsio_read_tree(path, &wide, err);
    for (size_t i = 0; ok && i < wide.count; ++i) {
        const char *name = wide.file[i].name;
        if (!ends(name, "_mask.png")) continue;
        char stem[64];
        snprintf(stem, sizeof stem, "%.*s", (int)(strlen(name) - strlen("_mask.png")), name);
        snprintf(psd, sizeof psd, "%s/%s/%s.psd", tmp, car_kit_path(CAR_KIT_SRC_DASH_WIDE), stem);
        if (!fsio_exists(psd)) dash_psd_for(tmp, cd, stem, &bank, &bank_len, &own, &why);
    }
    fileset_free(&wide);
    free(own);
    snprintf(path, sizeof path, "%s/art-generated/.generated.tsv", tmp);   /* an older Studio's list of what it made */
    if (ok && fsio_exists(path) && !fsio_remove(path)) return exchange_fail(err, "cannot remove %s", path), 0;
    return ok;
}

/* the copy made, given its PSDs and built from them: it has to say what the kit said */
static int migrate_copy(const char *kit, const char *tmp, const char *cd, ExchangeError *err)
{
    if (!copy_kit(kit, tmp, err)) return 0;
    uint8_t *before = NULL, *after = NULL;
    size_t before_len = 0, after_len = 0;
    char was[PATH_MAX], now[PATH_MAX];
    snprintf(was, sizeof was, "%s/%s", kit, car_kit_path(CAR_KIT_GEN_CAR_MASKS));
    snprintf(now, sizeof now, "%s/%s", tmp, car_kit_path(CAR_KIT_GEN_CAR_MASKS));
    int ok = car_kit_cfm_of_dir(tmp, &before, &before_len, err) && make_textures(tmp, err) && car_kit_apply_textures(tmp, err) &&
             car_kit_cfm_of_dir(tmp, &after, &after_len, err);
    if (ok && (before_len != after_len || memcmp(before, after, before_len) != 0)) {
        exchange_fail(err, "the car file made from the PSDs would not be the same: the kit is not changed");
        ok = 0;
    }
    ok = ok && same_tree(was, now, car_kit_path(CAR_KIT_GEN_CAR_MASKS), err) && dash_psds(tmp, cd, err);
    free(before), free(after);
    return ok;
}

static int migrate(const char *kit, int check, const char *cd, ExchangeError *err)
{
    char path[PATH_MAX], tmp[PATH_MAX], old[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%s.migrating", kit);
    snprintf(old, sizeof old, "%s.before-textures", kit);
    snprintf(path, sizeof path, "%s/model/near/bank", kit);
    if (!fsio_exists(path)) { exchange_fail(err, "%s has no model/near/bank: not a kit of the old layout, there is nothing to migrate", kit); return 0; }
    if (fsio_exists(tmp)) { exchange_fail(err, "%s is there, left by a migration that stopped: look at it and remove it", tmp); return 0; }
    if (fsio_exists(old)) { exchange_fail(err, "%s is there already: move it away first", old); return 0; }
    int ok = migrate_copy(kit, tmp, cd, err);
    if (ok && !check) {
        if (rename(kit, old) != 0) {
            exchange_fail(err, "cannot rename %s to %s", kit, old);
            ok = 0;
        } else if (rename(tmp, kit) != 0) {
            const int back = rename(old, kit) == 0;
            exchange_fail(err, back ? "cannot put the new kit at %s: the kit is as it was" : "cannot put the new kit at %s: the kit is in its .before-textures", kit);
            ok = 0;
        }
    }
    if (fsio_exists(tmp) && !fsio_remove_tree(tmp) && ok) { exchange_fail(err, "cannot remove %s", tmp); ok = 0; }
    if (!ok) return 0;
    if (check) printf("%s can be migrated: the same car file and masks\n", kit);
    else printf("%s migrated: its textures are PSDs in %s/; the kit as it was is %s\n", kit, car_kit_path(CAR_KIT_SRC_TEXTURES), old);
    return 1;
}

static int undo(const char *kit, ExchangeError *err)
{
    char old[PATH_MAX], after[PATH_MAX];
    snprintf(old, sizeof old, "%s.before-textures", kit);
    snprintf(after, sizeof after, "%s.after-textures", kit);
    if (!fsio_exists(old)) { exchange_fail(err, "there is no %s to go back to", old); return 0; }
    if (fsio_exists(after)) { exchange_fail(err, "%s is there already: move it away first", after); return 0; }
    if (rename(kit, after) != 0) { exchange_fail(err, "cannot rename %s to %s", kit, after); return 0; }
    if (rename(old, kit) != 0) {
        const int back = rename(after, kit) == 0;
        exchange_fail(err, back ? "cannot bring %s back: nothing changed" : "cannot bring %s back: the migrated kit is in .after-textures", old);
        return 0;
    }
    printf("%s is the old kit again. What was changed since the migration is only in %s\n", kit, after);
    return 1;
}

int car_kit_migrate_command(int argc, char **argv, ExchangeError *err)
{
    const char *mode = "", *cd = NULL;
    int ok = argc >= 3;
    for (int i = 3; ok && i < argc; ++i) {
        if (strcmp(argv[i], "--cd") == 0 && cd == NULL && i + 1 < argc) cd = argv[++i];
        else if (mode[0] == '\0' && (strcmp(argv[i], "--check") == 0 || strcmp(argv[i], "--undo") == 0)) mode = argv[i];
        else ok = 0;
    }
    if (!ok) {
        exchange_fail(err, "usage: tnfs-studio car migrate KIT_DIR [--check | --undo] [--cd ORIGINAL_DIR]");
        return 0;
    }
    char kit[PATH_MAX];
    snprintf(kit, sizeof kit, "%s", argv[2]);
    for (size_t n = strlen(kit); n > 1 && (kit[n - 1] == '/' || kit[n - 1] == '\\'); --n) kit[n - 1] = '\0';
    return strcmp(mode, "--undo") == 0 ? undo(kit, err) : migrate(kit, strcmp(mode, "--check") == 0, cd, err);
}
