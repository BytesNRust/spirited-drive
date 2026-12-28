/* See duplicate.h. */
#include "duplicate.h"
#include "aw6_import.h"
#include "track_kit_project.h"

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "car_new_kit.h"
#include "formats/mod_ini.h"
#include "workspace.h"
#include "studio/fsio.h"

#define NAME_TAIL " (copy)"

static int refuse(char *why, size_t cap, const char *what, const char *detail)
{
    snprintf(why, cap, "%s%s%s", what, detail[0] != '\0' ? ": " : "", detail);
    return 0;
}

static int has(const char *dir, const char *rel)
{
    char path[PATH_MAX];
    struct stat st;
    return snprintf(path, sizeof path, "%s/%s", dir, rel) < (int)sizeof path && lstat(path, &st) == 0;
}

static int copy_file(const char *from, const char *to)
{
    FILE *in = fopen(from, "rb"), *out = in != NULL ? fopen(to, "wb") : NULL;
    int ok = out != NULL;
    char chunk[65536];
    size_t n;
    while (ok && (n = fread(chunk, 1, sizeof chunk, in)) > 0) ok = fwrite(chunk, 1, n, out) == n;
    if (in != NULL) ok = !ferror(in) && ok, fclose(in);
    if (out != NULL) ok = fclose(out) == 0 && ok;
    return ok;
}

/* left behind: what the build writes and what a Check or a test drive recorded of the source */
static int left_behind(const char *rel)
{
    return strcmp(rel, "build") == 0 || strcmp(rel, "studio/check.ini") == 0 || strcmp(rel, "studio/state.ini") == 0 ||
           strcmp(rel, ".unsaved") == 0;
}

/* <src>/<rel> into <dst>/<rel>, symbolic links skipped; 1, or 0 with errno */
static int copy_tree(const char *src, const char *dst, const char *rel)
{
    char from[PATH_MAX], to[PATH_MAX], sub[PATH_MAX];
    if (snprintf(from, sizeof from, "%s/%s", src, rel) >= (int)sizeof from || snprintf(to, sizeof to, "%s/%s", dst, rel) >= (int)sizeof to) {
        errno = ENAMETOOLONG;
        return 0;
    }
    struct stat st;
    if (lstat(from, &st) != 0) return 0;
    if (S_ISREG(st.st_mode)) return copy_file(from, to);
    if (!S_ISDIR(st.st_mode)) return 1;
    if (rel[0] != '\0' && mkdir(to, 0755) != 0) return 0;
    DIR *d = opendir(from);
    if (d == NULL) return 0;
    int ok = 1;
    for (struct dirent *e; ok && (e = readdir(d)) != NULL;) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        if (snprintf(sub, sizeof sub, "%s%s%s", rel, rel[0] != '\0' ? "/" : "", e->d_name) >= (int)sizeof sub) errno = ENAMETOOLONG, ok = 0;
        else if (!left_behind(sub)) ok = copy_tree(src, dst, sub);
    }
    closedir(d);
    return ok;
}

/* the value of `key` in the text, "" when it has none */
static void value_of(const char *ini, const char *key, char *out, size_t cap)
{
    const size_t n = strlen(key);
    out[0] = '\0';
    for (const char *line = ini; line != NULL && *line != '\0'; line = strchr(line, '\n'), line = line != NULL ? line + 1 : NULL)
        if (strncmp(line, key, n) == 0 && line[n] == '=') {
            snprintf(out, cap, "%.*s", (int)strcspn(line + n + 1, "\r\n"), line + n + 1);
            return;
        }
}

/* the file again with the lines of these keys saying their new values (a key it did not have is added), everything else as it was; a key said again is dropped, so each is written once and `cap` holds */
static int rewrite(const char *path, const char *const *keys, const char *const *values, int n, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *ini = fsio_read_file(path, &size, &err);
    if (ini == NULL) return refuse(why, why_cap, err.message, "");
    ini[size] = '\0';
    size_t cap = size + 2;
    for (int k = 0; k < n; ++k) cap += strlen(keys[k]) + strlen(values[k]) + 3;
    char *text = malloc(cap);
    if (text == NULL) {
        free(ini);
        return refuse(why, why_cap, "out of memory", "");
    }
    size_t len = 0;
    unsigned done = 0;
    for (const char *line = (const char *)ini; *line != '\0';) {
        const char *end = strchr(line, '\n');
        const size_t whole = end != NULL ? (size_t)(end + 1 - line) : strlen(line);
        int k = 0;
        while (k < n && !(strncmp(line, keys[k], strlen(keys[k])) == 0 && line[strlen(keys[k])] == '=')) k++;
        if (k < n && !(done & (1u << k))) len += (size_t)snprintf(text + len, cap - len, "%s=%s\n", keys[k], values[k]), done |= 1u << k;
        else if (k == n) memcpy(text + len, line, whole), len += whole;
        line += whole;
    }
    for (int k = 0; k < n; ++k)
        if (!(done & (1u << k))) len += (size_t)snprintf(text + len, cap - len, "%s%s=%s\n", len > 0 && text[len - 1] != '\n' ? "\n" : "", keys[k], values[k]);
    const int ok = fsio_write_atomic(path, (const uint8_t *)text, len, &err);
    free(text);
    free(ini);
    return ok ? 1 : refuse(why, why_cap, err.message, "");
}

