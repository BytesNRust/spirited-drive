/* See kit_art.h. */
#include "kit_unsaved.h"
#include "kit_art_internal.h"

#include "formats/track_piece.h"

#include "formats/car_resize.h"
#include "formats/car_texture.h"
#include "formats/fsh.h"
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

int kit_art_fits(int n, size_t cap) { return n >= 0 && (size_t)n < cap; }

/* 1 when `part` is a part of the kit that holds pictures */
int kit_art_is_bank(int part) { return part >= 0 && part < TRACK_KIT_PART_COUNT && strncmp(TRACK_KIT_PARTS[part].kit, "art/", 4) == 0; }

int kit_art_bank_dir(const char *kit, int stage, int part, char *out, size_t cap)
{
    return kit_art_is_bank(part) && stage >= 1 && kit_art_fits(snprintf(out, cap, "%s/stage%d/%s", kit, stage, TRACK_KIT_PARTS[part].kit), cap);
}

int kit_art_stages(const char *kit)
{
    char path[1024];
    int n = 0;
    while (kit_art_fits(snprintf(path, sizeof path, "%s/stage%d/road", kit, n + 1), sizeof path) && is_dir(path)) ++n;
    return n;
}

void kit_art_stage_name(int circuit, int stage, char *out, size_t cap)
{
    if (circuit) snprintf(out, cap, "%s", stage == TRACK_PIECE_RALLY_STAGE ? "Rally road" : "Road");
    else snprintf(out, cap, "Stage %d", stage);
}

int kit_art_banks(const char *kit, int stage, int *parts, int cap)
{
    char path[1024];
    int n = 0;
    for (int p = 0; p < TRACK_KIT_PART_COUNT && n < cap; ++p)
        if (kit_art_bank_dir(kit, stage, p, path, sizeof path) && is_dir(path)) parts[n++] = p;
    return n;
}

const char *kit_art_bank_name(int part)
{
    static const struct { const char *kit, *name; } NAMES[] = { { "art/day-english", "Day (English)" }, { "art/day-german", "Day (German)" },
        { "art/dusk", "Dawn and dusk" }, { "art/mirror", "Mirrored" }, { "art/rally", "Rally" } };
    for (size_t i = 0; kit_art_is_bank(part) && i < sizeof NAMES / sizeof NAMES[0]; ++i)
        if (strcmp(TRACK_KIT_PARTS[part].kit, NAMES[i].kit) == 0) return NAMES[i].name;
    return "";
}

int kit_art_path(const char *kit, int stage, int part, const char *name, char *out, size_t cap)
{
    char dir[1024];
    if (name[0] == '\0' || name[0] == '/' || strstr(name, "..") != NULL || strchr(name, '\\') != NULL) return 0;
    return kit_art_bank_dir(kit, stage, part, dir, sizeof dir) && kit_art_fits(snprintf(out, cap, "%s/%s", dir, name), cap);
}

