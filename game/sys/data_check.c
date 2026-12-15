/* port: see data_check.h. */
#include "game/sys/data_check.h"

#include "formats/path_case.h"
#include "game/sys/exe_builds.h"
#include "formats/sha256.h"
#include "iso/iso9660.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include "file_stat64.h"

static int find_path(const char *dir, const char *rel, char *out, size_t out_size) { return path_find_case(dir, rel, out, out_size); }

int data_find_file(const char *dir, const char *rel, char *out, size_t out_size) { return path_find_case(dir, rel, out, out_size); }

static int hash_file(const char *path, char hex[65], int64_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    Sha256 s;
    sha256_init(&s);
    unsigned char buf[65536];
    int64_t total = 0;
    for (size_t n = fread(buf, 1, sizeof buf, f); n > 0; n = fread(buf, 1, sizeof buf, f)) sha256_update(&s, buf, n), total += (int64_t)n;
    const int ok = !ferror(f);
    fclose(f);
    sha256_hex(&s, hex);
    *size = total;
    return ok;
}

static int is_dir(const char *path)
{
    TNFS_STAT st;
    return tnfs_stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* the folder under `dir` that holds the first file, `dir` itself when it does; "" when none */
static void find_root(const char *dir, const char *first, char root[1024])
{
    char probe[1024];
    root[0] = '\0';
    if (find_path(dir, first, probe, sizeof probe)) {
        snprintf(root, 1024, "%s", dir);
        return;
    }
    DIR *d = opendir(dir);
    if (d == NULL) return;
    for (struct dirent *e = readdir(d); e != NULL && root[0] == '\0'; e = readdir(d)) {
        char sub[1024];
        if (e->d_name[0] == '.' || snprintf(sub, sizeof sub, "%s/%s", dir, e->d_name) >= (int)sizeof sub || !is_dir(sub)) continue;
        if (find_path(sub, first, probe, sizeof probe)) snprintf(root, 1024, "%s", sub);
    }
    closedir(d);
}

int data_check_against(const char *dir, const DataFile *files, int count, DataCheck *out)
{
    DataCheck r = { count, 0, 0, 0, { 0 }, 0, 0 };
    if (dir != NULL && count > 0) find_root(dir, files[0].path, r.root);
    r.found = r.root[0] != '\0';
    for (int i = 0; i < count; i++) {
        char path[1024], hex[65];
        int64_t size = 0;
        if (r.root[0] == '\0' || !find_path(r.root, files[i].path, path, sizeof path) || !hash_file(path, hex, &size)) r.missing++;
        else if (!data_file_matches(&files[i], size, hex)) r.different++, r.first_different |= i == 0;
        else r.matched++;
    }
    if (out != NULL) *out = r;
    return r.matched == count && count > 0;
}

int data_file_matches(const DataFile *f, int64_t size, const char *sha256_hex)
{
    if (size == f->size && strcmp(sha256_hex, f->sha256) == 0) return 1;
    return strcmp(f->path, "NFS_WIN.EXE") == 0 && exe_build_find((long)size, sha256_hex) != NULL;
}

int data_can_use_anyway(const DataCheck *c) { return c != NULL && c->found && !c->first_different; }

int data_reject_kind(const DataCheck *c)
{
    if (c == NULL) return DATA_REJECT_NONE;
    if (c->first_different) return DATA_REJECT_EXE;
    if (c->different > 0) return DATA_REJECT_DIFFERENT;
    return c->missing > 0 ? DATA_REJECT_MISSING : DATA_REJECT_NONE;
}

int data_check(const char *dir, DataCheck *out) { return data_check_against(dir, DATA_MANIFEST, DATA_MANIFEST_COUNT, out); }

/* port (ISO): the same check inside an image. The folder that holds the files is the image's root or one folder under it. */
static int iso_has(IsoImage *iso, const char *root, const char *rel, IsoEntry *e)
{
    char path[1100];
    if (snprintf(path, sizeof path, "%s%s%s", root, root[0] != '\0' ? "/" : "", rel) >= (int)sizeof path) return 0;
    return iso_stat(iso, path, e) && !e->is_dir;
}

static int iso_find_root(IsoImage *iso, const char *first, char root[1024])
{
    IsoEntry e;
    root[0] = '\0';
    if (iso_has(iso, "", first, &e)) return 1;
    const int n = iso_list(iso, "", NULL, 0);
    IsoEntry *top = n > 0 ? malloc((size_t)n * sizeof *top) : NULL;
    int found = 0;
    if (top != NULL && iso_list(iso, "", top, n) == n) {
        for (int i = 0; i < n && !found; i++)
            if (top[i].is_dir && iso_has(iso, top[i].name, first, &e)) snprintf(root, 1024, "%s", top[i].name), found = 1;
    }
    free(top);
    return found;
}

static int iso_hash(IsoImage *iso, const IsoEntry *e, char hex[65])
{
    Sha256 s;
    sha256_init(&s);
    static unsigned char buf[65536];
    int64_t off = 0;
    while (off < (int64_t)e->size) {
        const int64_t n = iso_read(iso, e, off, buf, sizeof buf);
        if (n <= 0) return 0;
        sha256_update(&s, buf, (size_t)n);
        off += n;
    }
    sha256_hex(&s, hex);
    return 1;
}

int data_check_iso_against(const char *iso_path, const DataFile *files, int count, DataCheck *out)
{
    DataCheck r = { count, 0, 0, 0, { 0 }, 0, 0 };
    IsoImage *iso = iso_path != NULL ? iso_open(iso_path, NULL, 0) : NULL;
    if (iso != NULL && count > 0) r.found = iso_find_root(iso, files[0].path, r.root);
    for (int i = 0; i < count; i++) {
        IsoEntry e;
        char hex[65];
        if (iso == NULL || !r.found || !iso_has(iso, r.root, files[i].path, &e) || !iso_hash(iso, &e, hex)) r.missing++;
        else if (!data_file_matches(&files[i], (int64_t)e.size, hex)) r.different++, r.first_different |= i == 0;
        else r.matched++;
    }
    iso_close(iso);
    if (out != NULL) *out = r;
    return r.matched == count && count > 0;
}

int data_check_iso(const char *iso_path, DataCheck *out) { return data_check_iso_against(iso_path, DATA_MANIFEST, DATA_MANIFEST_COUNT, out); }

int data_is_iso_path(const char *path)
{
    const size_t n = path != NULL ? strlen(path) : 0;
    return n > 4 && strcasecmp(path + n - 4, ".iso") == 0;
}

int data_iso_readable(const char *iso_path, char *err, size_t err_cap)
{
    IsoImage *iso = iso_open(iso_path, err, err_cap);
    iso_close(iso);
    return iso != NULL;
}

/* the file that says the player chose this copy knowing some of its files differ ("Use it anyway") */
#define ACCEPTED_FILE ".accepted"

int data_mark_accepted(const char *dir, const DataCheck *c)
{
    char path[1100];
    if (dir == NULL || snprintf(path, sizeof path, "%s/" ACCEPTED_FILE, dir) >= (int)sizeof path) return 0;
    FILE *f = fopen(path, "w");
    if (f == NULL) return 0;
    fprintf(f, "accepted: %d of %d key files as in the manifest, %d missing, %d different\n", c != NULL ? c->matched : 0, c != NULL ? c->total : 0,
            c != NULL ? c->missing : 0, c != NULL ? c->different : 0);
    return fclose(f) == 0;
}

int data_looks_installed(const char *dir)
{
    char path[1100];
    TNFS_STAT st;
    if (dir == NULL || DATA_MANIFEST_COUNT <= 0) return 0;
    if (!find_path(dir, DATA_MANIFEST[0].path, path, sizeof path) || tnfs_stat(path, &st) != 0) return 0;
    if ((int64_t)st.st_size == DATA_MANIFEST[0].size) return 1;
    snprintf(path, sizeof path, "%s/" ACCEPTED_FILE, dir);   /* a different first file, but the player accepted this copy */
    return tnfs_stat(path, &st) == 0;
}
