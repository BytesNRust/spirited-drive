/* See kit_art.h. */
#include "kit_art.h"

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

enum { TSV_NAME = 1, TSV_LABEL = 2, TSV_TYPE = 3, TSV_BLOCK = 4, TSV_WIDTH = 5, TSV_HEIGHT = 6, TSV_MISC = 7, TSV_FILE = 11, TSV_TAIL = 12 };

/* The next row of a table (comment and empty lines skipped) from `*i`: its start, `*n` its length. NULL at the end. */
static const char *next_row(const char *text, size_t len, size_t *i, size_t *n)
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
static const char *cell(const char *row, size_t n, int col, char *out, size_t cap)
{
    size_t at = 0, len = 0;
    out[0] = '\0';
    if (column(row, n, col, &at, &len) && len < cap) memcpy(out, row + at, len), out[len] = '\0';
    return out;
}

static int number(const char *row, size_t n, int col)
{
    char text[32];
    return atoi(cell(row, n, col, text, sizeof text));
}

/* A FAM's containers of picture banks, as the kit's folders */
static const char TERRAIN[] = "c0", SCENERY[] = "c1";
enum { ROAD_GROUPS = 48, LETTERS = 3 };   /* game/race/track_art.h: a road texture slot is 3 x group + letter */

/* The banks of `container` in the kit's folder: c1/c0, c1/c1... each with its table */
static int banks_in(const char *kit, int stage, int part, const char *container)
{
    int n = 0;
    for (;; ++n) {
        char rel[64], path[1024];
        snprintf(rel, sizeof rel, "%s/c%d/" SHPI_ENTRIES_FILE, container, n);
        if (!kit_art_path(kit, stage, part, rel, path, sizeof path) || !fsio_exists(path)) return n;
    }
}

static int scenery_banks(const char *kit, int stage, int part) { return banks_in(kit, stage, part, SCENERY); }

