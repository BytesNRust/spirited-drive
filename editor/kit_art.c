/* See kit_art.h. */
#include "kit_art.h"

#include "formats/car_resize.h"
#include "formats/car_texture.h"
#include "formats/png.h"
#include "formats/resource_exchange.h"
#include "formats/shpi_exchange.h"
#include "formats/track_kit_paths.h"
#include "studio/fsio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int fits(int n, size_t cap) { return n >= 0 && (size_t)n < cap; }

/* 1 when `part` is a part of the kit that holds pictures */
static int is_bank(int part) { return part >= 0 && part < TRACK_KIT_PART_COUNT && strncmp(TRACK_KIT_PARTS[part].kit, "art/", 4) == 0; }

static int bank_dir(const char *kit, int stage, int part, char *out, size_t cap)
{
    return is_bank(part) && stage >= 1 && fits(snprintf(out, cap, "%s/stage%d/%s", kit, stage, TRACK_KIT_PARTS[part].kit), cap);
}

int kit_art_stages(const char *kit)
{
    char path[1024];
    int n = 0;
    while (fits(snprintf(path, sizeof path, "%s/stage%d/road", kit, n + 1), sizeof path) && is_dir(path)) ++n;
    return n;
}

int kit_art_banks(const char *kit, int stage, int *parts, int cap)
{
    char path[1024];
    int n = 0;
    for (int p = 0; p < TRACK_KIT_PART_COUNT && n < cap; ++p)
        if (bank_dir(kit, stage, p, path, sizeof path) && is_dir(path)) parts[n++] = p;
    return n;
}

const char *kit_art_bank_name(int part)
{
    static const struct { const char *kit, *name; } NAMES[] = { { "art/day-english", "Day (English)" }, { "art/day-german", "Day (German)" },
        { "art/dusk", "Dawn and dusk" }, { "art/mirror", "Mirrored" }, { "art/rally", "Rally" } };
    for (size_t i = 0; is_bank(part) && i < sizeof NAMES / sizeof NAMES[0]; ++i)
        if (strcmp(TRACK_KIT_PARTS[part].kit, NAMES[i].kit) == 0) return NAMES[i].name;
    return "";
}

int kit_art_path(const char *kit, int stage, int part, const char *name, char *out, size_t cap)
{
    char dir[1024];
    if (name[0] == '\0' || name[0] == '/' || strstr(name, "..") != NULL || strchr(name, '\\') != NULL) return 0;
    return bank_dir(kit, stage, part, dir, sizeof dir) && fits(snprintf(out, cap, "%s/%s", dir, name), cap);
}

/* The tables and pictures the bank was made with: the export of its base file */
static int made_with(const char *kit, int stage, int part, FileSet *out, ExchangeError *err)
{
    char path[1024];
    if (!is_bank(part) || !fits(snprintf(path, sizeof path, "%s/base/%d/%s", kit, stage, TRACK_KIT_PARTS[part].base), sizeof path)) {
        exchange_fail(err, "no such picture bank");
        return 0;
    }
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, err);
    if (data == NULL) return 0;
    const int ok = resource_export(data, size, TRACK_KIT_PARTS[part].base, NULL, out, err);
    free(data);
    return ok;
}

static int is_picture(const char *name)
{
    const size_t n = strlen(name);
    return n > 4 && strcmp(name + n - 4, ".png") == 0 && n < KIT_ART_NAME;
}

static int differs(const char *path, const SetFile *made)
{
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, &err);
    const int same = data != NULL && size == made->size && memcmp(data, made->data, size) == 0;
    free(data);
    return !same;
}

static int by_name(const void *a, const void *b) { return strcmp(((const KitPicture *)a)->name, ((const KitPicture *)b)->name); }

int kit_art_scan(const char *kit, int stage, int part, KitArt *out, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    memset(out, 0, sizeof *out);
    FileSet made;
    fileset_init(&made);
    int ok = made_with(kit, stage, part, &made, &err);
    if (ok) {
        out->item = calloc(made.count + 1, sizeof *out->item);
        if (out->item == NULL) exchange_fail(&err, "out of memory"), ok = 0;
    }
    for (size_t i = 0; ok && i < made.count; ++i) {
        char path[1024];
        if (!is_picture(made.file[i].name) || !kit_art_path(kit, stage, part, made.file[i].name, path, sizeof path)) continue;
        KitPicture *p = &out->item[out->count++];
        snprintf(p->name, sizeof p->name, "%s", made.file[i].name);
        p->changed = differs(path, &made.file[i]);
        out->changed += p->changed;
    }
    if (ok) qsort(out->item, (size_t)out->count, sizeof *out->item, by_name);
    else snprintf(why, why_cap, "%s", err.message);
    fileset_free(&made);
    return ok;
}

