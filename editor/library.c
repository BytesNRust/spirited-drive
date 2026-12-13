/* See library.h. */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include "library.h"
#include "aw6_import.h"
#include "track_kit_project.h"

#include "drive_state.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

enum { DEPTH = 6 };

static int exists(const char *dir, const char *rel)
{
    char path[LIBRARY_PATH + 64];
    struct stat st;
    if (snprintf(path, sizeof path, "%s/%s", dir, rel) >= (int)sizeof path) return 0;
    return stat(path, &st) == 0;
}

/* the value of `key` in the file `rel` of `dir` ("" when none) */
static void card_value(const char *dir, const char *rel, const char *key, char *out, size_t cap)
{
    char path[LIBRARY_PATH + 64], line[300];
    const size_t n = strlen(key);
    out[0] = '\0';
    if (snprintf(path, sizeof path, "%s/%s", dir, rel) >= (int)sizeof path) return;
    FILE *f = fopen(path, "r");
    if (f == NULL) return;
    while (fgets(line, sizeof line, f) != NULL) {
        if (strncmp(line, key, n) != 0 || line[n] != '=') continue;
        line[strcspn(line, "\r\n")] = '\0';
        snprintf(out, cap, "%s", line + n + 1);
        break;
    }
    fclose(f);
}

/* the newest modification time under `dir`, leaving out studio/ and build/ (Studio's own files, and the product) */
static long newest(const char *dir, int depth)
{
    long best = 0;
    DIR *d = opendir(dir);
    if (d == NULL || depth > DEPTH) return d != NULL ? (closedir(d), 0) : 0;
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        if (e->d_name[0] == '.') continue;
        if (depth == 0 && (strcmp(e->d_name, "studio") == 0 || strcmp(e->d_name, "build") == 0)) continue;
        char path[LIBRARY_PATH];
        struct stat st;
        if (snprintf(path, sizeof path, "%s/%s", dir, e->d_name) >= (int)sizeof path || stat(path, &st) != 0) continue;
        long t = (long)st.st_mtime;
        if (S_ISDIR(st.st_mode)) {
            const long inner = newest(path, depth + 1);
            if (inner > t) t = inner;
        }
        if (t > best) best = t;
    }
    closedir(d);
    return best;
}

int library_origin_save_clone(const char *dir, const char *base)
{
    char path[LIBRARY_PATH + 64];
    snprintf(path, sizeof path, "%s/studio", dir);
    mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/studio/origin.ini", dir);
    FILE *f = fopen(path, "w");
    if (f == NULL) return 0;
    fprintf(f, "origin=clone\nbase=%s\n", base);
    return fclose(f) == 0;
}

/* what studio/check.ini holds: the last Check, and the zip last made to share */
typedef struct {
    char problems[32], time[32], packed[128], packed_hash[32], packed_time[32];
} CheckRecord;

static void record_read(const char *dir, CheckRecord *r)
{
    card_value(dir, "studio/check.ini", "problems", r->problems, sizeof r->problems);
    card_value(dir, "studio/check.ini", "time", r->time, sizeof r->time);
    card_value(dir, "studio/check.ini", "packed", r->packed, sizeof r->packed);
    card_value(dir, "studio/check.ini", "packed_hash", r->packed_hash, sizeof r->packed_hash);
    card_value(dir, "studio/check.ini", "packed_time", r->packed_time, sizeof r->packed_time);
}

static int record_write(const char *dir, const CheckRecord *r)
{
    char path[LIBRARY_PATH + 64];
    snprintf(path, sizeof path, "%s/studio", dir);
    mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/studio/check.ini", dir);
    FILE *f = fopen(path, "w");
    if (f == NULL) return 0;
    if (r->problems[0] != '\0') fprintf(f, "problems=%s\ntime=%s\n", r->problems, r->time);
    if (r->packed[0] != '\0') fprintf(f, "packed=%s\npacked_hash=%s\npacked_time=%s\n", r->packed, r->packed_hash, r->packed_time);
    return fclose(f) == 0;
}

static int zip_hash(const char *dir, const char *zip, uint32_t *hash)
{
    char path[LIBRARY_PATH + 160];
    if (snprintf(path, sizeof path, "%s/build/%s", dir, zip) >= (int)sizeof path) return 0;
    return drive_file_hash(path, hash);
}

int library_check_save(const char *dir, int problems, long now)
{
    CheckRecord r;
    record_read(dir, &r);
    snprintf(r.problems, sizeof r.problems, "%d", problems);
    snprintf(r.time, sizeof r.time, "%ld", now);
    return record_write(dir, &r);
}

int library_packed_save(const char *dir, const char *zip, long now)
{
    CheckRecord r;
    uint32_t hash;
    if (!zip_hash(dir, zip, &hash)) return 0;
    record_read(dir, &r);
    snprintf(r.packed, sizeof r.packed, "%s", zip);
    snprintf(r.packed_hash, sizeof r.packed_hash, "%08x", (unsigned)hash);
    snprintf(r.packed_time, sizeof r.packed_time, "%ld", now);
    return record_write(dir, &r);
}

/* 1 when the zip last made to share is still that file and no file of the project is newer than it */
static int packed_current(const char *dir)
{
    CheckRecord r;
    uint32_t hash;
    record_read(dir, &r);
    if (r.packed[0] == '\0' || r.packed_time[0] == '\0' || !zip_hash(dir, r.packed, &hash)) return 0;
    return hash == (uint32_t)strtoul(r.packed_hash, NULL, 16) && newest(dir, 0) <= atol(r.packed_time);
}