/* The pictures the banks of `container` list that the kit was not made with, one at a time: `bank` and `at` are the walk's place (start 0) */
static int next_added(const char *kit, int stage, int part, const char *container, const FileSet *made, int *bank, size_t *at, char name[KIT_ART_NAME])
{
    for (const int banks = banks_in(kit, stage, part, container); *bank < banks; ++*bank, *at = 0) {
        char rel[64], path[1024], file[KIT_ART_NAME];
        snprintf(rel, sizeof rel, "%s/c%d/" SHPI_ENTRIES_FILE, container, *bank);
        ExchangeError err = { { 0 } };
        size_t size = 0, n = 0;
        char *text = kit_art_path(kit, stage, part, rel, path, sizeof path) ? (char *)fsio_read_file(path, &size, &err) : NULL;
        const char *row;
        while (text != NULL && (row = next_row(text, size, at, &n)) != NULL) {
            cell(row, n, TSV_FILE, file, sizeof file);
            if (!is_picture(file) || !fits(snprintf(name, KIT_ART_NAME, "%s/c%d/%s", container, *bank, file), KIT_ART_NAME)) continue;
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
    while (next_added(kit, stage, part, container, made, &bank, &at, other))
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
        while (next_added(kit, stage, part, c == 0 ? TERRAIN : SCENERY, made, &bank, &at, name)) ++n;
    }
    return n;
}

int kit_art_scan(const char *kit, int stage, int part, KitArt *out, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    memset(out, 0, sizeof *out);
    FileSet made;
    fileset_init(&made);
    int ok = made_with(kit, stage, part, &made, &err), room = 0;
    if (ok) {
        room = (int)made.count + count_added(kit, stage, part, &made);
        out->item = calloc((size_t)room + 1, sizeof *out->item);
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
    for (int c = 0; c < 2; ++c) {
        char added[KIT_ART_NAME];
        int bank = 0;
        size_t at = 0;
        while (ok && out->count < room && next_added(kit, stage, part, c == 0 ? TERRAIN : SCENERY, &made, &bank, &at, added)) {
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

/* The PNG `source` at w x h in `palette`'s colours, as an indexed PNG (malloc'd) */
static int fitted_png(const uint8_t *source, size_t source_n, const uint8_t *palette, int w, int h, uint8_t **out, size_t *out_n, ExchangeError *err)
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
    ok = ok && kit_art_path(kit, stage, part, name, path, sizeof path) && made_with(kit, stage, part, &made, &err);
    const SetFile *file = ok ? fileset_find(&made, name) : NULL;
    SetFile added = { 0 };   /* an added picture has no first version: the one there is now */
    if (ok && file == NULL && is_added(kit, stage, part, &made, name) && (now = fsio_read_file(path, &added.size, &err)) != NULL) added.data = now, file = &added;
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
    ok = ok && fitted_png(source, source_n, was.palette, w, h, &out, &out_n, &err);
    if (ok && (w != row_w || h != row_h)) {
        row = sized_row((const char *)text + at, n, w, h);
        ok = row != NULL && put_row(tsv, base_name, row, strlen(row), &err);
        if (row == NULL) exchange_fail(&err, "%s: a short row", tsv);
    }
    ok = ok && fsio_write_atomic(path, out, out_n, &err);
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
        ok = table_path(kit, stage, parts[b], name, k->tsv, sizeof k->tsv, dir, sizeof dir) && (k->table = fsio_read_file(k->tsv, &k->table_n, &err)) != NULL;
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
            if (!fsio_write_atomic(kept[j].path, kept[j].picture, kept[j].picture_n, &err) || !fsio_write_atomic(kept[j].tsv, kept[j].table, kept[j].table_n, &err))
                snprintf(why, why_cap, "%s: %s; and %s could not be put back: %s", kit_art_bank_name(kept[i].part), reason, kit_art_bank_name(kept[j].part), err.message);
        done = 0;
    }
    for (int i = 0; i < n; ++i) free(kept[i].picture), free(kept[i].table);
    if (banks != NULL) *banks = done;
    return ok;
}

/* The road tables' descriptors.tsv and scenery.tsv of the stage */
typedef struct {
    char path[1024];
    char *descriptors, *objects;
    size_t descriptors_n, objects_n;
} Road;

static void road_free(Road *r)
{
    free(r->descriptors), free(r->objects);
}

static int road_read(const char *kit, int stage, Road *r, ExchangeError *err)
{
    char objects[1024];
    memset(r, 0, sizeof *r);
    if (!fits(snprintf(r->path, sizeof r->path, "%s/stage%d/road/descriptors.tsv", kit, stage), sizeof r->path)
        || !fits(snprintf(objects, sizeof objects, "%s/stage%d/road/scenery.tsv", kit, stage), sizeof objects)) {
        exchange_fail(err, "the path is too long");
        return 0;
    }
    return (r->descriptors = (char *)fsio_read_file(r->path, &r->descriptors_n, err)) != NULL
        && (r->objects = (char *)fsio_read_file(objects, &r->objects_n, err)) != NULL;
}

/* 1 when an object of the stage is of kind `descriptor` */
static int placed(const Road *r, int descriptor)
{
    size_t i = 0, n = 0;
    const char *row;
    while ((row = next_row(r->objects, r->objects_n, &i, &n)) != NULL)
        if (number(row, n, 2) == descriptor) return 1;
    return 0;
}

/* Writes descriptors.tsv with the row numbered `descriptor` replaced by `with` */
static int put_descriptor(Road *r, int descriptor, const char *with, size_t with_n, ExchangeError *err)
{
    size_t i = 0, n = 0;
    const char *row;
    while ((row = next_row(r->descriptors, r->descriptors_n, &i, &n)) != NULL) {
        if (number(row, n, 0) != descriptor) continue;
        const size_t at = (size_t)(row - r->descriptors), total = r->descriptors_n - n + with_n;
        char *out = malloc(total + 1);
        if (out == NULL) break;
        memcpy(out, r->descriptors, at);
        memcpy(out + at, with, with_n);
        memcpy(out + at + with_n, row + n, r->descriptors_n - at - n);
        out[total] = '\0';
        free(r->descriptors);
        r->descriptors = out, r->descriptors_n = total;
        return fsio_write_atomic(r->path, (const uint8_t *)out, total, err);
    }
    exchange_fail(err, "%s has no row %d", r->path, descriptor);
    return 0;
}

/* The scenery textures the kit was not made with: `used[id]` set */
static void added_ids(const char *kit, int stage, int part, const FileSet *made, int single, uint8_t used[KIT_ART_TEXTURES])
{
    char name[KIT_ART_NAME];
    int bank = 0;
    size_t at = 0;
    while (next_added(kit, stage, part, SCENERY, made, &bank, &at, name)) {
        const char *file = strrchr(name, '_');   /* a single bank's entry NN00 is id NN; else the bank is the id */
        const int id = single ? (file != NULL ? atoi(file + 1) / 100 : -1) : bank;
        if (id >= 0 && id < KIT_ART_TEXTURES) used[id] = 1;
    }
}

/* The texture ids of a single bank's entries, named NN00 */
static void bank_ids(const char *text, size_t size, uint8_t used[KIT_ART_TEXTURES])
{
    size_t i = 0, n = 0;
    const char *row;
    while ((row = next_row(text, size, &i, &n)) != NULL) {
        char hex[16];
        unsigned a = 0, b = 0, c = 0, d = 0;
        if (sscanf(cell(row, n, TSV_NAME, hex, sizeof hex), "%2x%2x%2x%2x", &a, &b, &c, &d) == 4 && a >= '0' && a <= '9' && b >= '0' && b <= '9'
            && c == '0' && d == '0' && (a - '0') * 10 + (b - '0') < KIT_ART_TEXTURES)
            used[(a - '0') * 10 + (b - '0')] = 1;
    }
}

/* The texture ids the road's kinds name: some of the CD's name one the bank has not got, and a new picture under it would show on their objects */
static void road_ids(const Road *r, uint8_t used[KIT_ART_TEXTURES])
{
    size_t i = 0, n = 0;
    const char *row;
    while ((row = next_row(r->descriptors, r->descriptors_n, &i, &n)) != NULL)
        for (int col = 3; col <= 4; ++col) {
            const int id = number(row, n, col) / 4;
            if (id >= 0 && id < KIT_ART_TEXTURES) used[id] = 1;
        }
}

/* What a bank takes when texture `id` is added: its table and the picture, written by write_added once every bank's is made */
typedef struct {
    char *table;
    uint8_t *png;
    size_t table_n, png_n;
    char file[KIT_ART_NAME], dir[32];   /* the picture's name in `dir` of the art bank */
} Added;

static void added_free(Added *a)
{
    free(a->table), free(a->png);
}

/* `text` with `with` in place of its `old` bytes at `at` (malloc'd) */
static char *spliced(const char *text, size_t size, size_t at, size_t old, const char *with, size_t with_n, size_t *out_n)
{
    char *out = malloc(size - old + with_n + 1);
    if (out == NULL) return NULL;
    memcpy(out, text, at);
    memcpy(out + at, with, with_n);
    memcpy(out + at + with_n, text + at + old, size - at - old);
    *out_n = size - old + with_n;
    out[*out_n] = '\0';
    return out;
}

/* The first scenery bank with a palette of its own ("!PAL" or "!pal"): some have none, and a new bank is built from its pictures' one. 0 when none has. */
static int model_bank(const char *kit, int stage, int part)
{
    for (int k = 0, banks = scenery_banks(kit, stage, part); k < banks; ++k) {
        char rel[64], path[1024], hex[16];
        snprintf(rel, sizeof rel, "c1/c%d/" SHPI_ENTRIES_FILE, k);
        ExchangeError err = { { 0 } };
        size_t size = 0, i = 0, n = 0;
        char *text = kit_art_path(kit, stage, part, rel, path, sizeof path) ? (char *)fsio_read_file(path, &size, &err) : NULL;
        const char *row;
        int palette = 0;
        while (text != NULL && !palette && (row = next_row(text, size, &i, &n)) != NULL) {
            cell(row, n, TSV_NAME, hex, sizeof hex);
            palette = strcmp(hex, "2170616c") == 0 || strcmp(hex, "2150414c") == 0;
        }
        free(text);
        if (palette) return k;
    }
    return 0;
}

/* Bank `part`'s share of the new texture: a single bank takes one more entry; else a copy of the first bank with the picture in its place.
 * The first bitmap of bank `from` (the single one, else model_bank's) is the model: its palette (the PNG's), its tail and its other columns. */
static int plan_added(const char *kit, int stage, int part, int single, int from, int id, const uint8_t *source, size_t source_n, int w, int h, Added *a,
                      ExchangeError *err)
{
    char path[1024], rel[64 + KIT_ART_NAME], model_file[KIT_ART_NAME];
    size_t size = 0, i = 0, n = 0, rows = 0, model_at = 0, model_n = 0, png_n = 0;
    snprintf(rel, sizeof rel, "c1/c%d/" SHPI_ENTRIES_FILE, from);
    char *text = kit_art_path(kit, stage, part, rel, path, sizeof path) ? (char *)fsio_read_file(path, &size, err) : NULL;
    const char *row;
    while (text != NULL && (row = next_row(text, size, &i, &n)) != NULL) {
        ++rows;
        if (model_n == 0 && number(row, n, TSV_TYPE) == FSH_TYPE_BITMAP) model_at = (size_t)(row - text), model_n = n;
    }
    int ok = text != NULL && model_n > 0;
    if (text != NULL && !ok) exchange_fail(err, "%s lists no picture", path);
    uint8_t *model = NULL;
    PngImage img = { 0 };
    if (ok) {
        cell(text + model_at, model_n, TSV_FILE, model_file, sizeof model_file);
        snprintf(rel, sizeof rel, "c1/c%d/%s", from, model_file);
        ok = kit_art_path(kit, stage, part, rel, path, sizeof path) && (model = fsio_read_file(path, &png_n, err)) != NULL
             && png_read(model, png_n, &img) == PNG_OK && img.indexed;
        if (!ok) exchange_fail(err, "%s: the picture cannot be read", rel);
    }
    ok = ok && fitted_png(source, source_n, img.palette, w, h, &a->png, &a->png_n, err);
    char *line = NULL;
    if (ok) {
        const char *m = text + model_at;
        const size_t cap = model_n + 128;
        line = malloc(cap);
        ok = line != NULL;
        if (ok && single) {
            char label[5];
            snprintf(label, sizeof label, "%02d00", id);
            snprintf(a->dir, sizeof a->dir, "c1/c0");
            snprintf(a->file, sizeof a->file, "%04zu_%s.png", rows, label);
            size_t misc = 0, misc_n = 0, end = 0, end_n = 0, tail = 0, tail_n = 0;
            ok = column(m, model_n, TSV_MISC, &misc, &misc_n) && column(m, model_n, TSV_FILE - 1, &end, &end_n) && column(m, model_n, TSV_TAIL, &tail, &tail_n);
            if (ok) {
                const int len = snprintf(line, cap, "%zu\t%02x%02x3030\t%s\t%d\tauto\t%d\t%d\t%.*s\t%s\t%.*s\t%zu\n", rows, '0' + id / 10, '0' + id % 10,
                                         label, FSH_TYPE_BITMAP, w, h, (int)(end + end_n - misc), m + misc, a->file, (int)tail_n, m + tail, rows);
                const size_t end = size > 0 && text[size - 1] != '\n' ? size + 1 : size;
                a->table = len > 0 && (size_t)len < cap ? malloc(end + (size_t)len + 1) : NULL;
                ok = a->table != NULL;
                if (ok) {
                    memcpy(a->table, text, size);
                    if (end > size) a->table[size] = '\n';
                    memcpy(a->table + end, line, (size_t)len + 1);
                    a->table_n = end + (size_t)len;
                }
            }
        } else if (ok) {
            snprintf(a->dir, sizeof a->dir, "c1/c%d", id);
            snprintf(a->file, sizeof a->file, "%s", model_file);
            char *sized = sized_row(m, model_n, w, h);
            ok = sized != NULL;
            if (ok) a->table = spliced(text, size, model_at, model_n, sized, strlen(sized), &a->table_n), ok = a->table != NULL;
            free(sized);
        }
        if (!ok && err->message[0] == '\0') exchange_fail(err, "c1/c0's table cannot be extended");
    }
    free(line);
    png_free(img.pixels);
    free(model);
    free(text);
    return ok;
}

static int write_under(const char *kit, int stage, int part, const char *dir, const char *name, const uint8_t *data, size_t size, ExchangeError *err)
{
    char rel[64 + KIT_ART_NAME], path[1024];
    snprintf(rel, sizeof rel, "%s/%s", dir, name);
    if (kit_art_path(kit, stage, part, rel, path, sizeof path)) return fsio_write_file(path, data, size, 1, err);
    exchange_fail(err, "%s: the path is too long", rel);
    return 0;
}

/* The bank grew, so its size word is its new length again: bank.tsv of c1/c<from>, written into `dir` with size_word auto
 * (a number there is a CD bank's word that stops short, and would no longer be inside the bank) */
static int write_bank_auto(const char *kit, int stage, int part, const char *container, int from_bank, const char *dir, ExchangeError *err)
{
    char path[1024], rel[32];
    size_t size = 0, i = 0, n = 0, out_n = 0;
    snprintf(rel, sizeof rel, "%s/c%d/" SHPI_BANK_FILE, container, from_bank);
    char *text = kit_art_path(kit, stage, part, rel, path, sizeof path) ? (char *)fsio_read_file(path, &size, err) : NULL, *out = NULL;
    const char *row;
    static const char AUTO[] = "size_word\tauto";
    while (text != NULL && out == NULL && (row = next_row(text, size, &i, &n)) != NULL)
        if (n > 10 && strncmp(row, "size_word\t", 10) == 0) out = spliced(text, size, (size_t)(row - text), n, AUTO, sizeof AUTO - 1, &out_n);
    if (text != NULL && out == NULL) exchange_fail(err, "%s has no size_word", path);
    const int ok = out != NULL && write_under(kit, stage, part, dir, SHPI_BANK_FILE, (const uint8_t *)out, out_n, err);
    free(out);
    free(text);
    return ok;
}

static int write_added(const char *kit, int stage, int part, int single, int from_bank, const Added *a, ExchangeError *err)
{
    int ok = 1;
    if (!single) {   /* the model bank's other files: its table's palette and any other picture */
        char from[1024], rel[32];
        FileSet files;
        fileset_init(&files);
        snprintf(rel, sizeof rel, "c1/c%d", from_bank);
        ok = kit_art_path(kit, stage, part, rel, from, sizeof from) && fsio_read_tree(from, &files, err);
        for (size_t i = 0; ok && i < files.count; ++i)
            if (strcmp(files.file[i].name, SHPI_ENTRIES_FILE) != 0 && strcmp(files.file[i].name, a->file) != 0)
                ok = write_under(kit, stage, part, a->dir, files.file[i].name, files.file[i].data, files.file[i].size, err);
        fileset_free(&files);
    }
    return ok && write_bank_auto(kit, stage, part, SCENERY, single ? 0 : from_bank, a->dir, err)
        && write_under(kit, stage, part, a->dir, a->file, a->png, a->png_n, err)
        && write_under(kit, stage, part, a->dir, SHPI_ENTRIES_FILE, (const uint8_t *)a->table, a->table_n, err);
}

int kit_art_add(const char *kit, int stage, const char *png, int w, int h, int *id, int *kind, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    int parts[KIT_ART_BANKS], single = 0;
    const int banks = kit_art_banks(kit, stage, parts, KIT_ART_BANKS);
    Road road;
    memset(&road, 0, sizeof road);
    Added added[KIT_ART_BANKS];
    memset(added, 0, sizeof added);
    FileSet made;
    fileset_init(&made);
    uint8_t *source = NULL, used[KIT_ART_TEXTURES] = { 0 }, mine[KIT_ART_TEXTURES] = { 0 };
    size_t source_n = 0;
    int ok = (w == 0 && h == 0) || (w > 0 && h > 0 && w <= KIT_ART_SIDE && h <= KIT_ART_SIDE);
    if (!ok) exchange_fail(&err, "a size is two sides of 1 to %d", KIT_ART_SIDE);
    ok = ok && (source = fsio_read_file(png, &source_n, &err)) != NULL;
    if (ok && w == 0) {
        uint32_t pw = 0, ph = 0;
        ok = png_size(source, source_n, &pw, &ph) == PNG_OK && pw <= KIT_ART_SIDE && ph <= KIT_ART_SIDE;
        if (!ok) exchange_fail(&err, "a picture of up to %d x %d, or type a size", KIT_ART_SIDE, KIT_ART_SIDE);
        w = (int)pw, h = (int)ph;
    }
    const int count = ok && banks > 0 ? scenery_banks(kit, stage, parts[0]) : 0;
    if (ok && count == 0) exchange_fail(&err, "the stage has no scenery pictures to add to"), ok = 0;
    for (int b = 1; ok && b < banks; ++b)
        if (scenery_banks(kit, stage, parts[b]) != count) exchange_fail(&err, "the banks of the stage have different scenery"), ok = 0;
    single = count == 1;
    for (int b = 0; ok && single && b < banks; ++b) {
        char path[1024];
        size_t size = 0;
        char *text = kit_art_path(kit, stage, parts[b], "c1/c0/" SHPI_ENTRIES_FILE, path, sizeof path) ? (char *)fsio_read_file(path, &size, &err) : NULL;
        ok = text != NULL;
        if (ok) bank_ids(text, size, used);
        free(text);
    }
    ok = ok && road_read(kit, stage, &road, &err);
    if (ok && single) road_ids(&road, used);
    int texture = count;
    if (ok && single)
        for (texture = 0; texture < KIT_ART_TEXTURES && used[texture]; ++texture) { }
    if (ok && texture >= KIT_ART_TEXTURES) exchange_fail(&err, "the stage has the %d scenery textures the game holds", KIT_ART_TEXTURES), ok = 0;

    /* a kind for it: a descriptor no object uses and no other added picture has */
    int descriptor = -1;
    ok = ok && made_with(kit, stage, parts[0], &made, &err);
    if (ok) added_ids(kit, stage, parts[0], &made, single, mine);
    char template[5][16] = { "32768", "32768", "1", "0", "3" };   /* unknown_04, unknown_08, unknown_0a, unknown_0c, height */
    size_t i = 0, n = 0;
    const char *row;
    int copied = 0;
    while (ok && (row = next_row(road.descriptors, road.descriptors_n, &i, &n)) != NULL) {
        const int number_ = number(row, n, 0), type = number(row, n, 2), texture_of = number(row, n, 3) / 4;
        if (type == 4 && !copied) {
            static const int FROM[5] = { 5, 7, 8, 9, 10 };
            for (int c = 0; c < 5; ++c) cell(row, n, FROM[c], template[c], sizeof template[c]);
            copied = 1;
        }
        if (descriptor < 0 && !placed(&road, number_) && !(type == 4 && texture_of >= 0 && texture_of < KIT_ART_TEXTURES && mine[texture_of]))
            descriptor = number_;
    }
    if (ok && descriptor < 0) exchange_fail(&err, "every kind of the road is used by an object: remove one kind's objects first"), ok = 0;

    int from[KIT_ART_BANKS] = { 0 };
    for (int b = 0; ok && !single && b < banks; ++b) from[b] = model_bank(kit, stage, parts[b]);
    for (int b = 0; ok && b < banks; ++b) ok = plan_added(kit, stage, parts[b], single, from[b], texture, source, source_n, w, h, &added[b], &err);
    for (int b = 0; ok && b < banks; ++b) ok = write_added(kit, stage, parts[b], single, from[b], &added[b], &err);
    if (ok) {
        char line[256];
        const int height = atoi(template[4]) > 0 ? atoi(template[4]) : 3;
        const int width = (height * w + h / 2) / h;
        const int len = snprintf(line, sizeof line, "%d\t0\t4\t%d\t%d\t%s\t%d\t%s\t%s\t%s\t%d", descriptor, texture * 4, texture * 4, template[0],
                                 width > 0 ? width : 1, template[1], template[2], template[3], height);
        ok = put_descriptor(&road, descriptor, line, (size_t)len, &err);
    }
    if (ok) *id = texture, *kind = descriptor;
    else snprintf(why, why_cap, "%s", err.message[0] != '\0' ? err.message : "cannot add the picture");
    for (int b = 0; b < banks; ++b) added_free(&added[b]);
    road_free(&road);
    fileset_free(&made);
    free(source);
    return ok;
}

/* The added picture `name` out of every bank, and the descriptors that showed it as the road had them */
/* 1 when `name`'s row is the last of its bank's table (or cannot be read: the removal says why) */
static int last_row(const char *kit, int stage, int part, const char *name)
{
    char tsv[1024], dir[KIT_ART_NAME];
    const char *slash = strrchr(name, '/');
    ExchangeError err = { { 0 } };
    size_t size = 0, at = 0, n = 0;
    char *table = slash != NULL && table_path(kit, stage, part, name, tsv, sizeof tsv, dir, sizeof dir) ? (char *)fsio_read_file(tsv, &size, &err) : NULL;
    int last = 1;
    if (table != NULL && find_row(table, size, slash + 1, &at, &n)) {
        size_t next = at + n, next_n = 0;
        last = next_row(table, size, &next, &next_n) == NULL;
    }
    free(table);
    return last;
}

static int remove_added(const char *kit, int stage, const FileSet *made, const char *name, ExchangeError *err)
{
    int parts[KIT_ART_BANKS];
    const int banks = kit_art_banks(kit, stage, parts, KIT_ART_BANKS);
    const int count = banks > 0 ? scenery_banks(kit, stage, parts[0]) : 0, single = count == 1;
    const char *slash = strrchr(name, '/'), *label = strrchr(name, '_');
    if (count == 0 || slash == NULL || label == NULL) { exchange_fail(err, "%s is not an added picture", name); return 0; }
    const int bank = atoi(name + 4), id = single ? atoi(label + 1) / 100 : bank;
    /* only the last added goes: a single bank's rows stay numbered (its ids do not always rise), else the banks do */
    uint8_t mine[KIT_ART_TEXTURES] = { 0 };
    added_ids(kit, stage, parts[0], made, single, mine);
    int later = 0;
    for (int other = id + 1; !single && other < KIT_ART_TEXTURES; ++other) later |= mine[other];
    for (int b = 0; single && !later && b < banks; ++b) later = !last_row(kit, stage, parts[b], name);
    if (later) { exchange_fail(err, "take the pictures added later out first"); return 0; }

    Road road;
    if (!road_read(kit, stage, &road, err)) { road_free(&road); return 0; }
    size_t i = 0, n = 0;
    const char *row;
    int mine_kind[KIT_ART_TEXTURES], kinds = 0, ok = 1;
    while (ok && (row = next_row(road.descriptors, road.descriptors_n, &i, &n)) != NULL) {
        if (number(row, n, 2) != 4 || number(row, n, 3) / 4 != id || kinds == KIT_ART_TEXTURES) continue;
        mine_kind[kinds] = number(row, n, 0);
        if (placed(&road, mine_kind[kinds++])) exchange_fail(err, "an object is of kind %d, which shows it: remove it first", mine_kind[kinds - 1]), ok = 0;
    }
    /* the rows the road was made with */
    FileSet tables;
    fileset_init(&tables);
    char path[1024];
    size_t size = 0;
    uint8_t *tri = NULL;
    ok = ok && fits(snprintf(path, sizeof path, "%s/base/%d/%s", kit, stage, TRACK_KIT_PARTS[0].base), sizeof path)
         && (tri = fsio_read_file(path, &size, err)) != NULL && resource_export(tri, size, TRACK_KIT_PARTS[0].base, NULL, &tables, err);
    const SetFile *was = ok ? fileset_find(&tables, "descriptors.tsv") : NULL;
    if (ok && was == NULL) exchange_fail(err, "the base road has no descriptors"), ok = 0;
    for (int k = 0; ok && k < kinds; ++k) {
        i = 0;
        while ((row = next_row((const char *)was->data, was->size, &i, &n)) != NULL && number(row, n, 0) != mine_kind[k]) { }
        ok = row != NULL && put_descriptor(&road, mine_kind[k], row, n, err);
    }
    for (int b = 0; ok && b < banks; ++b) {
        char file[1024], tsv[1024], dir[KIT_ART_NAME];
        if (!single) {
            char rel[32];
            snprintf(rel, sizeof rel, "c1/c%d", bank);
            ok = kit_art_path(kit, stage, parts[b], rel, file, sizeof file) && fsio_remove_tree(file);
        } else {
            size_t table_n = 0, at = 0, row_n = 0, left = 0;
            char *table = NULL, *without = NULL;
            ok = table_path(kit, stage, parts[b], name, tsv, sizeof tsv, dir, sizeof dir)
                 && (table = (char *)fsio_read_file(tsv, &table_n, err)) != NULL && find_row(table, table_n, slash + 1, &at, &row_n);
            if (ok) {
                const size_t gone = row_n + (at + row_n < table_n);
                without = spliced(table, table_n, at, gone, "", 0, &left);
                ok = without != NULL && fsio_write_atomic(tsv, (const uint8_t *)without, left, err)
                     && kit_art_path(kit, stage, parts[b], name, file, sizeof file) && fsio_remove(file);
            }
            free(without);
            free(table);
        }
        if (!ok && err->message[0] == '\0') exchange_fail(err, "cannot take %s out", name);
    }
    free(tri);
    fileset_free(&tables);
    road_free(&road);
    return ok;
}

/* 1 when a segment of the stage's road shows a texture of `group`: segments.tsv's fourth column is a slot a strip, in hex */
static int road_shows(const char *kit, int stage, int group, int *shows, ExchangeError *err)
{
    char path[1024];
    size_t size = 0, i = 0, n = 0;
    *shows = 0;
    if (!fits(snprintf(path, sizeof path, "%s/stage%d/road/segments.tsv", kit, stage), sizeof path)) {
        exchange_fail(err, "the path is too long");
        return 0;
    }
    char *text = (char *)fsio_read_file(path, &size, err);
    const char *row;
    while (text != NULL && !*shows && (row = next_row(text, size, &i, &n)) != NULL) {
        char strips[64];
        cell(row, n, 3, strips, sizeof strips);
        for (size_t at = 0; strips[at] != '\0' && strips[at + 1] != '\0'; at += 2) {
            const char byte[3] = { strips[at], strips[at + 1], '\0' };
            *shows = *shows || (int)strtoul(byte, NULL, 16) / LETTERS == group;
        }
    }
    free(text);
    return text != NULL;
}

/* The added road texture that `name` is a picture of, out of every bank */
static int remove_added_road(const char *kit, int stage, const char *name, ExchangeError *err)
{
    int parts[KIT_ART_BANKS], group = -1, shows = 0;
    const int banks = kit_art_banks(kit, stage, parts, KIT_ART_BANKS);
    if (sscanf(name, "c0/c%d/", &group) != 1 || banks == 0) {
        exchange_fail(err, "%s is not an added picture", name);
        return 0;
    }
    if (group != banks_in(kit, stage, parts[0], TERRAIN) - 1) {
        exchange_fail(err, "take the textures added later out first");
        return 0;
    }
    if (!road_shows(kit, stage, group, &shows, err)) return 0;
    if (shows) {
        exchange_fail(err, "the road shows texture %d: give those segments another first", group);
        return 0;
    }
    int ok = 1;
    for (int b = 0; ok && b < banks; ++b) {
        char rel[32], path[1024];
        snprintf(rel, sizeof rel, "c0/c%d", group);
        ok = kit_art_path(kit, stage, parts[b], rel, path, sizeof path) && fsio_remove_tree(path);
        if (!ok) exchange_fail(err, "%s cannot be taken out", rel);
    }
    return ok;
}

/* Bank c0/c<from> of `part` with every picture replaced by `source` in its own size and colours, as bank c0/c<group> in `out` */
static int plan_road(const char *kit, int stage, int part, int from, const uint8_t *source, size_t source_n, FileSet *out, ExchangeError *err)
{
    char rel[32], dir[1024];
    snprintf(rel, sizeof rel, "c0/c%d", from);
    FileSet files;
    fileset_init(&files);
    int ok = kit_art_path(kit, stage, part, rel, dir, sizeof dir) && fsio_read_tree(dir, &files, err);
    for (size_t i = 0; ok && i < files.count; ++i) {
        const SetFile *file = &files.file[i];
        if (!is_picture(file->name)) {
            ok = fileset_add(out, file->name, file->data, file->size);
            if (!ok) exchange_fail(err, "out of memory");
            continue;
        }
        PngImage was = { 0 };
        uint8_t *png = NULL;
        size_t png_n = 0;
        ok = png_read(file->data, file->size, &was) == PNG_OK && was.indexed;
        if (!ok) exchange_fail(err, "%s/%s has no palette", rel, file->name);
        ok = ok && fitted_png(source, source_n, was.palette, (int)was.width, (int)was.height, &png, &png_n, err);
        if (ok) {
            ok = fileset_add(out, file->name, png, png_n);
            if (!ok) exchange_fail(err, "out of memory");
        }
        free(png);
        png_free(was.pixels);
    }
    fileset_free(&files);
    return ok;
}

/* The size of the game's file of bank `part` as the kit's folders make it now (the game holds a FAM of FAM_BYTES at most, the rest is cut) */
enum { FAM_BYTES = 0x162400 };
static int bank_bytes(const char *kit, int stage, int part, size_t *len, ExchangeError *err)
{
    char path[1024], dir[1024];
    snprintf(path, sizeof path, "%s/base/%d/%s", kit, stage, is_bank(part) ? TRACK_KIT_PARTS[part].base : "");
    if (!is_bank(part) || !bank_dir(kit, stage, part, dir, sizeof dir)) return 0;
    size_t size = 0;
    uint8_t *base = fsio_read_file(path, &size, err), *made = NULL;
    FileSet tables;
    fileset_init(&tables);
    ImportStats stats;
    const int ok = base != NULL && fsio_read_tree(dir, &tables, err) && resource_import(base, size, TRACK_KIT_PARTS[part].base, NULL, &tables, &made, len, &stats, err);
    free(made);
    free(base);
    fileset_free(&tables);
    return ok;
}

int kit_art_add_road(const char *kit, int stage, const char *like, const char *png, int *id, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    int parts[KIT_ART_BANKS], from = -1;
    const int banks = kit_art_banks(kit, stage, parts, KIT_ART_BANKS);
    FileSet made[KIT_ART_BANKS];
    for (int b = 0; b < KIT_ART_BANKS; ++b) fileset_init(&made[b]);
    uint8_t *source = NULL;
    size_t source_n = 0;
    char path[1024];
    const int count = banks > 0 ? banks_in(kit, stage, parts[0], TERRAIN) : 0;
    int ok = sscanf(like, "c0/c%d/", &from) == 1 && from >= 0 && from < count && kit_art_path(kit, stage, parts[0], like, path, sizeof path) && fsio_exists(path);
    if (!ok) exchange_fail(&err, "pick a picture of the road to make the new texture like");
    if (ok && count == 1) exchange_fail(&err, "a circuit's one road bank takes no new texture"), ok = 0;
    for (int b = 1; ok && b < banks; ++b)
        if (banks_in(kit, stage, parts[b], TERRAIN) != count) exchange_fail(&err, "the banks of the stage have different road textures"), ok = 0;
    if (ok && count >= ROAD_GROUPS) exchange_fail(&err, "the stage has the %d road textures the game holds", ROAD_GROUPS), ok = 0;
    ok = ok && (source = fsio_read_file(png, &source_n, &err)) != NULL;
    for (int b = 0; ok && b < banks; ++b) ok = plan_road(kit, stage, parts[b], from, source, source_n, &made[b], &err);
    size_t before[KIT_ART_BANKS] = { 0 };
    for (int b = 0; ok && b < banks; ++b) ok = bank_bytes(kit, stage, parts[b], &before[b], &err);
    for (int b = 0; ok && b < banks; ++b) {
        char dir[32];
        snprintf(dir, sizeof dir, "c0/c%d", count);
        for (size_t i = 0; ok && i < made[b].count; ++i)
            ok = write_under(kit, stage, parts[b], dir, made[b].file[i].name, made[b].file[i].data, made[b].file[i].size, &err);
        ok = ok && write_bank_auto(kit, stage, parts[b], TERRAIN, from, dir, &err);
    }
    for (int b = 0; ok && b < banks; ++b) {   /* the game cuts a file past its buffer silently: refuse here, with the room, and put the bank back */
        size_t now = 0;
        ok = bank_bytes(kit, stage, parts[b], &now, &err);
        if (ok && now > FAM_BYTES) {
            const size_t left = before[b] < FAM_BYTES ? FAM_BYTES - before[b] : 0;
            exchange_fail(&err, "a new road texture needs %zu KB and the %s bank has %zu KB left", (now - before[b] + 1023) / 1024, kit_art_bank_name(parts[b]), left / 1024);
            ok = 0;
        }
    }
    if (!ok)
        for (int b = 0; b < banks; ++b) {
            char rel[32], path[1024];
            snprintf(rel, sizeof rel, "c0/c%d", count);
            if (kit_art_path(kit, stage, parts[b], rel, path, sizeof path) && fsio_exists(path)) fsio_remove_tree(path);
        }
    if (ok) *id = count;
    else snprintf(why, why_cap, "%s", err.message[0] != '\0' ? err.message : "cannot add the texture");
    for (int b = 0; b < KIT_ART_BANKS; ++b) fileset_free(&made[b]);
    free(source);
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
    if (ok && file == NULL && is_added(kit, stage, part, &made, name)) {
        ok = strncmp(name, TERRAIN, 2) == 0 ? remove_added_road(kit, stage, name, &err) : remove_added(kit, stage, &made, name, &err);
        if (!ok) snprintf(why, why_cap, "%s", err.message);
        fileset_free(&made);
        return ok;
    }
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

typedef struct {
    char name[KIT_ART_NAME];
    int part, w, h, changed;   /* changed: its size is not the one the kit was made with */
} SizeRow;

/* the width and height of `file` in the entries.tsv `text` (a picture's row); 0 when there is none */
static int row_size(const uint8_t *text, size_t size, const char *file, int *w, int *h)
{
    size_t at = 0, n = 0;
    if (text == NULL || !find_row((const char *)text, size, file, &at, &n)) return 0;
    *w = number((const char *)text + at, n, TSV_WIDTH), *h = number((const char *)text + at, n, TSV_HEIGHT);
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
    int ok = scanned && made_with(kit, stage, part, &made, &err);
    for (int i = 0; ok && i < art.count; ++i) {
        const char *name = art.item[i].name;
        if (!table_path(kit, stage, part, name, path, sizeof path, dir, sizeof dir)) continue;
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