/* "<id>-copy", "-copy2" ... : the first that neither a folder nor a staging folder has; the id is cut so the whole stays an id */
static int free_id(const char *parent, const char *id, char *new_id, size_t cap, char *made, size_t made_cap, char *staging, size_t staging_cap)
{
    for (int k = 1; k <= 99; ++k) {
        char tail[16];
        if (k == 1) snprintf(tail, sizeof tail, "-copy");
        else snprintf(tail, sizeof tail, "-copy%d", k);
        int keep = (int)(MOD_INI_ID_MAX - strlen(tail));
        if ((int)strlen(id) < keep) keep = (int)strlen(id);
        while (keep > 0 && id[keep - 1] == '-') keep--;
        if (snprintf(new_id, cap, "%.*s%s", keep, id, tail) >= (int)cap) return 0;
        if (snprintf(made, made_cap, "%s/%s", parent, new_id) >= (int)made_cap || snprintf(staging, staging_cap, "%s.making", made) >= (int)staging_cap) return 0;
        struct stat st;
        if (lstat(made, &st) != 0 && lstat(staging, &st) != 0) return 1;
    }
    return 0;
}

/* 1 when `dir` is a project that can be copied: its folder's name is its id, `parent` where it lies */
static int copyable(const char *dir, char *parent, size_t parent_cap, const char **id, char *why, size_t why_cap)
{
    why[0] = '\0';
    if (has(dir, "original.ini")) return refuse(why, why_cap, "this track replaces an original: a copy would replace it too", "");
    if (aw6_project_present(dir)) return refuse(why, why_cap, "an imported track cannot be duplicated: import it again", "");
    if (!has(dir, "project.ini") && !track_kit_present(dir) && (!has(dir, "mod.ini") || (!has(dir, "art-source/mesh") && !has(dir, "art-generated/model") && !has(dir, "model")) || has(dir, "SIMDATA") || has(dir, "car_masks")))
        return refuse(why, why_cap, "only a track or a car kit can be duplicated", "");
    const char *slash = strrchr(dir, '/');
    if (slash == NULL || !mod_ini_id_ok(slash + 1)) return refuse(why, why_cap, "the folder's name is not an id", "");
    *id = slash + 1;
    return snprintf(parent, parent_cap, "%.*s", (int)(slash - dir), dir) < (int)parent_cap ? 1 : refuse(why, why_cap, "the path is too long", "");
}

/* the card's name= of the project, "" when it has none */
static int name_of(const char *dir, char *name, size_t cap, char *why, size_t why_cap)
{
    char ini[PATH_MAX];
    ExchangeError err = { { 0 } };
    size_t size = 0;
    if (snprintf(ini, sizeof ini, "%s/%s", dir, has(dir, "project.ini") ? "project.ini" : "mod.ini") >= (int)sizeof ini) return refuse(why, why_cap, "the path is too long", "");
    uint8_t *source = fsio_read_file(ini, &size, &err);
    if (source == NULL) return refuse(why, why_cap, err.message, "");
    source[size] = '\0';
    value_of((const char *)source, "name", name, cap);
    free(source);
    return 1;
}

/* <copy>/studio/origin.ini of a clone of the project `from` */
static int record_clone(const char *copy, const char *from, char *why, size_t why_cap)
{
    char path[PATH_MAX], studio[PATH_MAX], text[3 * MOD_INI_ID_MAX + 64], base[64] = "";
    if (snprintf(studio, sizeof studio, "%s/studio", copy) >= (int)sizeof studio || snprintf(path, sizeof path, "%s/origin.ini", studio) >= (int)sizeof path)
        return refuse(why, why_cap, "the path is too long", "");
    if (mkdir(studio, 0755) != 0 && errno != EEXIST) return refuse(why, why_cap, "cannot make the copy", strerror(errno));
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *had = fsio_read_file(path, &size, &err);
    if (had != NULL) had[size] = '\0', value_of((const char *)had, "base", base, sizeof base), free(had);
    const int n = snprintf(text, sizeof text, "origin=clone\nbase=%s\ncloned_from=%s\n", base[0] != '\0' ? base : from, from);
    return fsio_write_atomic(path, (const uint8_t *)text, (size_t)n, &err) ? 1 : refuse(why, why_cap, err.message, "");
}

