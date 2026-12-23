/* See library.h. */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include "library.h"
#include "aw6_import.h"
#include "car_export_kit.h"
#include "track_kit_project.h"
#include "tweak.h"

#include "drive_state.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <strings.h>
#include <sys/stat.h>

enum { DEPTH = 6 };

static unsigned g_changes;

unsigned library_changes(void) { return g_changes; }
void library_changed(void) { ++g_changes; }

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
    library_changed();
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
    library_changed();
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
    return state == LIBRARY_STATE_PACKED ? "Delivered" : state == LIBRARY_STATE_DRAFT ? "Draft" : "Ready";
}

void library_detail(const LibraryRow *r, char *out, size_t cap)
{
    char zip[200] = "no zip yet", day[16] = "";
    if (r->zip[0] != '\0') {
        const time_t made = (time_t)r->zip_time;
        const struct tm *tm = localtime(&made);
        if (tm != NULL) strftime(day, sizeof day, "%Y-%m-%d", tm);
        snprintf(zip, sizeof zip, "last zip %s, %s", r->zip, day);
    }
    snprintf(out, cap, "%s%s%s%s \xc2\xb7 %s", r->base[0] != '\0' ? "from " : "", r->base, r->base[0] != '\0' ? " \xc2\xb7 " : "", library_state_name(r->state), zip);
}

static int by_order(const void *a, const void *b)
{
    const LibraryRow *x = a, *y = b;
    if (x->kind != y->kind) return x->kind - y->kind;
    const int c = strcasecmp(x->name, y->name);
    return c != 0 ? c : strcmp(x->id, y->id);
}

/* 1 when `dir` is the folder `want` describes, spelled `spelled` */
static int same_folder(const struct stat *want, const char *spelled, const char *dir)
{
    struct stat have;
    if (stat(dir, &have) != 0 || have.st_dev != want->st_dev || have.st_ino != want->st_ino) return 0;
#ifdef _WIN32
    /* no file numbers there (st_ino is 0): the paths say, in either slash and any case */
    for (; *spelled != '\0' && *dir != '\0'; ++spelled, ++dir) {
        const int a = *spelled == '\\' ? '/' : tolower((unsigned char)*spelled), b = *dir == '\\' ? '/' : tolower((unsigned char)*dir);
        if (a != b) return 0;
    }
    return *spelled == *dir;
#else
    (void)spelled;
    return 1;
#endif
}

int library_row_is(const LibraryRow *r, const char *dir)
{
    struct stat want;
    if (stat(dir, &want) != 0) return 0;
    return same_folder(&want, dir, r->dir) || (r->edits[0] != '\0' && same_folder(&want, dir, r->edits));
}

void library_sort_recent(LibraryRow *rows, int n, const char *const *recent, int count)
{
    int placed = 0;
    for (int i = 0; i < count && placed < n; ++i) {
        for (int j = placed; j < n; ++j) {
            if (!library_row_is(&rows[j], recent[i])) continue;
            const LibraryRow row = rows[j];
            memmove(&rows[placed + 1], &rows[placed], (size_t)(j - placed) * sizeof *rows);
            rows[placed++] = row;
            break;
        }
    }
}

/* the tweak that the working copy `id` under cars/ belongs to: the folder of one of the game's cars names it; "" otherwise */
static void car_tweak(const char *id, char *tweak, size_t cap)
{
    tweak[0] = '\0';
    for (int i = 0; car_export_car(i) != NULL; ++i) {
        char kit[LIBRARY_NAME];
        car_export_kit_folder(i, kit, sizeof kit);
        if (strcmp(kit, id) == 0) tweak_id(car_export_car(i)->folder, tweak, cap);
    }
}

