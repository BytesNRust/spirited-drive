/* The catalogue's index.txt from a folder of zips (docs/modding/catalogue.md). Every entry's fields come from the zip's mod.ini and its
 * bytes; the serial is one more than the previous index's, whose withdrawals are kept. The text is read back with the game's own reader
 * before it is written, and nothing is written when a zip is refused. The index is not signed here.
 *
 * usage: catalogue_index FOLDER ADDRESS [--previous index.txt] [--date YYYY-MM-DD] [--out index.txt] [--thumbs DIR]
 *   DIR (it must be there): each entry's picture is written there as <id>-<version>.png, to publish in the same release, and listed
 *   ADDRESS: https://github.com/<owner>/<repository>/releases/download/; each zip is published in the release <id>-<version> */
#include "core/catalogue/catalogue_index.h"
#include "formats/mod_check.h"
#include "formats/png.h"
#include "formats/sha256.h"
#include "formats/zip.h"
#include "studio/car_card.h"

#include <dirent.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    char *text;
    size_t used;
    int over;
} Out;

static void put(Out *o, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void put(Out *o, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(o->text + o->used, CATALOGUE_MAX_SIZE + 1 - o->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n > CATALOGUE_MAX_SIZE - o->used) o->over = 1;
    else o->used += (size_t)n;
}

static void put_sha256(Out *o, const char *key, const uint8_t sha[32])
{
    put(o, "%s=", key);
    for (int i = 0; i < 32; i++) put(o, "%02x", sha[i]);
    put(o, "\n");
}

/* The whole file, malloc'd; NULL when it cannot be read or is over `limit` */
static uint8_t *file_read(const char *path, size_t limit, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    uint8_t *data = NULL;
    long n;
    if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) >= 0 && (size_t)n <= limit && fseek(f, 0, SEEK_SET) == 0 &&
        (data = malloc((size_t)n + 1)) != NULL) {
        if (fread(data, 1, (size_t)n, f) == (size_t)n) data[n] = '\0', *size = (size_t)n;
        else free(data), data = NULL;
    }
    fclose(f);
    return data;
}

/* 1 when the zip's files.ini takes any file from the player's CD (a cd or a patch line) */
static int takes_from_cd(const ZipArchive *z, const char *root)
{
    char name[ZIP_NAME_MAX + 16];
    snprintf(name, sizeof name, "%sfiles.ini", root);
    for (size_t i = 0; i < z->count; i++) {
        if (strcmp(z->entries[i].name, name) != 0) continue;
        uint8_t *text;
        size_t size;
        if (zip_extract(z, i, &text, &size) != ZIP_OK) return 0;
        int found = 0, comment = 0, start = 1;
        for (size_t k = 0; k < size && !found; k++) {
            if (start) comment = text[k] == '#';
            start = text[k] == '\n';
            if (!comment && text[k] == '=') {
                size_t v = k + 1;
                while (v < size && (text[v] == ' ' || text[v] == '\t')) v++;
                found = (size - v > 3 && memcmp(text + v, "cd ", 3) == 0) || (size - v > 6 && memcmp(text + v, "patch ", 6) == 0);
            }
        }
        free(text);
        return found;
    }
    return 0;
}