/* The tables and pictures the bank was made with: the export of its base file */
int kit_art_made_with(const char *kit, int stage, int part, FileSet *out, ExchangeError *err)
{
    char path[1024];
    if (!kit_art_is_bank(part) || !kit_art_fits(snprintf(path, sizeof path, "%s/base/%d/%s", kit, stage, TRACK_KIT_PARTS[part].base), sizeof path)) {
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

int kit_art_is_picture(const char *name)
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

/* The row of entries.tsv `text` whose file is `file`: its start and length (no newline). 0 when there is none. */
int kit_art_find_row(const char *text, size_t len, const char *file, size_t *at, size_t *n)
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
int kit_art_column(const char *row, size_t n, int col, size_t *at, size_t *len)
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


/* The next row of a table (comment and empty lines skipped) from `*i`: its start, `*n` its length. NULL at the end. */
const char *kit_art_next_row(const char *text, size_t len, size_t *i, size_t *n)
{
    while (*i < len) {
        const char *row = text + *i, *end = memchr(row, '\n', len - *i);
        *n = end != NULL ? (size_t)(end - row) : len - *i;
        *i += *n + 1;
        if (*n > 0 && row[0] != '#') return row;
    }
    return NULL;
}

/* column `col` of the row as text; "" when the row is short */
const char *kit_art_cell(const char *row, size_t n, int col, char *out, size_t cap)
{
    size_t at = 0, len = 0;
    out[0] = '\0';
    if (kit_art_column(row, n, col, &at, &len) && len < cap) memcpy(out, row + at, len), out[len] = '\0';
    return out;
}

int kit_art_number(const char *row, size_t n, int col)
{
    char text[32];
    return atoi(kit_art_cell(row, n, col, text, sizeof text));
}


/* The banks of `container` in the kit's folder: c1/c0, c1/c1... each with its table */
int kit_art_banks_in(const char *kit, int stage, int part, const char *container)
{
    int n = 0;
    for (;; ++n) {
        char rel[64], path[1024];
        snprintf(rel, sizeof rel, "%s/c%d/" SHPI_ENTRIES_FILE, container, n);
        if (!kit_art_path(kit, stage, part, rel, path, sizeof path) || !fsio_exists(path)) return n;
    }
}

int kit_art_road_added(const char *kit, int stage, int part, int *first)
{
    ExchangeError err = { { 0 } };
    FileSet made;
    fileset_init(&made);
    const int banks = kit_art_banks_in(kit, stage, part, TERRAIN);
    int was = 0;
    if (banks > 0 && kit_art_made_with(kit, stage, part, &made, &err))
        for (; was < banks; ++was) {
            char rel[64];
            snprintf(rel, sizeof rel, "%s/c%d/" SHPI_ENTRIES_FILE, TERRAIN, was);
            if (fileset_find(&made, rel) == NULL) break;
        }
    else was = banks;
    fileset_free(&made);
    *first = was;
    return banks - was;
}

int kit_art_scenery_banks(const char *kit, int stage, int part) { return kit_art_banks_in(kit, stage, part, SCENERY); }

/* The pictures the banks of `container` list that the kit was not made with, one at a time: `bank` and `at` are the walk's place (start 0) */
int kit_art_next_added(const char *kit, int stage, int part, const char *container, const FileSet *made, int *bank, size_t *at, char name[KIT_ART_NAME])
{
    for (const int banks = kit_art_banks_in(kit, stage, part, container); *bank < banks; ++*bank, *at = 0) {
        char rel[64], path[1024], file[KIT_ART_NAME];
        snprintf(rel, sizeof rel, "%s/c%d/" SHPI_ENTRIES_FILE, container, *bank);
        ExchangeError err = { { 0 } };
        size_t size = 0, n = 0;
        char *text = kit_art_path(kit, stage, part, rel, path, sizeof path) ? (char *)fsio_read_file(path, &size, &err) : NULL;
        const char *row;
        while (text != NULL && (row = kit_art_next_row(text, size, at, &n)) != NULL) {
            kit_art_cell(row, n, TSV_FILE, file, sizeof file);
            if (!kit_art_is_picture(file) || !kit_art_fits(snprintf(name, KIT_ART_NAME, "%s/c%d/%s", container, *bank, file), KIT_ART_NAME)) continue;
            if (fileset_find(made, name) != NULL) continue;
            free(text);
            return 1;
        }
        free(text);
    }
    return 0;
}

static int is_added(const char *kit, int stage, int part, const FileSet *made, const char *name)
{
    const char *const container = strncmp(name, TERRAIN, 2) == 0 ? TERRAIN : SCENERY;
    char other[KIT_ART_NAME];
    int bank = 0;
    size_t at = 0;
    while (kit_art_next_added(kit, stage, part, container, made, &bank, &at, other))
        if (strcmp(other, name) == 0) return 1;
    return 0;
}

static int count_added(const char *kit, int stage, int part, const FileSet *made)
{
    char name[KIT_ART_NAME];
    int n = 0;
    for (int c = 0; c < 2; ++c) {
        int bank = 0;
        size_t at = 0;
        while (kit_art_next_added(kit, stage, part, c == 0 ? TERRAIN : SCENERY, made, &bank, &at, name)) ++n;
    }
    return n;
}

int kit_art_scan(const char *kit, int stage, int part, KitArt *out, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    memset(out, 0, sizeof *out);
    FileSet made;
    fileset_init(&made);
    int ok = kit_art_made_with(kit, stage, part, &made, &err), room = 0;
    if (ok) {
        room = (int)made.count + count_added(kit, stage, part, &made);
        out->item = calloc((size_t)room + 1, sizeof *out->item);
        if (out->item == NULL) exchange_fail(&err, "out of memory"), ok = 0;
    }
    for (size_t i = 0; ok && i < made.count; ++i) {
        char path[1024];
        if (!kit_art_is_picture(made.file[i].name) || !kit_art_path(kit, stage, part, made.file[i].name, path, sizeof path)) continue;
        KitPicture *p = &out->item[out->count++];
        snprintf(p->name, sizeof p->name, "%s", made.file[i].name);
        p->changed = differs(path, &made.file[i]);
        out->changed += p->changed;
    }
    for (int c = 0; c < 2; ++c) {
        char added[KIT_ART_NAME];
        int bank = 0;
        size_t at = 0;
        while (ok && out->count < room && kit_art_next_added(kit, stage, part, c == 0 ? TERRAIN : SCENERY, &made, &bank, &at, added)) {
            KitPicture *p = &out->item[out->count++];
            snprintf(p->name, sizeof p->name, "%s", added);
            p->changed = p->added = 1;
            ++out->changed;
        }
    }
    if (ok) qsort(out->item, (size_t)out->count, sizeof *out->item, by_name);
    else snprintf(why, why_cap, "%s", err.message);
    fileset_free(&made);
    return ok;
}

/* The bank's entries.tsv beside the picture `name` */
int kit_art_table_path(const char *kit, int stage, int part, const char *name, char *out, size_t cap, char *dir_name, size_t dir_cap)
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
    char *out = kit_art_find_row(text, size, file, &at, &n) ? malloc(size - n + row_n + 1) : NULL;
    int ok = out != NULL;
    if (ok) {
        memcpy(out, text, at);
        memcpy(out + at, row, row_n);
        memcpy(out + at + row_n, text + at + n, size - at - n);
        ok = kit_unsaved_write_atomic(path, (const uint8_t *)out, size - n + row_n, err);
    } else {
        exchange_fail(err, "%s has no row for %s", path, file);
    }
    free(out);
    free(text);
    return ok;
}

/* `row` with the size w x h and an automatic block size (malloc'd) */
char *kit_art_sized_row(const char *row, size_t n, int w, int h)
{
    size_t block = 0, block_n = 0, height = 0, height_n = 0;
    if (!kit_art_column(row, n, TSV_BLOCK, &block, &block_n) || !kit_art_column(row, n, TSV_HEIGHT, &height, &height_n)) return NULL;
    char *out = malloc(n + 64);
    if (out != NULL)
        snprintf(out, n + 64, "%.*sauto\t%d\t%d%.*s", (int)block, row, w, h, (int)(n - height - height_n), row + height + height_n);
    return out;
}

/* The PNG `source` at w x h in `palette`'s colours, as an indexed PNG (malloc'd) */
int kit_art_fitted_png(const uint8_t *source, size_t source_n, const uint8_t *palette, int w, int h, uint8_t **out, size_t *out_n, ExchangeError *err)
{
    uint8_t *fitted = NULL, *pixels = malloc((size_t)w * (size_t)h);
    CarTextureStats stats;
    uint16_t sw = 0, sh = 0;
    int ok = pixels != NULL;
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && car_texture_from_png(source, source_n, palette, 0x24, &fitted, &sw, &sh, &stats, err);
    if (ok) {
        car_resize_pixels(fitted, sw, sh, pixels, (uint16_t)w, (uint16_t)h);
        ok = png_write_indexed(pixels, (uint32_t)w, (uint32_t)h, palette, out, out_n) == PNG_OK;
        if (!ok) exchange_fail(err, "the picture cannot be written");
    }
    free(fitted);
    free(pixels);
    return ok;
}

int kit_art_set(const char *kit, int stage, int part, const char *name, const char *png, int w, int h, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    char path[1024], tsv[1024], dir[KIT_ART_NAME];
    FileSet made;
    fileset_init(&made);
    PngImage was = { 0 };
    uint8_t *text = NULL, *source = NULL, *out = NULL, *now = NULL;
    char *row = NULL;
    size_t size = 0, at = 0, n = 0, source_n = 0, out_n = 0;
    int ok = (w == 0 && h == 0) || (w > 0 && h > 0 && w <= KIT_ART_SIDE && h <= KIT_ART_SIDE);
    if (!ok) exchange_fail(&err, "a size is two sides of 1 to %d", KIT_ART_SIDE);
    ok = ok && kit_art_path(kit, stage, part, name, path, sizeof path) && kit_art_made_with(kit, stage, part, &made, &err);
    const SetFile *file = ok ? fileset_find(&made, name) : NULL;
    SetFile added = { 0 };   /* an added picture has no first version: the one there is now */
    if (ok && file == NULL && is_added(kit, stage, part, &made, name) && (now = fsio_read_file(path, &added.size, &err)) != NULL) added.data = now, file = &added;
    if (ok && (file == NULL || !kit_art_is_picture(name))) exchange_fail(&err, "%s is not a picture of this bank", name), ok = 0;
    ok = ok && kit_art_table_path(kit, stage, part, name, tsv, sizeof tsv, dir, sizeof dir);
    const char *base_name = ok ? name + strlen(dir) : "";
    if (ok) ok = (text = fsio_read_file(tsv, &size, &err)) != NULL;
    if (ok && !kit_art_find_row((const char *)text, size, base_name, &at, &n)) exchange_fail(&err, "%s has no row for %s", tsv, base_name), ok = 0;
    int row_w = 0, row_h = 0;
    if (ok) {
        size_t c = 0, c_n = 0;
        if (kit_art_column((const char *)text + at, n, TSV_WIDTH, &c, &c_n)) row_w = atoi((const char *)text + at + c);
        if (kit_art_column((const char *)text + at, n, TSV_HEIGHT, &c, &c_n)) row_h = atoi((const char *)text + at + c);
        if (w == 0) w = row_w, h = row_h;
        ok = w > 0 && h > 0;
        if (!ok) exchange_fail(&err, "%s: no size", tsv);
        size_t label = 0, label_n = 0;
        if (ok && (w != row_w || h != row_h) && kit_art_column((const char *)text + at, n, TSV_LABEL, &label, &label_n)
            && label_n == 4 && memcmp(text + at + label, "horz", 4) == 0)
            exchange_fail(&err, "the horizon keeps its size (%d x %d): use Replace", row_w, row_h), ok = 0;
    }
    if (ok && png_read(file->data, file->size, &was) != PNG_OK) exchange_fail(&err, "%s: the kit's picture cannot be read", name), ok = 0;
    if (ok && !was.indexed) exchange_fail(&err, "%s has no palette", name), ok = 0;
    if (ok) ok = (source = fsio_read_file(png != NULL ? png : path, &source_n, &err)) != NULL;
    ok = ok && kit_art_fitted_png(source, source_n, was.palette, w, h, &out, &out_n, &err);
    if (ok && (w != row_w || h != row_h)) {
        row = kit_art_sized_row((const char *)text + at, n, w, h);
        ok = row != NULL && put_row(tsv, base_name, row, strlen(row), &err);
        if (row == NULL) exchange_fail(&err, "%s: a short row", tsv);
    }
    ok = ok && kit_unsaved_write_atomic(path, out, out_n, &err);
    if (!ok) snprintf(why, why_cap, "%s", err.message[0] != '\0' ? err.message : "cannot change the picture");
    free(row);
    free(out);
    free(now);
    free(source);
    free(text);
    png_free(was.pixels);
    fileset_free(&made);
    return ok;
}

typedef struct {
    int part;
    char path[1024], tsv[1024];
    uint8_t *picture, *table;
    size_t picture_n, table_n;
} Kept;

int kit_art_set_all(const char *kit, int stage, const char *name, const char *png, int w, int h, int *banks, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    int parts[KIT_ART_BANKS], done = 0, ok = 1;
    const int count = kit_art_banks(kit, stage, parts, KIT_ART_BANKS);
    Kept kept[KIT_ART_BANKS];
    int n = 0;
    memset(kept, 0, sizeof kept);
    for (int b = 0; ok && b < count; ++b) {   /* what the banks that have the picture are now */
        Kept *k = &kept[n];
        char dir[KIT_ART_NAME];
        k->part = parts[b];
        if (!kit_art_path(kit, stage, parts[b], name, k->path, sizeof k->path)) continue;
        if ((k->picture = fsio_read_file(k->path, &k->picture_n, &err)) == NULL) continue;
        ok = kit_art_table_path(kit, stage, parts[b], name, k->tsv, sizeof k->tsv, dir, sizeof dir) && (k->table = fsio_read_file(k->tsv, &k->table_n, &err)) != NULL;
        ++n;
    }
    if (!ok) snprintf(why, why_cap, "%s", err.message);
    else if (n == 0) snprintf(why, why_cap, "no bank of the stage has %s", name), ok = 0;
    for (int i = 0; ok && i < n; ++i) {
        ok = kit_art_set(kit, stage, kept[i].part, name, png, w, h, why, why_cap);
        if (ok) { ++done; continue; }
        char reason[256];
        snprintf(reason, sizeof reason, "%s", why);
        snprintf(why, why_cap, "%s: %s", kit_art_bank_name(kept[i].part), reason);
        for (int j = 0; j < i; ++j)   /* the banks done before it go back as they were */
            if (!kit_unsaved_write_atomic(kept[j].path, kept[j].picture, kept[j].picture_n, &err) || !kit_unsaved_write_atomic(kept[j].tsv, kept[j].table, kept[j].table_n, &err))
                snprintf(why, why_cap, "%s: %s; and %s could not be put back: %s", kit_art_bank_name(kept[i].part), reason, kit_art_bank_name(kept[j].part), err.message);
        done = 0;
    }
    for (int i = 0; i < n; ++i) free(kept[i].picture), free(kept[i].table);
    if (banks != NULL) *banks = done;
    return ok;
}

int kit_art_revert(const char *kit, int stage, int part, const char *name, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    char path[1024];
    FileSet made;
    fileset_init(&made);
    int ok = kit_art_path(kit, stage, part, name, path, sizeof path) && kit_art_made_with(kit, stage, part, &made, &err);
    const SetFile *file = ok ? fileset_find(&made, name) : NULL;
    if (ok && file == NULL && is_added(kit, stage, part, &made, name)) {
        ok = strncmp(name, TERRAIN, 2) == 0 ? kit_art_remove_added_road(kit, stage, name, &err) : kit_art_remove_added(kit, stage, &made, name, &err);
        if (!ok) snprintf(why, why_cap, "%s", err.message);
        fileset_free(&made);
        return ok;
    }
    if (ok && file == NULL) exchange_fail(&err, "%s is not a picture of this bank", name), ok = 0;
    ok = ok && kit_unsaved_write_atomic(path, file->data, file->size, &err);
    /* a resized picture's row back too */
    char tsv[1024], dir[KIT_ART_NAME];
    if (ok && kit_art_table_path(kit, stage, part, name, tsv, sizeof tsv, dir, sizeof dir)) {
        char rel[KIT_ART_NAME + 16];
        snprintf(rel, sizeof rel, "%s" SHPI_ENTRIES_FILE, dir);
        const SetFile *table = fileset_find(&made, rel);
        size_t at = 0, n = 0;
        if (table != NULL && kit_art_find_row((const char *)table->data, table->size, name + strlen(dir), &at, &n))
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

typedef struct {
    char name[KIT_ART_NAME];
    int part, w, h, changed;   /* changed: its size is not the one the kit was made with */
} SizeRow;

/* the width and height of `file` in the entries.tsv `text` (a picture's row); 0 when there is none */
static int row_size(const uint8_t *text, size_t size, const char *file, int *w, int *h)
{
    size_t at = 0, n = 0;
    if (text == NULL || !kit_art_find_row((const char *)text, size, file, &at, &n)) return 0;
    *w = kit_art_number((const char *)text + at, n, TSV_WIDTH), *h = kit_art_number((const char *)text + at, n, TSV_HEIGHT);
    return *w > 0 && *h > 0;
}

/* appends the pictures of bank `part` with their sizes now and as the kit was made */
static int size_rows(const char *kit, int stage, int part, SizeRow **rows, int *count, int *room)
{
    char why[200], path[1024], dir[KIT_ART_NAME], last[KIT_ART_NAME] = "?";
    KitArt art;
    FileSet made;
    ExchangeError err = { { 0 } };
    fileset_init(&made);
    uint8_t *now = NULL;
    size_t now_n = 0;
    const int scanned = kit_art_scan(kit, stage, part, &art, why, sizeof why);
    int ok = scanned && kit_art_made_with(kit, stage, part, &made, &err);
    for (int i = 0; ok && i < art.count; ++i) {
        const char *name = art.item[i].name;
        if (!kit_art_table_path(kit, stage, part, name, path, sizeof path, dir, sizeof dir)) continue;
        char rel[KIT_ART_NAME + 16];
        snprintf(rel, sizeof rel, "%s" SHPI_ENTRIES_FILE, dir);
        if (strcmp(dir, last) != 0) {   /* the pictures are by name: one table at a time */
            free(now);
            now = fsio_read_file(path, &now_n, &err);
            snprintf(last, sizeof last, "%s", dir);
        }
        const SetFile *table = fileset_find(&made, rel);
        SizeRow r = { "", part, 0, 0, 0 };
        int mw = 0, mh = 0;
        if (!row_size(now, now_n, name + strlen(dir), &r.w, &r.h)) continue;
        snprintf(r.name, sizeof r.name, "%s", name);
        r.changed = table != NULL && row_size(table->data, table->size, name + strlen(dir), &mw, &mh) && (mw != r.w || mh != r.h);
        if (*count == *room) {
            SizeRow *bigger = realloc(*rows, (size_t)(*room = *room * 2 + 64) * sizeof **rows);
            if (bigger == NULL) { ok = 0; break; }
            *rows = bigger;
        }
        (*rows)[(*count)++] = r;
    }
    free(now);
    if (scanned) kit_art_free(&art);
    fileset_free(&made);
    return ok;
}

static int by_picture(const void *a, const void *b)
{
    const SizeRow *x = a, *y = b;
    const int c = strcmp(x->name, y->name);
    return c != 0 ? c : x->part - y->part;
}

int kit_art_size_notes(const char *kit, KitSizeNote *out, int cap)
{
    int found = 0;
    for (int stage = 1; stage <= kit_art_stages(kit); ++stage) {
        int parts[KIT_ART_BANKS];
        const int banks = kit_art_banks(kit, stage, parts, KIT_ART_BANKS);
        SizeRow *rows = NULL;
        int count = 0, room = 0;
        for (int b = 0; b < banks; ++b) size_rows(kit, stage, parts[b], &rows, &count, &room);
        qsort(rows, (size_t)count, sizeof *rows, by_picture);
        for (int i = 0; i < count;) {
            int j = i, differ = 0, changed = 0;
            while (j < count && strcmp(rows[j].name, rows[i].name) == 0) {
                differ |= rows[j].w != rows[i].w || rows[j].h != rows[i].h;
                changed |= rows[j].changed;
                ++j;
            }
            if (differ && changed && found < cap) {
                KitSizeNote *n = &out[found++];
                memset(n, 0, sizeof *n);
                n->stage = stage;
                snprintf(n->name, sizeof n->name, "%s", rows[i].name);
                for (int k = i; k < j && n->count < KIT_ART_BANKS; ++k) n->part[n->count] = rows[k].part, n->w[n->count] = rows[k].w, n->h[n->count++] = rows[k].h;
            }
            i = j;
        }
        free(rows);
    }
    return found;
}

void kit_art_size_text(const KitSizeNote *note, char *out, size_t cap)
{
    int n = snprintf(out, cap, "Stage %d: %s is", note->stage, note->name);
    for (int i = 0; i < note->count && n > 0 && (size_t)n < cap; ++i)
        n += snprintf(out + n, cap - (size_t)n, "%s %d x %d in %s", i > 0 ? "," : "", note->w[i], note->h[i], kit_art_bank_name(note->part[i]));
}