/* 1 for the folders Studio works in while it makes a kit; a failed or interrupted run can leave one behind */
static int passing(const char *id)
{
    static const char *const suffix[] = { ".piece", ".project", ".making", ".exporting" };
    const size_t n = strlen(id);
    for (size_t i = 0; i < sizeof suffix / sizeof suffix[0]; ++i)
        if (n >= strlen(suffix[i]) && strcmp(id + n - strlen(suffix[i]), suffix[i]) == 0) return 1;
    return 0;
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
    } else if (group == 0) {   /* cars/: studio/origin.ini says how a kit was made; one without it is New */
        if (!exists(dir, "mod.ini")) return 0;
        r->kind = LIBRARY_KIND_CAR;
        char origin[16];
        card_value(dir, "studio/origin.ini", "origin", origin, sizeof origin);
        r->origin = strcmp(origin, "clone") == 0 ? LIBRARY_ORIGIN_CLONE : LIBRARY_ORIGIN_NEW;
        r->copy = strcmp(origin, "retouch") == 0;
        /* Studio 0.16 and older wrote origin=clone, or nothing, for a Retouch: the car's tweak beside it tells (fold_copies) */
        car_tweak(id, r->edits, sizeof r->edits);
    } else {   /* tracks/: one made from an original's road says so in studio/origin.ini */
        if (!exists(dir, "project.ini") && !exists(dir, "original.ini") && !track_kit_present(dir)) return 0;
        r->kind = LIBRARY_KIND_TRACK;
        char origin[16];
        card_value(dir, "studio/origin.ini", "origin", origin, sizeof origin);
        r->origin = strcmp(origin, "clone") == 0 ? LIBRARY_ORIGIN_CLONE : aw6_project_present(dir) ? LIBRARY_ORIGIN_IMPORTED : LIBRARY_ORIGIN_NEW;
        if (r->origin == LIBRARY_ORIGIN_NEW && exists(dir, "original.ini")) {   /* the copy a Retouch of an original track works in */
            tweak_id(id, r->edits, sizeof r->edits);
            r->copy = 1;
        }
    }
    card_value(dir, "mod.ini", "name", r->name, sizeof r->name);
    if (r->name[0] == '\0') snprintf(r->name, sizeof r->name, "%s", id);
    r->state = library_state(dir);
    card_value(dir, "studio/origin.ini", "base", r->base, sizeof r->base);
    CheckRecord record;
    record_read(dir, &record);
    snprintf(r->zip, sizeof r->zip, "%s", record.packed);
    r->zip_time = atol(record.packed_time);
    return 1;
}

/* A working copy (`edits` holds the id of its tweak until here) is part of that tweak's row: the row is given the folder and the copy's goes.
 * Without the tweak's row, a folder that says it is a Retouch's (`copy`) shows as one, and any other stays what it is. Returns how many rows are left. */
static int fold_copies(LibraryRow *rows, int n)
{
    int kept = 0;
    for (int i = 0; i < n; ++i) {
        LibraryRow *r = &rows[i], *of = NULL;
        if (r->origin != LIBRARY_ORIGIN_RETOUCH && r->edits[0] != '\0')
            for (int j = 0; j < n && of == NULL; ++j)
                if (rows[j].origin == LIBRARY_ORIGIN_RETOUCH && !rows[j].copy && strcmp(rows[j].id, r->edits) == 0) of = &rows[j];
        if (of != NULL) {
            snprintf(of->edits, sizeof of->edits, "%s", r->dir);
            if (of->base[0] == '\0') snprintf(of->base, sizeof of->base, "%s", r->base);
            r->origin = -1;   /* goes, once no later copy needs the rows in place */
        }
    }
    for (int i = 0; i < n; ++i) {
        LibraryRow *r = &rows[i];
        if (r->origin < 0) continue;
        if (r->origin != LIBRARY_ORIGIN_RETOUCH) {
            r->edits[0] = '\0';
            if (r->copy) r->origin = LIBRARY_ORIGIN_RETOUCH;
        }
        rows[kept++] = *r;
    }
    return kept;
}

int library_row(const char *dir, LibraryRow *r)
{
    char parent[LIBRARY_PATH];
    if (snprintf(parent, sizeof parent, "%s", dir) >= (int)sizeof parent) return 0;
    char *slash = strrchr(parent, '/');
    if (slash != NULL) *slash = '\0';
    const char *id = slash != NULL ? slash + 1 : dir;
    const char *up = slash != NULL ? strrchr(parent, '/') : NULL;
    const char *group_name = slash == NULL ? "" : up != NULL ? up + 1 : parent;
    const int group = strcmp(group_name, "tweaks") == 0 ? 2 : exists(dir, "project.ini") || exists(dir, "original.ini") || track_kit_present(dir) ? 1 : 0;
    if (!make_row(dir, id, group, r)) return 0;
    if (r->origin != LIBRARY_ORIGIN_RETOUCH && r->edits[0] != '\0') {   /* a working copy: fold_copies, for one */
        char tweak[LIBRARY_PATH + LIBRARY_NAME + 16];
        LibraryRow of;
        snprintf(tweak, sizeof tweak, "%s/../../tweaks/%s", dir, r->edits);
        if (make_row(tweak, r->edits, 2, &of)) {
            if (of.base[0] == '\0') snprintf(of.base, sizeof of.base, "%s", r->base);
            *r = of;
        }
        else if (r->copy) r->origin = LIBRARY_ORIGIN_RETOUCH;
    }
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
            if (e->d_name[0] == '.' || passing(e->d_name) || snprintf(dir, sizeof dir, "%s/%s", base, e->d_name) >= (int)sizeof dir) continue;
            if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
            if (make_row(dir, e->d_name, g, &rows[n])) ++n;
        }
        closedir(d);
    }
    n = fold_copies(rows, n);
    qsort(rows, (size_t)n, sizeof *rows, by_order);
    return n;
}