/* The row of entries.tsv `text` whose file is `file`: its start and length (no newline). 0 when there is none. */
static int find_row(const char *text, size_t len, const char *file, size_t *at, size_t *n)
{
    char want[KIT_ART_NAME + 2];
    snprintf(want, sizeof want, "\t%s\t", file);
    for (size_t i = 0; i < len;) {
        const char *end = memchr(text + i, '\n', len - i);
        const size_t line = end != NULL ? (size_t)(end - (text + i)) : len - i;
        for (size_t k = 0; k + strlen(want) <= line; ++k)
            if (memcmp(text + i + k, want, strlen(want)) == 0) {
                *at = i, *n = line;
                return 1;
            }
        i += line + 1;
    }
    return 0;
}

/* The `col`th column (from 0) of the row */
static int column(const char *row, size_t n, int col, size_t *at, size_t *len)
{
    size_t i = 0;
    for (int c = 0; c < col; ++c) {
        while (i < n && row[i] != '\t') ++i;
        if (i++ >= n) return 0;
    }
    *at = i;
    while (i < n && row[i] != '\t') ++i;
    *len = i - *at;
    return 1;
}

enum { TSV_LABEL = 2, TSV_BLOCK = 4, TSV_WIDTH = 5, TSV_HEIGHT = 6 };

/* The bank's entries.tsv beside the picture `name` */
static int table_path(const char *kit, int stage, int part, const char *name, char *out, size_t cap, char *dir_name, size_t dir_cap)
{
    const char *slash = strrchr(name, '/');
    snprintf(dir_name, dir_cap, "%.*s%s", slash != NULL ? (int)(slash - name) : 0, name, slash != NULL ? "/" : "");
    char rel[KIT_ART_NAME + 16];
    snprintf(rel, sizeof rel, "%s" SHPI_ENTRIES_FILE, dir_name);
    return kit_art_path(kit, stage, part, rel, out, cap);
}

/* Writes entries.tsv with the row of `file` replaced by `row` */
static int put_row(const char *path, const char *file, const char *row, size_t row_n, ExchangeError *err)
{
    size_t size = 0, at = 0, n = 0;
    char *text = (char *)fsio_read_file(path, &size, err);
    if (text == NULL) return 0;
    char *out = find_row(text, size, file, &at, &n) ? malloc(size - n + row_n + 1) : NULL;
    int ok = out != NULL;
    if (ok) {
        memcpy(out, text, at);
        memcpy(out + at, row, row_n);
        memcpy(out + at + row_n, text + at + n, size - at - n);
        ok = fsio_write_atomic(path, (const uint8_t *)out, size - n + row_n, err);
    } else {
        exchange_fail(err, "%s has no row for %s", path, file);
    }
    free(out);
    free(text);
    return ok;
}

/* `row` with the size w x h and an automatic block size (malloc'd) */
static char *sized_row(const char *row, size_t n, int w, int h)
{
    size_t block = 0, block_n = 0, height = 0, height_n = 0;
    if (!column(row, n, TSV_BLOCK, &block, &block_n) || !column(row, n, TSV_HEIGHT, &height, &height_n)) return NULL;
    char *out = malloc(n + 64);
    if (out != NULL)
        snprintf(out, n + 64, "%.*sauto\t%d\t%d%.*s", (int)block, row, w, h, (int)(n - height - height_n), row + height + height_n);
    return out;
}

