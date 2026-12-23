/* The catalogue's index.txt from a folder of zips (docs/modding/catalogue.md). Every entry's fields come from the zip's mod.ini and its
 * bytes; the serial is one more than the previous index's, whose withdrawals are kept. The text is read back with the game's own reader
 * before it is written, and nothing is written when a zip is refused. The index is not signed here.
 *
 * usage: catalogue_index FOLDER ADDRESS [--previous index.txt] [--date YYYY-MM-DD] [--out index.txt]
 *   ADDRESS: https://github.com/<owner>/<repository>/releases/download/; each zip is published in the release <id>-<version> */
#include "core/catalogue/catalogue_index.h"
#include "formats/mod_check.h"
#include "formats/sha256.h"
#include "formats/zip.h"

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

static void put_sha256(Out *o, const uint8_t sha[32])
{
    put(o, "sha256=");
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

/* The zip's mod.ini into `info`, and whether it needs the CD: 0 with the reason in `why` */
static int card_read(const uint8_t *data, size_t size, ModInfo *info, int *requires_cd, char *why, size_t why_cap)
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
                free(text);
                if (ok) *requires_cd = takes_from_cd(&z, root);
            }
            break;
        }
    }
    zip_close(&z);
    return ok;
}

static int entry_put(Out *o, const char *folder, const char *file, const char *address)
{
    static const char *const TYPES[] = { "tweak", "car", "track" };
    char path[4096], why[200];
    snprintf(path, sizeof path, "%s/%s", folder, file);
    size_t size = 0;
    uint8_t *data = file_read(path, (size_t)256 << 20, &size);
    if (data == NULL) return fprintf(stderr, "%s: could not be read (256 MB at most)\n", file), 0;
    ModInfo info;
    int requires_cd = 0, ok = card_read(data, size, &info, &requires_cd, why, sizeof why);
    if (!ok) fprintf(stderr, "%s: %s\n", file, why);
    else if (info.author[0] == '\0') ok = 0, fprintf(stderr, "%s: mod.ini has no author=\n", file);
    else if (!mod_ini_licence_listed(info.licence)) ok = 0, fprintf(stderr, "%s: mod.ini has no licence= the catalogue takes\n", file);
    if (ok) {
        Sha256 s;
        uint8_t sha[32];
        sha256_init(&s);
        sha256_update(&s, data, size);
        sha256_digest(&s, sha);
        put(o, "\n[entry]\nid=%s\nname=%s\ntype=%s\nversion=%s\nformat=%d\nauthor=%s\nlicence=%s\n", info.id, info.name, TYPES[info.type],
            info.version, info.format, info.author, info.licence);
        if (info.description[0] != '\0') put(o, "description=%s\n", info.description);
        put(o, "requires_cd=%s\nurl=%s%s-%s/%s\nsize=%zu\n", requires_cd ? "yes" : "no", address, info.id, info.version, file, size);
        put_sha256(o, sha);
        if (info.format == 1 && info.type != MOD_TYPE_TWEAK)
            fprintf(stderr, "warning: %s is format 1: it carries its files as they are, so publish it only if none comes from a CD\n", file);
    }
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
    const char *folder = NULL, *address = NULL, *previous = NULL, *date = NULL, *out_path = "index.txt";
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--previous") == 0 && i + 1 < argc) previous = argv[++i];
        else if (strcmp(argv[i], "--date") == 0 && i + 1 < argc) date = argv[++i];
        else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) out_path = argv[++i];
        else if (folder == NULL) folder = argv[i];
        else if (address == NULL) address = argv[i];
        else folder = NULL, i = argc;
    }
    if (folder == NULL || address == NULL || !catalogue_address_ok(address)) {
        fprintf(stderr, "usage: catalogue_index FOLDER https://github.com/<owner>/<repository>/releases/download/ "
                        "[--previous index.txt] [--date YYYY-MM-DD] [--out index.txt]\n");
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
        ok = entry_put(&o, folder, names[i], address) && ok;   /* every refused zip is named, not only the first */
        free(names[i]);
    }
    free(names);
    for (size_t i = 0; i < before.withdrawals; i++) {
        put(&o, "\n[withdrawn]\nid=%s\n", before.withdrawn[i].id);
        put_sha256(&o, before.withdrawn[i].sha256);
        put(&o, "reason=%s\n", before.withdrawn[i].reason);
    }
    catalogue_free(&before);
    if (!ok) return 1;
    Catalogue check;
    if (o.over) return fprintf(stderr, "the index is over %d bytes\n", CATALOGUE_MAX_SIZE), 1;
    if (!catalogue_parse((const uint8_t *)text, o.used, address, &check, why, sizeof why))
        return fprintf(stderr, "the game would refuse this index: %s\n", why), 1;
    const size_t entries = check.entries;
    const uint64_t serial = check.serial;
    catalogue_free(&check);
    FILE *f = fopen(out_path, "wb");
    if (f == NULL || fwrite(text, 1, o.used, f) != o.used || fclose(f) != 0) return fprintf(stderr, "%s: could not be written\n", out_path), 1;
    printf("%s: serial %" PRIu64 ", %zu mods\n", out_path, serial, entries);
    return 0;
}