/* 1 when the last Check found nothing and no file of the project is newer than it */
static int checked_clean(const char *dir)
{
    char p[32], t[32];
    card_value(dir, "studio/check.ini", "problems", p, sizeof p);
    card_value(dir, "studio/check.ini", "time", t, sizeof t);
    if (p[0] == '\0' || t[0] == '\0' || atoi(p) != 0) return 0;
    return newest(dir, 0) <= atol(t);
}

int library_state(const char *dir)
{
    char zip[LIBRARY_PATH + 64], id[LIBRARY_NAME];
    uint32_t hash;
    const char *slash = strrchr(dir, '/');
    snprintf(id, sizeof id, "%s", slash != NULL ? slash + 1 : dir);
    if (packed_current(dir)) return LIBRARY_STATE_PACKED;
    snprintf(zip, sizeof zip, "%s/build/%s.zip", dir, id);
    if (drive_file_hash(zip, &hash) && drive_tested_is(dir, hash)) return LIBRARY_STATE_TESTED;
    return checked_clean(dir) ? LIBRARY_STATE_VALID : LIBRARY_STATE_DRAFT;
}

const char *library_kind_name(int kind) { return kind == LIBRARY_KIND_TRACK ? "Track" : "Car"; }

const char *library_origin_name(int origin)
{
    return origin == LIBRARY_ORIGIN_RETOUCH ? "Retouch" : origin == LIBRARY_ORIGIN_CLONE ? "Clone" : origin == LIBRARY_ORIGIN_IMPORTED ? "Imported" : "New";
}

const char *library_state_name(int state)
{
    return state == LIBRARY_STATE_PACKED ? "Packed" : state == LIBRARY_STATE_TESTED ? "Tested" : state == LIBRARY_STATE_VALID ? "Valid" : "Draft";
}

static int by_order(const void *a, const void *b)
{
    const LibraryRow *x = a, *y = b;
    if (x->kind != y->kind) return x->kind - y->kind;
    const int c = strcasecmp(x->name, y->name);
    return c != 0 ? c : strcmp(x->id, y->id);
}

void library_sort_recent(LibraryRow *rows, int n, const char *const *recent, int count)
{
    int placed = 0;
    for (int i = 0; i < count && placed < n; ++i) {
        struct stat want, have;
        if (stat(recent[i], &want) != 0) continue;
        for (int j = placed; j < n; ++j) {
            if (stat(rows[j].dir, &have) != 0 || have.st_dev != want.st_dev || have.st_ino != want.st_ino) continue;   /* the same folder, however it is spelled */
            const LibraryRow row = rows[j];
            memmove(&rows[placed + 1], &rows[placed], (size_t)(j - placed) * sizeof *rows);
            rows[placed++] = row;
            break;
        }
    }
}

/* the row of `dir` under <workspace>/<group>; 0 when it is no project */
static int make_row(const char *dir, const char *id, int group, LibraryRow *r)
{
    memset(r, 0, sizeof *r);
    snprintf(r->id, sizeof r->id, "%s", id);
    snprintf(r->dir, sizeof r->dir, "%s", dir);
    if (group == 2) {   /* tweaks/: a tweak replaces an original; what it holds says whether it is a car's or a track's */
        if (!exists(dir, "mod.ini")) return 0;
        r->origin = LIBRARY_ORIGIN_RETOUCH;
        r->kind = exists(dir, "track_light") || exists(dir, "track_masks") ? LIBRARY_KIND_TRACK : LIBRARY_KIND_CAR;
    } else if (group == 0) {   /* cars/: a kit is always made from one of the game's cars, so a copy of an original */
        if (!exists(dir, "mod.ini")) return 0;
        r->kind = LIBRARY_KIND_CAR;
        r->origin = LIBRARY_ORIGIN_CLONE;
    } else {   /* tracks/: one made from an original's road says so in studio/origin.ini */
        if (!exists(dir, "project.ini") && !exists(dir, "original.ini") && !track_kit_present(dir)) return 0;
        r->kind = LIBRARY_KIND_TRACK;
        char origin[16];
        card_value(dir, "studio/origin.ini", "origin", origin, sizeof origin);
        r->origin = strcmp(origin, "clone") == 0 ? LIBRARY_ORIGIN_CLONE : aw6_project_present(dir) ? LIBRARY_ORIGIN_IMPORTED : LIBRARY_ORIGIN_NEW;
    }
    card_value(dir, "mod.ini", "name", r->name, sizeof r->name);
    if (r->name[0] == '\0') snprintf(r->name, sizeof r->name, "%s", id);
    r->state = library_state(dir);
    return 1;
}

int library_scan(const char *workspace, LibraryRow *rows, int cap)
{
    static const char *const GROUP[3] = { "cars", "tracks", "tweaks" };
    int n = 0;
    for (int g = 0; g < 3; ++g) {
        char base[LIBRARY_PATH];
        if (snprintf(base, sizeof base, "%s/%s", workspace, GROUP[g]) >= (int)sizeof base) continue;
        DIR *d = opendir(base);
        if (d == NULL) continue;
        for (struct dirent *e; (e = readdir(d)) != NULL && n < cap;) {
            char dir[LIBRARY_PATH];
            struct stat st;
            if (e->d_name[0] == '.' || snprintf(dir, sizeof dir, "%s/%s", base, e->d_name) >= (int)sizeof dir) continue;
            if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
            if (make_row(dir, e->d_name, g, &rows[n])) ++n;
        }
        closedir(d);
    }
    qsort(rows, (size_t)n, sizeof *rows, by_order);
    return n;
}
