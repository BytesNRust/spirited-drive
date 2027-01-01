/* The game's fingerprints a tweak was made from (studio/base.txt), and the Apply that leaves the repo's own changes alone, all or nothing (tweak.h). */
#include "tweak_internal.h"
#include "studio/fsio.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* ---- the game's fingerprints and Apply that skips the repo's own changes ---- */

enum { REL_MAX = 400 };

typedef struct {
    char rel[REL_MAX][TWEAK_NAME];
    int count;
} Rels;

static void rels_add(Rels *r, const char *rel)
{
    if (r->count < REL_MAX) snprintf(r->rel[r->count++], TWEAK_NAME, "%s", rel);
}

static void rels_files(Rels *r, const char *dir, const char *sub, const char *ext)   /* sub/<file>.ext */
{
    char path[PATH];
    snprintf(path, sizeof path, "%s/%s", dir, sub);
    DIR *d = opendir(path);
    for (struct dirent *e; d != NULL && (e = readdir(d)) != NULL;) {
        char rel[TWEAK_NAME];
        if (!tweak_has_extension(e->d_name, ext) || snprintf(rel, sizeof rel, "%s/%s", sub, e->d_name) >= (int)sizeof rel) continue;
        rels_add(r, rel);
    }
    if (d != NULL) closedir(d);
}

/* every file of the tweak that Apply reads: the objects' folders below car_masks, dash_masks, track_masks, and track_light's files */
static void rels_of(const char *dir, Rels *r)
{
    static const char *const SUBS[] = { "car_masks", "dash_masks", "track_masks" };
    memset(r, 0, sizeof *r);
    for (int i = 0; i < 3; ++i) {
        char path[PATH];
        snprintf(path, sizeof path, "%s/%s", dir, SUBS[i]);
        DIR *d = opendir(path);
        for (struct dirent *e; d != NULL && (e = readdir(d)) != NULL;) {
            char sub[TWEAK_NAME];
            if (e->d_name[0] == '.' || snprintf(sub, sizeof sub, "%s/%s", SUBS[i], e->d_name) >= (int)sizeof sub) continue;
            rels_files(r, dir, sub, ".png");
        }
        if (d != NULL) closedir(d);
    }
    rels_files(r, dir, "track_light", ".txt");
    for (int i = 0; i < CAR_FILES; ++i) rels_files(r, dir, TWEAK_CAR_FILE[i].sub, ".txt");
}

static int fingerprint(const char *path, unsigned long long *out)   /* FNV-1a 64 of the file; 0 when it is not there */
{
    ExchangeError err;
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, &err);
    if (data == NULL) return 0;
    unsigned long long h = 1469598103934665603ULL;
    for (size_t i = 0; i < size; ++i) h = (h ^ data[i]) * 1099511628211ULL;
    free(data);
    *out = h;
    return 1;
}

int tweak_base_write(const char *dir, const char *base_data, char *why, size_t cap)
{
    char path[PATH], body[REL_MAX * (TWEAK_NAME + 24)];
    struct stat st;
    snprintf(path, sizeof path, "%s/studio/base.txt", dir);
    if (stat(path, &st) == 0) return 1;
    static Rels rels;
    rels_of(dir, &rels);
    size_t n = 0;
    body[0] = '\0';
    for (int i = 0; i < rels.count && n + TWEAK_NAME + 24 < sizeof body; ++i) {
        char file[PATH];
        unsigned long long h;
        snprintf(file, sizeof file, "%s/%s", base_data, rels.rel[i]);
        if (fingerprint(file, &h)) n += (size_t)snprintf(body + n, sizeof body - n, "%s\t%016llx\n", rels.rel[i], h);
        else n += (size_t)snprintf(body + n, sizeof body - n, "%s\t-\n", rels.rel[i]);
    }
    if (!tweak_write_text(path, body)) return tweak_say(why, cap, "cannot write %s%s", path, "");
    return 1;
}

/* the fingerprint studio/base.txt has for `rel`: 1 with it in `h`, 2 when the game had no such file, 0 when the file says nothing about it */
static int base_of(const char *text, const char *rel, unsigned long long *h)
{
    const size_t n = strlen(rel);
    for (const char *line = text; line != NULL && *line != '\0'; line = strchr(line, '\n') != NULL ? strchr(line, '\n') + 1 : NULL) {
        if (strncmp(line, rel, n) != 0 || line[n] != '\t') continue;
        if (line[n + 1] == '-') return 2;
        *h = strtoull(line + n + 1, NULL, 16);
        return 1;
    }
    return 0;
}

/* marks the items of `s` whose repo copy is neither the base's nor... (the item is changed or new against the repo, and the repo's file is not the one the tweak was made from) */
void tweak_mark_own(const char *dir, const char *repo_data, TweakStatus *s)
{
    char path[PATH];
    snprintf(path, sizeof path, "%s/studio/base.txt", dir);
    char *base = tweak_read_text(path);
    if (base == NULL) return;
    for (int i = 0; i < s->count; ++i) {
        TweakFile *f = &s->item[i];
        unsigned long long was, now;
        char repo[PATH];
        if (f->state == TWEAK_SAME || strcmp(f->file, "colors") == 0) continue;
        snprintf(repo, sizeof repo, "%s/%s", repo_data, f->file);
        const int known = base_of(base, f->file, &was);
        if (known == 0 || !fingerprint(repo, &now)) continue;   /* nothing known, or the repo has no such file: nothing of its own */
        if (known == 2 || now != was) f->own = 1, ++s->own;
    }
    free(base);
}

