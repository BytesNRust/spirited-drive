#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include "project_files.h"

#include "studio/fsio.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

typedef struct {
    ProjectFile *item;
    int count, cap;
} List;

static int push(List *l, const char *path, int depth, int is_dir)
{
    if (l->count == l->cap) {
        const int cap = l->cap > 0 ? l->cap * 2 : 128;
        ProjectFile *item = (ProjectFile *)realloc(l->item, (size_t)cap * sizeof *item);
        if (item == NULL) return 0;
        l->item = item, l->cap = cap;
    }
    ProjectFile *f = &l->item[l->count++];
    snprintf(f->path, sizeof f->path, "%s", path);
    f->depth = depth, f->is_dir = is_dir;
    return 1;
}

/* what lies in `root`/`rel` ("" for the root) into `l`; a link is not followed, a path too long for the list is left out */
static int walk(List *l, const char *root, const char *rel, int depth)
{
    char dir[2048];
    snprintf(dir, sizeof dir, "%s%s%s", root, rel[0] != '\0' ? "/" : "", rel);
    DIR *d = opendir(dir);
    if (d == NULL) return 0;
    int ok = 1;
    for (struct dirent *e; ok && (e = readdir(d)) != NULL;) {
        if (e->d_name[0] == '.') continue;
        if (depth == 0 && (strcmp(e->d_name, "build") == 0 || strcmp(e->d_name, "studio") == 0)) continue;
        char path[PROJECT_FILES_PATH], full[2048];
        if (snprintf(path, sizeof path, "%s%s%s", rel, rel[0] != '\0' ? "/" : "", e->d_name) >= (int)sizeof path) continue;
        struct stat st;
        snprintf(full, sizeof full, "%s/%s", root, path);
        if (lstat(full, &st) != 0 || (!S_ISDIR(st.st_mode) && !S_ISREG(st.st_mode))) continue;
        const int is_dir = S_ISDIR(st.st_mode) != 0;
        ok = push(l, path, depth, is_dir);
        if (ok && is_dir) walk(l, root, path, depth + 1);   /* a folder that cannot be read shows empty */
    }
    closedir(d);
    return ok;
}

/* byte order, with '/' before every other byte: a folder's content comes right after it, before "name.ext" beside it */
static int by_path(const void *a, const void *b)
{
    const unsigned char *x = (const unsigned char *)((const ProjectFile *)a)->path, *y = (const unsigned char *)((const ProjectFile *)b)->path;
    while (*x != '\0' && *x == *y) ++x, ++y;
    const int p = *x == '/' ? 1 : *x == '\0' ? 0 : *x + 1, q = *y == '/' ? 1 : *y == '\0' ? 0 : *y + 1;
    return p - q;
}

int project_files_may_open(const char *path)
{
    static const char *const DATA[] = { "png", "psd", "jpg", "jpeg", "bmp", "tga", "gif", "tif", "tiff", "webp", "wav", "ogg", "mp3", "flac",
                                        "txt", "md", "ini", "cfg", "tsv", "csv", "json", "obj", "mtl", "blend" };
    const char *slash = strrchr(path, '/'), *dot = strrchr(slash != NULL ? slash + 1 : path, '.');
    if (dot == NULL) return 0;
    for (size_t i = 0; i < sizeof DATA / sizeof DATA[0]; ++i)
        if (strcasecmp(dot + 1, DATA[i]) == 0) return 1;
    return 0;
}

int project_files_origin(const ProvenanceRow *rows, size_t n, char (*const cd)[PROVENANCE_PATH], size_t cds, const char *path)
{
    for (size_t i = 0; i < n; ++i)
        if (strcmp(rows[i].path, path) == 0) return rows[i].kind == PROVENANCE_PATCHED ? PROJECT_ORIGIN_CHANGED : rows[i].kind == PROVENANCE_OWN ? PROJECT_ORIGIN_YOURS : PROJECT_ORIGIN_NONE;
    for (size_t i = 0; i < cds; ++i)
        if (strcmp(cd[i], path) == 0) return PROJECT_ORIGIN_CD;
    return PROJECT_ORIGIN_NONE;
}

/* the whole of `path`, malloc'ed; NULL when it cannot be read */
static uint8_t *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    uint8_t *data = NULL;
    size_t n = 0, cap = 0;
    int ok = 1;
    for (;;) {
        if (n == cap) {
            uint8_t *bigger = (uint8_t *)realloc(data, cap = cap > 0 ? cap * 2 : 1 << 16);
            if (bigger == NULL) { ok = 0; break; }
            data = bigger;
        }
        const size_t got = fread(data + n, 1, cap - n, f);
        n += got;
        if (got == 0) break;
    }
    ok = ok && !ferror(f);
    fclose(f);
    if (!ok) { free(data); return NULL; }
    *len = n;
    return data;
}

/* `path`, or the first of name.2.ext, name.3.ext... that is free: a copy kept earlier stays */
static void free_name(const char *path, char *out, size_t cap)
{
    const char *const slash = strrchr(path, '/'), *const dot = strrchr(path, '.');
    const int stem = dot != NULL && (slash == NULL || dot > slash + 1) ? (int)(dot - path) : (int)strlen(path);
    struct stat st;
    snprintf(out, cap, "%s", path);
    for (int n = 2; stat(out, &st) == 0; n++) snprintf(out, cap, "%.*s.%d%s", stem, path, n, path + stem);
}

int project_files_revert(const char *mine, const char *game, const char *backup, char *why, size_t why_cap)
{
    size_t new_len = 0, old_len = 0;
    uint8_t *new_data = slurp(game, &new_len), *old_data = slurp(mine, &old_len);
    ExchangeError err;
    memset(&err, 0, sizeof err);
    int ok = 0;
    if (new_data == NULL) snprintf(why, why_cap, "cannot read the game's file %s", game);
    else if (old_data == NULL) snprintf(why, why_cap, "cannot read %s", mine);
    else {
        char dir[2048];
        free_name(backup, dir, sizeof dir);
        char keep[2048];
        memcpy(keep, dir, sizeof keep);
        for (char *s = strchr(dir + 1, '/'); s != NULL; s = strchr(s + 1, '/')) {
            *s = '\0';
            mkdir(dir, 0755);   /* there already for most */
            *s = '/';
        }
        ok = fsio_write_atomic(keep, old_data, old_len, &err) && fsio_write_atomic(mine, new_data, new_len, &err);
        if (!ok) snprintf(why, why_cap, "%s", err.message);
    }
    free(new_data), free(old_data);
    return ok;
}

int project_files_list(const char *dir, ProjectFile *out, int cap)
{
    List l = { NULL, 0, 0 };
    if (!walk(&l, dir, "", 0)) {
        free(l.item);
        return -1;
    }
    if (l.count > 0) qsort(l.item, (size_t)l.count, sizeof *l.item, by_path);
    const int n = l.count, take = n < cap ? n : cap;
    if (take > 0) memcpy(out, l.item, (size_t)take * sizeof *out);
    free(l.item);
    return n;
}