/* A PNG the Manager shows (launcher/catalogue_run.c): no heavier than a thumbnail and no wider or taller */
static int picture_fits(const uint8_t *png, size_t len)
{
    static const uint8_t HEAD[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
    if (len < 24 || len > CATALOGUE_THUMB_MAX || memcmp(png, HEAD, sizeof HEAD) != 0) return 0;
    const uint32_t w = (uint32_t)png[16] << 24 | (uint32_t)png[17] << 16 | (uint32_t)png[18] << 8 | png[19];
    const uint32_t h = (uint32_t)png[20] << 24 | (uint32_t)png[21] << 16 | (uint32_t)png[22] << 8 | png[23];
    return w >= 1 && w <= CATALOGUE_THUMB_SIDE_MAX && h >= 1 && h <= CATALOGUE_THUMB_SIDE_MAX;
}

/* A card that shows nothing of the piece (New car's plain ground), or that is the CD's photo and is never shared */
static int picture_is_no_ones(const uint8_t *png, size_t len)
{
    if (png_has_text(png, len, MOD_CD_PHOTO_KEY, MOD_CD_PHOTO_VALUE)) return 1;
    uint8_t *generic = NULL;
    size_t generic_len = 0;
    ExchangeError err = { { 0 } };
    const int same = car_card_generic_png(&generic, &generic_len, &err) && len == generic_len && memcmp(png, generic, len) == 0;
    free(generic);
    return same;
}

/* The piece's picture, malloc'd: its card.png, else its preview.png; NULL with neither */
static uint8_t *picture_take(const ZipArchive *z, const char *root, const char *file, size_t *len)
{
    static const char *const NAMES[] = { "card.png", "preview.png" };
    for (size_t n = 0; n < sizeof NAMES / sizeof NAMES[0]; n++) {
        char name[ZIP_NAME_MAX + 16];
        snprintf(name, sizeof name, "%s%s", root, NAMES[n]);
        for (size_t i = 0; i < z->count; i++) {
            if (strcmp(z->entries[i].name, name) != 0) continue;
            uint8_t *png;
            if (zip_extract(z, i, &png, len) != ZIP_OK) break;
            const int no_ones = picture_is_no_ones(png, *len);
            if (!no_ones && picture_fits(png, *len)) return png;
            if (!no_ones)
                fprintf(stderr, "warning: %s: %s is no PNG of up to %d KB and %d pixels each way: not shown\n", file, NAMES[n],
                        CATALOGUE_THUMB_MAX >> 10, CATALOGUE_THUMB_SIDE_MAX);
            free(png);
            break;
        }
    }
    return NULL;
}

/* port (BYTES-685): with --editions, Edition and tournament mods are listed. Without it they are refused: a game that does not know the two
 * types refuses the whole index for one such entry. */
static int editions_taken;

typedef struct {
    char by[MOD_INI_ID_MAX + 1], id[MOD_INI_ID_MAX + 1];
} Need;
static Need *wanted;   /* every needs= of the recipes listed */
static size_t wanted_count;

static int recipe(int type) { return type == MOD_TYPE_EDITION || type == MOD_TYPE_TOURNAMENT; }

static void needs_keep(const ModInfo *info, const uint8_t *text, size_t n)
{
    static ModNeeds needs;
    mod_ini_needs(text, n, &needs);
    Need *const more = realloc(wanted, (wanted_count + (size_t)needs.count + 1) * sizeof *wanted);
    if (more == NULL) exit(1);
    wanted = more;
    for (int i = 0; i < needs.count; i++, wanted_count++) {
        snprintf(wanted[wanted_count].by, sizeof wanted[wanted_count].by, "%s", info->id);
        snprintf(wanted[wanted_count].id, sizeof wanted[wanted_count].id, "%s", needs.id[i]);
    }
}

/* The zip's mod.ini into `info`, and whether it needs the CD: 0 with the reason in `why` */
static int card_read(const uint8_t *data, size_t size, const char *file, ModInfo *info, int *requires_cd, uint8_t **png, size_t *png_len,
                     char *why, size_t why_cap)
{
    ZipArchive z;
    const ZipResult opened = zip_open(data, size, &z);
    if (opened != ZIP_OK) return snprintf(why, why_cap, "%s", zip_result_text(opened)), 0;
    char root[ZIP_NAME_MAX + 1], name[ZIP_NAME_MAX + 16];
    int ok = 0;
    snprintf(why, why_cap, "no mod.ini at its root");
    if (mod_zip_root(&z, root)) {
        snprintf(name, sizeof name, "%smod.ini", root);
        for (size_t i = 0; i < z.count; i++) {
            if (strcmp(z.entries[i].name, name) != 0) continue;
            uint8_t *text;
            size_t n;
            const ZipResult got = zip_extract(&z, i, &text, &n);
            if (got != ZIP_OK) snprintf(why, why_cap, "%s", zip_result_text(got));
            else {
                ok = mod_ini_parse(text, n, info, why, why_cap);
                if (ok && recipe(info->type) && !editions_taken)
                    ok = 0, snprintf(why, why_cap, "an edition or a tournament is listed only with --editions");
                else if (ok && recipe(info->type))
                    needs_keep(info, text, n);
                free(text);
                if (ok) *requires_cd = takes_from_cd(&z, root);
                if (ok) *png = picture_take(&z, root, file, png_len);
            }
            break;
        }
    }
    zip_close(&z);
    return ok;
}

static void sha256_of(const uint8_t *data, size_t size, uint8_t sha[32])
{
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, data, size);
    sha256_digest(&s, sha);
}