int kit_art_set(const char *kit, int stage, int part, const char *name, const char *png, int w, int h, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    char path[1024], tsv[1024], dir[KIT_ART_NAME];
    FileSet made;
    fileset_init(&made);
    PngImage was = { 0 };
    uint8_t *text = NULL, *source = NULL, *fitted = NULL, *pixels = NULL, *out = NULL;
    char *row = NULL;
    size_t size = 0, at = 0, n = 0, source_n = 0, out_n = 0;
    int ok = (w == 0 && h == 0) || (w > 0 && h > 0 && w <= KIT_ART_SIDE && h <= KIT_ART_SIDE);
    if (!ok) exchange_fail(&err, "a size is two sides of 1 to %d", KIT_ART_SIDE);
    ok = ok && kit_art_path(kit, stage, part, name, path, sizeof path) && made_with(kit, stage, part, &made, &err);
    const SetFile *file = ok ? fileset_find(&made, name) : NULL;
    if (ok && (file == NULL || !is_picture(name))) exchange_fail(&err, "%s is not a picture of this bank", name), ok = 0;
    ok = ok && table_path(kit, stage, part, name, tsv, sizeof tsv, dir, sizeof dir);
    const char *base_name = ok ? name + strlen(dir) : "";
    if (ok) ok = (text = fsio_read_file(tsv, &size, &err)) != NULL;
    if (ok && !find_row((const char *)text, size, base_name, &at, &n)) exchange_fail(&err, "%s has no row for %s", tsv, base_name), ok = 0;
    int row_w = 0, row_h = 0;
    if (ok) {
        size_t c = 0, c_n = 0;
        if (column((const char *)text + at, n, TSV_WIDTH, &c, &c_n)) row_w = atoi((const char *)text + at + c);
        if (column((const char *)text + at, n, TSV_HEIGHT, &c, &c_n)) row_h = atoi((const char *)text + at + c);
        if (w == 0) w = row_w, h = row_h;
        ok = w > 0 && h > 0;
        if (!ok) exchange_fail(&err, "%s: no size", tsv);
        size_t label = 0, label_n = 0;
        if (ok && (w != row_w || h != row_h) && column((const char *)text + at, n, TSV_LABEL, &label, &label_n)
            && label_n == 4 && memcmp(text + at + label, "horz", 4) == 0)
            exchange_fail(&err, "the horizon keeps its size (%d x %d): use Replace", row_w, row_h), ok = 0;
    }
    if (ok && png_read(file->data, file->size, &was) != PNG_OK) exchange_fail(&err, "%s: the kit's picture cannot be read", name), ok = 0;
    if (ok && !was.indexed) exchange_fail(&err, "%s has no palette", name), ok = 0;
    if (ok) ok = (source = fsio_read_file(png != NULL ? png : path, &source_n, &err)) != NULL;
    CarTextureStats stats;
    uint16_t sw = 0, sh = 0;
    ok = ok && car_texture_from_png(source, source_n, was.palette, 0x24, &fitted, &sw, &sh, &stats, &err);
    if (ok) {
        pixels = malloc((size_t)w * (size_t)h);
        ok = pixels != NULL;
        if (!ok) exchange_fail(&err, "out of memory");
    }
    if (ok) {
        car_resize_pixels(fitted, sw, sh, pixels, (uint16_t)w, (uint16_t)h);
        ok = png_write_indexed(pixels, (uint32_t)w, (uint32_t)h, was.palette, &out, &out_n) == PNG_OK;
        if (!ok) exchange_fail(&err, "%s: the picture cannot be written", name);
    }
    if (ok && (w != row_w || h != row_h)) {
        row = sized_row((const char *)text + at, n, w, h);
        ok = row != NULL && put_row(tsv, base_name, row, strlen(row), &err);
        if (row == NULL) exchange_fail(&err, "%s: a short row", tsv);
    }
    ok = ok && fsio_write_atomic(path, out, out_n, &err);
    if (!ok) snprintf(why, why_cap, "%s", err.message[0] != '\0' ? err.message : "cannot change the picture");
    free(row);
    free(out);
    free(pixels);
    free(fitted);
    free(source);
    free(text);
    png_free(was.pixels);
    fileset_free(&made);
    return ok;
}

int kit_art_revert(const char *kit, int stage, int part, const char *name, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    char path[1024];
    FileSet made;
    fileset_init(&made);
    int ok = kit_art_path(kit, stage, part, name, path, sizeof path) && made_with(kit, stage, part, &made, &err);
    const SetFile *file = ok ? fileset_find(&made, name) : NULL;
    if (ok && file == NULL) exchange_fail(&err, "%s is not a picture of this bank", name), ok = 0;
    ok = ok && fsio_write_atomic(path, file->data, file->size, &err);
    /* a resized picture's row back too */
    char tsv[1024], dir[KIT_ART_NAME];
    if (ok && table_path(kit, stage, part, name, tsv, sizeof tsv, dir, sizeof dir)) {
        char rel[KIT_ART_NAME + 16];
        snprintf(rel, sizeof rel, "%s" SHPI_ENTRIES_FILE, dir);
        const SetFile *table = fileset_find(&made, rel);
        size_t at = 0, n = 0;
        if (table != NULL && find_row((const char *)table->data, table->size, name + strlen(dir), &at, &n))
            ok = put_row(tsv, name + strlen(dir), (const char *)table->data + at, n, &err);
    }
    if (!ok) snprintf(why, why_cap, "%s", err.message[0] != '\0' ? err.message : "cannot put the picture back");
    fileset_free(&made);
    return ok;
}

void kit_art_free(KitArt *art)
{
    free(art->item);
    memset(art, 0, sizeof *art);
}
