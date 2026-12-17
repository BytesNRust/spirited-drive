#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include "project_files.h"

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
