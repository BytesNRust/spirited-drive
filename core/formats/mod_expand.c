/* See mod_expand.h. The zip is untrusted: the names are cleaned as the check cleans them, and what comes out goes through the check again. */
#include "formats/mod_expand.h"

#include "formats/mod_check.h"
#include "formats/modpath.h"
#include "formats/patch.h"
#include "formats/sha256.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static int refuse(char *why, size_t cap, const char *format, ...) __attribute__((format(printf, 3, 4)));
static int refuse(char *why, size_t cap, const char *format, ...)
{
    if (why != NULL && cap > 0) {
        va_list ap;
        va_start(ap, format);
        vsnprintf(why, cap, format, ap);
        va_end(ap);
    }
    return 0;
}

typedef struct {
    FileSet files;     /* the new zip's: what the mod holds, its root left out */
    FileSet patches;   /* the zip's patches/ and files.ini: what the making reads and the new zip leaves out */
    uint64_t bytes;    /* of `files` */
} Making;

/* whether the set has `name`, in any case */
static int has(const FileSet *set, const char *name)
{
    for (size_t i = 0; i < set->count; i++)
        if (strcasecmp(set->file[i].name, name) == 0) return 1;
    return 0;
}

/* `data` (malloc'd, taken) into the new zip as `name`; the limits of a zip are kept as they are added, so nothing grows past them */
static int keep(Making *m, const char *name, uint8_t *data, size_t size, char *why, size_t cap)
{
    m->bytes += size;
    if (size > ZIP_MAX_FILE || m->bytes > ZIP_MAX_SIZE || m->files.count >= ZIP_MAX_ENTRIES)
        return free(data), refuse(why, cap, "the mod is too large once its files are made");
    if (!fileset_add_owned(&m->files, name, data, size)) return free(data), refuse(why, cap, "%s: the file cannot be made", name);
    return 1;
}

/* every file of the zip into the two sets, under the same name rules as the check's */
static int read_entries(const ZipArchive *z, const char *root, Making *m, char *why, size_t cap)
{
    const size_t r = strlen(root);
    for (size_t i = 0; i < z->count; i++) {
        const ZipEntry *e = &z->entries[i];
        char clean[ZIP_NAME_MAX + 1];
        if (!modpath_clean(e->name, clean, sizeof clean)) return refuse(why, cap, "%s: the name leaves the mod's folder", e->name);
        if (e->is_special) return refuse(why, cap, "%s is a link or a special file", e->name);
        if (e->is_dir || mod_file_kind(clean) == MOD_KIND_SKIP) continue;
        if (strncmp(clean, root, r) != 0 || clean[r] == '\0') return refuse(why, cap, "%s is outside the mod's folder", e->name);
        const char *rel = clean + r;
        FileSet *to = strcasecmp(rel, "files.ini") == 0 || strncasecmp(rel, "patches/", 8) == 0 ? &m->patches : &m->files;
        if (has(to, rel)) return refuse(why, cap, "%s and another entry are the same file", rel);
        uint8_t *data = NULL;
        size_t size = 0;
        const ZipResult got = zip_extract(z, i, &data, &size);
        if (got != ZIP_OK) return refuse(why, cap, "%s: %s", rel, zip_result_text(got));
        if (to == &m->files) {
            if (!keep(m, rel, data, size, why, cap)) return 0;
        } else if (!fileset_add_owned(to, rel, data, size)) {
            return free(data), refuse(why, cap, "%s: the file cannot be read", rel);
        }
    }
    return 1;
}

/* whether `path` is a safe relative path written the one way */
static int plain_path(const char *path)
{
    char clean[ZIP_NAME_MAX + 1];
    return modpath_clean(path, clean, sizeof clean) && strcmp(clean, path) == 0;
}

static int hash_ok(const char *hex) { return strlen(hex) == 64 && strspn(hex, "0123456789abcdef") == 64; }

