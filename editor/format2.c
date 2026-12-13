#include "format2.h"

#include "formats/patch.h"
#include "formats/zip.h"
#include "studio/fsio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LINE = 3 * PROVENANCE_PATH + 100, NOTES = FORMAT2_NOTES_MAX };

/* 1 when the mod.ini line `p` .. `end` sets `key` */
static int sets(const char *p, const char *end, const char *key)
{
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    const size_t n = strlen(key);
    if ((size_t)(end - p) < n || memcmp(p, key, n) != 0) return 0;
    for (p += n; p < end && (*p == ' ' || *p == '\t'); ++p) {}
    return p < end && *p == '=';
}

/* the card with format=2, `version` and `notes` in place of its own, into `out` */
static int card(const SetFile *ini, const char *version, const char *notes, FileSet *out)
{
    const size_t cap = ini->size + NOTES + 100;
    char *text = malloc(cap);
    if (text == NULL) return 0;
    const int has_notes = notes != NULL && notes[0] != '\0';
    size_t n = 0;
    const char *p = (const char *)ini->data, *const end = p + ini->size;
    while (p < end) {
        const char *eol = memchr(p, '\n', (size_t)(end - p));
        const char *next = eol != NULL ? eol + 1 : end;
        if (!sets(p, next, "format") && !(version != NULL && sets(p, next, "version")) && !(has_notes && sets(p, next, "notes"))) {
            memcpy(text + n, p, (size_t)(next - p));
            n += (size_t)(next - p);
        }
        p = next;
    }
    if (n > 0 && text[n - 1] != '\n') text[n++] = '\n';
    if (version != NULL) n += (size_t)snprintf(text + n, cap - n, "version=%s\n", version);
    n += (size_t)snprintf(text + n, cap - n, "format=2\n");
    if (has_notes) {
        const size_t from = n + sizeof "notes=" - 1;
        n += (size_t)snprintf(text + n, cap - n, "notes=%.*s\n", NOTES, notes);
        for (size_t i = from; i + 1 < n; ++i)   /* one line */
            if (text[i] == '\n' || text[i] == '\r') text[i] = ' ';
    }
    const int ok = fileset_add(out, "mod.ini", (const uint8_t *)text, n);
    free(text);
    return ok;
}

/* patches/<the file's name>.sdp; when another folder's file has that name (a track's day art: ETRACKFM and GTRACKFM), its whole path with '_' */
static void patch_name(const char *file, const FileSet *taken, char *name, size_t cap)
{
    const char *slash = strrchr(file, '/');
    snprintf(name, cap, "patches/%s.sdp", slash != NULL ? slash + 1 : file);
    if (fileset_find(taken, name) == NULL) return;
    snprintf(name, cap, "patches/%s.sdp", file);
    for (char *p = name + sizeof "patches/" - 1; (p = strchr(p, '/')) != NULL;) *p = '_';
}

/* the patch that makes `file` of the CD's file `row` names, added to `out`; its path there goes into `name` */
static int patch_of(const SetFile *file, const ProvenanceRow *row, const char *cd, FileSet *out, char *name, size_t name_cap, char *why, size_t why_cap)
{
    char path[1024];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    snprintf(path, sizeof path, "%s/%s", cd, row->cd_path);
    size_t base_size = 0, size = 0;
    uint8_t *base = fsio_read_file(path, &base_size, &err), *patch = NULL;
    if (base == NULL) return snprintf(why, why_cap, "%s cannot be read from the CD", row->cd_path), 0;
    patch_name(file->name, out, name, name_cap);
    int ok = patch_make(base, base_size, file->data, file->size, &patch, &size, why, why_cap);
    if (ok && !fileset_add(out, name, patch, size)) ok = (snprintf(why, why_cap, "%s: two patches of one name", name), 0);
    free(patch);
    free(base);
    return ok;
}

/* mod.ini first, then by name */
static int zip_order(const void *a, const void *b)
{
    const char *x = ((const SetFile *)a)->name, *y = ((const SetFile *)b)->name;
    const int xi = strcmp(x, "mod.ini") == 0, yi = strcmp(y, "mod.ini") == 0;
    return xi != yi ? yi - xi : strcmp(x, y);
}

int format2_zip(const FileSet *files, const ProvenanceTable *t, const char *cd, const char *version, const char *notes, uint8_t **zip, size_t *size, char *why,
                size_t why_cap)
{
    *zip = NULL;
    *size = 0;
    if (t->count != files->count) return snprintf(why, why_cap, "the table is not of these files"), 0;
    FileSet out;
    fileset_init(&out);
    const size_t list_cap = files->count * LINE + 1;
    char *list = malloc(list_cap);
    size_t n = 0;
    int ok = list != NULL, carded = 0;
    if (!ok) snprintf(why, why_cap, "out of memory");
    for (size_t i = 0; ok && i < files->count; ++i) {
        const SetFile *f = &files->file[i];
        const ProvenanceRow *r = &t->row[i];
        if (strcmp(f->name, "mod.ini") == 0) {
            ok = card(f, version, notes, &out);
            carded = ok;
            if (!ok) snprintf(why, why_cap, "out of memory");
        } else if (r->kind == PROVENANCE_OWN) {
            ok = fileset_add(&out, f->name, f->data, f->size);
            if (!ok) snprintf(why, why_cap, "%s cannot be added", f->name);
        } else if (r->kind == PROVENANCE_MISSING) {
            ok = (snprintf(why, why_cap, "%s is not on the CD", r->cd_path), 0);
        } else if (strchr(f->name, ' ') != NULL || strchr(r->cd_path, ' ') != NULL) {
            ok = (snprintf(why, why_cap, "%s: a file made from the CD cannot have a space in its name", f->name), 0);
        } else if (r->kind == PROVENANCE_CD) {
            n += (size_t)snprintf(list + n, list_cap - n, "%s = cd %s %s\n", f->name, r->cd_path, r->cd_sha);
        } else {
            char name[PROVENANCE_PATH + 16];
            ok = patch_of(f, r, cd, &out, name, sizeof name, why, why_cap);
            if (ok) n += (size_t)snprintf(list + n, list_cap - n, "%s = patch %s %s %s\n", f->name, name, r->cd_path, r->cd_sha);
        }
    }
    if (ok && !carded) ok = (snprintf(why, why_cap, "there is no mod.ini"), 0);
    if (ok && n > 0 && !fileset_add(&out, "files.ini", (const uint8_t *)list, n)) ok = (snprintf(why, why_cap, "out of memory"), 0);
    if (ok) {
        qsort(out.file, out.count, sizeof *out.file, zip_order);
        *zip = zip_write_stored(&out, size);
        if (*zip == NULL) ok = (snprintf(why, why_cap, "the files do not fit a zip the game reads"), 0);
    }
    free(list);
    fileset_free(&out);
    return ok;
}

int format2_is_shared(const char *build_dir, const char *name)
{
    const size_t n = strlen(name);
    if (n < 5 || strcmp(name + n - 4, ".zip") != 0) return 0;
    for (size_t i = 1; i + 5 < n; ++i) {
        if (name[i] != '-') continue;
        char path[1600];
        if (snprintf(path, sizeof path, "%s/%.*s.zip", build_dir, (int)i, name) >= (int)sizeof path) continue;
        if (fsio_exists(path)) return 1;
    }
    return 0;
}