/* `dir` copied to `made` (through `staging`) with its own id, name and stem, and `cloned_from` recorded when given */
static int copy_project(const char *dir, const char *parent, const char *new_id, const char *new_name, const char *made, const char *staging, const char *cloned_from, char *why,
                        size_t why_cap)
{
    const int track = has(dir, "project.ini"), kit = track_kit_present(dir);
    char ini[PATH_MAX], stem[MOD_INI_STEM_MAX + 1] = "";
    if (!track && !(kit ? track_kit_stem(parent, new_id, stem, sizeof stem) : car_new_stem(parent, new_id, stem, sizeof stem))) return refuse(why, why_cap, "no stem is free for", new_id);
    if (mkdir(staging, 0755) != 0) return refuse(why, why_cap, "cannot make the copy", strerror(errno));
    const char *const keys[] = { "id", "name", "stem" };
    const char *const values[] = { new_id, new_name, stem };
    int ok = copy_tree(dir, staging, "");
    if (!ok) refuse(why, why_cap, "cannot copy", strerror(errno));
    ok = ok && snprintf(ini, sizeof ini, "%s/%s", staging, track ? "project.ini" : "mod.ini") < (int)sizeof ini;
    ok = ok && rewrite(ini, keys, values, track ? 2 : 3, why, why_cap);
    ok = ok && (cloned_from == NULL || record_clone(staging, cloned_from, why, why_cap));
    if (ok && rename(staging, made) != 0) ok = refuse(why, why_cap, "cannot make the copy", strerror(errno));
    if (!ok) fsio_remove_tree(staging);
    return ok;
}

int project_duplicate(const char *dir, char *made, size_t made_cap, char *why, size_t why_cap)
{
    char parent[PATH_MAX], new_id[MOD_INI_ID_MAX + 1], staging[PATH_MAX], name[MOD_INI_NAME_MAX + 1], new_name[MOD_INI_NAME_MAX + 1];
    const char *id;
    if (!copyable(dir, parent, sizeof parent, &id, why, why_cap)) return 0;
    if (!free_id(parent, id, new_id, sizeof new_id, made, made_cap, staging, sizeof staging)) return refuse(why, why_cap, "no name is free for a copy of", id);
    if (!name_of(dir, name, sizeof name, why, why_cap)) return 0;
    snprintf(new_name, sizeof new_name, "%.*s" NAME_TAIL, (int)(MOD_INI_NAME_MAX - strlen(NAME_TAIL)), name[0] != '\0' ? name : id);
    return copy_project(dir, parent, new_id, new_name, made, staging, NULL, why, why_cap);
}

/* what mod.ini's name= takes (formats/mod_ini.h): the game refuses a card whose name is longer or has a byte that is not printable ASCII */
static int name_fits_card(const char *name)
{
    const size_t n = strlen(name);
    if (n > MOD_INI_NAME_MAX) return 0;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)name[i] < 0x20 || (unsigned char)name[i] > 0x7e) return 0;
    return 1;
}

int project_clone(const char *dir, const char *id, const char *name, char *made, size_t made_cap, char *why, size_t why_cap)
{
    char parent[PATH_MAX], new_id[MOD_INI_ID_MAX + 1], staging[PATH_MAX], from_name[MOD_INI_ID_MAX + 1];
    const char *from;
    if (!copyable(dir, parent, sizeof parent, &from, why, why_cap)) return 0;
    if (name == NULL || name[strspn(name, " ")] == '\0') return refuse(why, why_cap, "give it a name", "");
    if (!name_fits_card(name)) return refuse(why, why_cap, "the name takes up to 48 printable ASCII characters (no accents)", "");
    if (id == NULL || id[0] == '\0') id = workspace_id_from_name(name, from_name, sizeof from_name, MOD_INI_ID_MAX) ? from_name : "";
    if (!mod_ini_id_ok(id)) return refuse(why, why_cap, "the id may hold only a-z, 0-9 and '-' (not first)", "");
    snprintf(new_id, sizeof new_id, "%s", id);
    struct stat st;
    if (snprintf(made, made_cap, "%s/%s", parent, new_id) >= (int)made_cap || snprintf(staging, sizeof staging, "%s.making", made) >= (int)sizeof staging)
        return refuse(why, why_cap, "the path is too long", "");
    if (lstat(made, &st) == 0 || lstat(staging, &st) == 0) return refuse(why, why_cap, "there is already a project called", new_id);
    return copy_project(dir, parent, new_id, name, made, staging, from, why, why_cap);
}