int tweak_copy_one(const char *from, const char *to)
{
    ExchangeError err;
    size_t size = 0;
    uint8_t *data = fsio_read_file(from, &size, &err);
    const int ok = data != NULL && fsio_write_file(to, data, size, 1, &err);
    free(data);
    return ok;
}

static int apply_inner(const char *dir, const char *repo_data, TweakApplied *out, char *why, size_t cap)
{
    static TweakStatus status;
    if (!tweak_status(dir, repo_data, &status, why, cap)) return 0;
    if (status.own == 0) {
        if (!tweak_apply(dir, repo_data, out, why, cap)) return 0;
        char base[PATH];
        snprintf(base, sizeof base, "%s/studio/base.txt", dir);
        remove(base);   /* the repo is the tweak's now: the next base is the repo as it is then */
        return 1;
    }
    char tmp[PATH];
    snprintf(tmp, sizeof tmp, "%s/tweak-skip-XXXXXX", fsio_temp_dir());
    if (mkdtemp(tmp) == NULL) return tweak_say(why, cap, "cannot make a folder to apply from in %s%s", tmp, "");
    int ok = 1;
    static const char *const KEEP[] = { "studio/target.txt", "studio/paints.txt" };
    for (int i = 0; i < 2 && ok; ++i) {
        char from[PATH], to[PATH];
        struct stat st;
        snprintf(from, sizeof from, "%s/%s", dir, KEEP[i]);
        snprintf(to, sizeof to, "%s/%s", tmp, KEEP[i]);
        if (stat(from, &st) == 0) ok = tweak_copy_one(from, to);
    }
    for (int i = 0; i < status.count && ok; ++i) {
        char from[PATH], to[PATH];
        if (status.item[i].own || strcmp(status.item[i].file, "colors") == 0) continue;
        char name[TWEAK_NAME];
        snprintf(name, sizeof name, "%s", status.item[i].file);
        if (status.item[i].state == TWEAK_REMOVED) {   /* nothing of its own in the tweak: the emptied PSD says it */
            const char *base = strrchr(name, '/');
            char psd[TWEAK_NAME];
            snprintf(psd, sizeof psd, "studio/psd/%.*s.psd", (int)strlen(base != NULL ? base + 1 : name) - 4, base != NULL ? base + 1 : name);
            snprintf(name, sizeof name, "%s", psd);
        }
        snprintf(from, sizeof from, "%s/%s", dir, name);
        snprintf(to, sizeof to, "%s/%s", tmp, name);
        ok = tweak_copy_one(from, to);
    }
    if (!ok) tweak_say(why, cap, "cannot copy the tweak's files to apply them%s%s", "", "");
    else ok = tweak_apply(tmp, repo_data, out, why, cap);
    fsio_remove_tree(tmp);
    if (ok) out->skipped = status.own;
    return ok;
}

/* ---- all or nothing ---- */

typedef struct {
    char path[PATH];
    uint8_t *data;   /* the file as the repo had it; NULL when it was not there */
    size_t size;
} Backup;

int tweak_apply_skipping(const char *dir, const char *repo_data, TweakApplied *out, char *why, size_t cap)
{
    static TweakStatus status;
    if (!tweak_status(dir, repo_data, &status, why, cap)) return 0;
    /* what Apply may write, kept as it is now: a failure anywhere puts every one of them back */
    Backup *kept = calloc((size_t)status.count + 1, sizeof *kept);
    if (kept == NULL) return tweak_say(why, cap, "out of memory%s%s", "", "");
    int n = 0;
    for (int i = 0; i < status.count; ++i) {
        if (status.item[i].state == TWEAK_SAME || status.item[i].own) continue;
        if (strcmp(status.item[i].file, "colors") == 0) tweak_table_path(repo_data, kept[n].path, sizeof kept[n].path);
        else snprintf(kept[n].path, sizeof kept[n].path, "%s/%s", repo_data, status.item[i].file);
        ExchangeError err;
        kept[n].data = fsio_read_file(kept[n].path, &kept[n].size, &err);
        ++n;
    }
    const int ok = apply_inner(dir, repo_data, out, why, cap);
    if (!ok) {
        int bad = 0;
        for (int i = 0; i < n; ++i) {
            ExchangeError err;
            size_t now_size = 0;
            uint8_t *now = fsio_read_file(kept[i].path, &now_size, &err);
            const int untouched = kept[i].data != NULL ? now != NULL && now_size == kept[i].size && memcmp(now, kept[i].data, now_size) == 0 : now == NULL;
            free(now);
            if (untouched) continue;   /* the write that failed never changed it */
            if (kept[i].data != NULL) bad += !fsio_write_file(kept[i].path, kept[i].data, kept[i].size, 1, &err);
            else remove(kept[i].path);
        }
        if (why != NULL && cap > 0) {
            const size_t used = strlen(why);
            snprintf(why + used, cap - used, bad == 0 ? " (nothing was written: the repo is as it was)" : " (%d files could not be put back: check the repo)", bad);
        }
    }
    for (int i = 0; i < n; ++i) free(kept[i].data);
    free(kept);
    return ok;
}
