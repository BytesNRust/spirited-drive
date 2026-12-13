/* See kit_art.h. */
#include "kit_art.h"

#include "formats/resource_exchange.h"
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
    if (!ok) snprintf(why, why_cap, "%s", err.message[0] != '\0' ? err.message : "cannot put the picture back");
    fileset_free(&made);
    return ok;
}

void kit_art_free(KitArt *art)
{
    free(art->item);
    memset(art, 0, sizeof *art);
}