/* one line of files.ini, its words in `w`: the target made and kept */
static int make_one(char *const w[], int words, Making *m, ModCdRead read, void *ctx, char *why, size_t cap)
{
    const int cd = words == 5 && strcmp(w[2], "cd") == 0, patched = words == 6 && strcmp(w[2], "patch") == 0;
    const char *target = w[0], *patch = patched ? w[3] : NULL, *from = cd ? w[3] : patched ? w[4] : "", *hash = cd ? w[4] : patched ? w[5] : "";
    if ((!cd && !patched) || strcmp(w[1], "=") != 0 || !plain_path(target) || !plain_path(from) || !hash_ok(hash) || strcasecmp(target, "mod.ini") == 0 ||
        strcasecmp(target, "files.ini") == 0 || strncasecmp(target, "patches/", 8) == 0 || (patched && strncmp(patch, "patches/", 8) != 0))
        return refuse(why, cap, "files.ini: the line of %.80s is not as it should be", target);
    if (has(&m->files, target)) return refuse(why, cap, "files.ini: %s is there twice", target);
    const SetFile *p = NULL;
    if (patched && (p = fileset_find(&m->patches, patch)) == NULL) return refuse(why, cap, "the mod has no %s", patch);
    if (read == NULL)
        return refuse(why, cap, "this mod needs files of your CD, and none is set up: run the game once to set it up, or give --data DIR");

    size_t size = 0;
    uint8_t *data = read(ctx, from, &size);
    if (data == NULL) return refuse(why, cap, "your CD has no %s, which this mod needs", from);
    Sha256 s;
    char got[65];
    sha256_init(&s);
    sha256_update(&s, data, size);
    sha256_hex(&s, got);
    if (strcmp(got, hash) != 0) return free(data), refuse(why, cap, "your CD's %s is not the one this mod was made from", from);
    if (patched) {
        uint8_t *made = NULL;
        size_t made_size = 0;
        char reason[128];
        const int ok = patch_apply(data, size, p->data, p->size, &made, &made_size, reason, sizeof reason);
        free(data);
        if (!ok) return refuse(why, cap, "%s: %s", patch, reason);
        data = made, size = made_size;
    }
    return keep(m, target, data, size, why, cap);
}

/* every line of files.ini; `text` is cut up in place */
static int make_listed(char *text, Making *m, ModCdRead read, void *ctx, char *why, size_t cap)
{
    for (char *line = text; line != NULL;) {
        char *next = strchr(line, '\n');
        if (next != NULL) *next++ = '\0';
        char *w[7];
        int words = 0;
        for (char *c = line; *c != '\0' && words < 7;) {
            c += strspn(c, " \t\r");
            if (*c == '\0' || (words == 0 && *c == '#')) break;
            w[words++] = c;
            c += strcspn(c, " \t\r");
            if (*c != '\0') *c++ = '\0';
        }
        if (words > 0 && words < 3) return refuse(why, cap, "files.ini: the line of %.80s is not as it should be", w[0]);
        if (words > 0 && !make_one(w, words, m, read, ctx, why, cap)) return 0;
        line = next;
    }
    return 1;
}

/* 1 when the card at the zip's root says format 2 */
static int format_two(const ZipArchive *z, const char *root)
{
    char card[ZIP_NAME_MAX + 16], clean[ZIP_NAME_MAX + 1];
    snprintf(card, sizeof card, "%smod.ini", root);
    for (size_t i = 0; i < z->count; i++) {
        if (!modpath_clean(z->entries[i].name, clean, sizeof clean) || strcasecmp(clean, card) != 0) continue;
        uint8_t *data = NULL;
        size_t size = 0;
        if (zip_extract(z, i, &data, &size) != ZIP_OK) return 0;
        ModInfo info;
        char reason[256];
        const int two = mod_ini_parse(data, size, &info, reason, sizeof reason) && info.format == 2;
        free(data);
        return two;
    }
    return 0;
}

int mod_expand(const uint8_t *zip, size_t size, ModCdRead read, void *ctx, uint8_t **out, size_t *out_size, char *why, size_t why_cap)
{
    *out = NULL, *out_size = 0;
    ZipArchive z;
    if (zip_open(zip, size, &z) != ZIP_OK) return 1;   /* the check says what is wrong with it */
    char root[ZIP_NAME_MAX + 1];
    if (!mod_zip_root(&z, root) || !format_two(&z, root)) return zip_close(&z), 1;

    Making m = { 0 };
    fileset_init(&m.files), fileset_init(&m.patches);
    int ok = read_entries(&z, root, &m, why, why_cap);
    zip_close(&z);
    const SetFile *list = NULL;
    for (size_t i = 0; i < m.patches.count; i++)
        if (strcasecmp(m.patches.file[i].name, "files.ini") == 0) list = &m.patches.file[i];
    if (ok && list != NULL) {
        char *text = malloc(list->size + 1);
        if (text == NULL) ok = refuse(why, why_cap, "out of memory");
        else if (list->size > MOD_TEXT_MAX || memchr(list->data, '\0', list->size) != NULL) ok = refuse(why, why_cap, "files.ini is not a text file of up to 1 MB");
        else {
            memcpy(text, list->data, list->size), text[list->size] = '\0';
            ok = make_listed(text, &m, read, ctx, why, why_cap);
        }
        free(text);
        if (ok && (*out = zip_write_stored(&m.files, out_size)) == NULL) ok = refuse(why, why_cap, "the mod is too large once its files are made");
    }
    fileset_free(&m.files), fileset_free(&m.patches);
    return ok;
}