/* DIR/<id>-<version>.png and the entry's three keys for it; 0 when it cannot be written */
static int thumb_put(Out *o, const char *thumbs, const char *address, const ModInfo *info, const uint8_t *png, size_t len)
{
    char path[4096];
    snprintf(path, sizeof path, "%s/%s-%s.png", thumbs, info->id, info->version);
    FILE *f = fopen(path, "wb");
    if (f == NULL || fwrite(png, 1, len, f) != len || fclose(f) != 0) return fprintf(stderr, "%s: could not be written\n", path), 0;
    uint8_t sha[32];
    sha256_of(png, len, sha);
    put(o, "thumb_url=%s%s-%s/%s-%s.png\nthumb_size=%zu\n", address, info->id, info->version, info->id, info->version, len);
    put_sha256(o, "thumb_sha256", sha);
    return 1;
}

static int entry_put(Out *o, const char *folder, const char *file, const char *address, const char *thumbs)
{
    static const char *const TYPES[] = { "tweak", "car", "track", "edition", "tournament" };
    char path[4096], why[200];
    snprintf(path, sizeof path, "%s/%s", folder, file);
    size_t size = 0;
    uint8_t *data = file_read(path, (size_t)256 << 20, &size);
    if (data == NULL) return fprintf(stderr, "%s: could not be read (256 MB at most)\n", file), 0;
    ModInfo info;
    uint8_t *png = NULL;
    size_t png_len = 0;
    int requires_cd = 0, ok = card_read(data, size, file, &info, &requires_cd, &png, &png_len, why, sizeof why);
    if (!ok) fprintf(stderr, "%s: %s\n", file, why);
    else if (info.author[0] == '\0') ok = 0, fprintf(stderr, "%s: mod.ini has no author=\n", file);
    else if (!mod_ini_licence_listed(info.licence)) ok = 0, fprintf(stderr, "%s: mod.ini has no licence= the catalogue takes\n", file);
    if (ok) {
        uint8_t sha[32];
        sha256_of(data, size, sha);
        put(o, "\n[entry]\nid=%s\nname=%s\ntype=%s\nversion=%s\nformat=%d\nauthor=%s\nlicence=%s\n", info.id, info.name, TYPES[info.type],
            info.version, info.format, info.author, info.licence);
        if (info.description[0] != '\0') put(o, "description=%s\n", info.description);
        put(o, "requires_cd=%s\nurl=%s%s-%s/%s\nsize=%zu\n", requires_cd ? "yes" : "no", address, info.id, info.version, file, size);
        put_sha256(o, "sha256", sha);
        if (png != NULL && thumbs != NULL) ok = thumb_put(o, thumbs, address, &info, png, png_len);
        if (info.format == 1 && info.type != MOD_TYPE_TWEAK && !recipe(info.type))
            fprintf(stderr, "warning: %s is format 1: it carries its files as they are, so publish it only if none comes from a CD\n", file);
    }
    free(png);
    free(data);
    return ok;
}

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/* The folder's *.zip names, sorted and malloc'd; how many, -1 when it cannot be listed */
static int zips_list(const char *folder, char ***out)
{
    DIR *d = opendir(folder);
    if (d == NULL) return -1;
    char **names = NULL;
    int n = 0;
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        const size_t len = strlen(e->d_name);
        if (e->d_name[0] == '.' || len < 5 || strcmp(e->d_name + len - 4, ".zip") != 0) continue;
        char **more = realloc(names, (size_t)(n + 1) * sizeof *names);
        if (more == NULL || (more[n] = strdup(e->d_name)) == NULL) exit(1);
        names = more, n++;
    }
    closedir(d);
    if (n > 0) qsort(names, (size_t)n, sizeof *names, by_name);
    *out = names;
    return n;
}

int main(int argc, char **argv)
{
    const char *folder = NULL, *address = NULL, *previous = NULL, *date = NULL, *out_path = "index.txt", *thumbs = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--previous") == 0 && i + 1 < argc) previous = argv[++i];
        else if (strcmp(argv[i], "--editions") == 0) editions_taken = 1;
        else if (strcmp(argv[i], "--date") == 0 && i + 1 < argc) date = argv[++i];
        else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) out_path = argv[++i];
        else if (strcmp(argv[i], "--thumbs") == 0 && i + 1 < argc) thumbs = argv[++i];
        else if (folder == NULL) folder = argv[i];
        else if (address == NULL) address = argv[i];
        else folder = NULL, i = argc;
    }
    if (folder == NULL || address == NULL || !catalogue_address_ok(address)) {
        fprintf(stderr, "usage: catalogue_index FOLDER https://github.com/<owner>/<repository>/releases/download/ "
                        "[--previous index.txt] [--date YYYY-MM-DD] [--out index.txt] [--thumbs DIR] [--editions]\n");
        return 2;
    }
    Catalogue before = { 0 };
    char why[200];
    if (previous != NULL) {
        size_t size = 0;
        uint8_t *data = file_read(previous, CATALOGUE_MAX_SIZE, &size);
        const int read = data != NULL && catalogue_parse(data, size, NULL, &before, why, sizeof why);
        if (!read) fprintf(stderr, "%s: %s\n", previous, data == NULL ? "could not be read" : why);
        free(data);
        if (!read) return 1;
    }
    char today[CATALOGUE_DATE_LEN + 1];
    if (date == NULL) {
        const time_t now = time(NULL);
        strftime(today, sizeof today, "%Y-%m-%d", gmtime(&now));
        date = today;
    }
    static char text[CATALOGUE_MAX_SIZE + 1];
    Out o = { text, 0, 0 };
    put(&o, "format=%d\nserial=%" PRIu64 "\ndate=%s\n", CATALOGUE_FORMAT, before.serial + 1, date);
    char **names = NULL;
    const int n = zips_list(folder, &names);
    int ok = n >= 0;
    if (!ok) fprintf(stderr, "%s: could not be listed\n", folder);
    for (int i = 0; i < n; i++) {
        ok = entry_put(&o, folder, names[i], address, thumbs) && ok;   /* every refused zip is named, not only the first */
        free(names[i]);
    }
    free(names);
    for (size_t i = 0; i < before.withdrawals; i++) {
        put(&o, "\n[withdrawn]\nid=%s\n", before.withdrawn[i].id);
        put_sha256(&o, "sha256", before.withdrawn[i].sha256);
        put(&o, "reason=%s\n", before.withdrawn[i].reason);
    }
    catalogue_free(&before);
    if (!ok) return 1;
    Catalogue check;
    if (o.over) return fprintf(stderr, "the index is over %d bytes\n", CATALOGUE_MAX_SIZE), 1;
    if (!catalogue_parse((const uint8_t *)text, o.used, address, &check, why, sizeof why))
        return fprintf(stderr, "the game would refuse this index: %s\n", why), 1;
    for (size_t i = 0; i < wanted_count; i++) {
        size_t k = 0;
        while (k < check.entries && strcmp(check.entry[k].id, wanted[i].id) != 0) k++;
        if (k == check.entries) fprintf(stderr, "needs: %s needs %s, which this index does not list\n", wanted[i].by, wanted[i].id);
    }
    free(wanted);
    const size_t entries = check.entries;
    const uint64_t serial = check.serial;
    catalogue_free(&check);
    FILE *f = fopen(out_path, "wb");
    if (f == NULL || fwrite(text, 1, o.used, f) != o.used || fclose(f) != 0) return fprintf(stderr, "%s: could not be written\n", out_path), 1;
    printf("%s: serial %" PRIu64 ", %zu mods\n", out_path, serial, entries);
    return 0;
}
