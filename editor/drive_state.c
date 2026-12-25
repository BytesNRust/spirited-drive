/* Drive's kept choice and the Tested state of a project (drive_state.h). */
#include "drive_state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int id_ok(const char *s)
{
    if (s[0] == '\0') return 1;   /* none */
    for (const char *p = s; *p != '\0'; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == '_')) return 0;
    return 1;
}

static int path_of(const char *dir, const char *name, char *out, size_t cap)
{
    return snprintf(out, cap, "%s/studio/%s", dir, name) < (int)cap;
}

void drive_choice_default(DriveChoice *c)
{
    memset(c, 0, sizeof *c);
}

static void put_id(char *dst, size_t cap, const char *v, int *own, int own_value)
{
    if (strlen(v) >= cap || !id_ok(v)) return;
    snprintf(dst, cap, "%s", v);
    if (own != NULL) *own = own_value;
}

static int own_value(const char *v)
{
    return strcmp(v, "1") == 0 ? DRIVE_WORKSPACE : strcmp(v, "2") == 0 ? DRIVE_INSTALLED : DRIVE_GAME;
}

int drive_choice_load(const char *dir, DriveChoice *c)
{
    char path[1100], line[200];
    int track_own = 0, car_own = 0;
    if (!path_of(dir, "drive.ini", path, sizeof path)) return 0;
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        char *eq = strchr(line, '=');
        if (eq == NULL) continue;
        *eq = '\0';
        const char *key = line, *v = eq + 1;
        if (strcmp(key, "track") == 0) put_id(c->track, sizeof c->track, v, NULL, 0);
        else if (strcmp(key, "car") == 0) put_id(c->car, sizeof c->car, v, NULL, 0);
        else if (strcmp(key, "track_own") == 0) track_own = own_value(v);
        else if (strcmp(key, "car_own") == 0) car_own = own_value(v);
        else if (strcmp(key, "night") == 0) c->night = strcmp(v, "1") == 0;
        else if (strcmp(key, "race") == 0) c->race = strcmp(v, "1") == 0 ? 1 : strcmp(v, "2") == 0 ? 2 : 0;
    }
    fclose(f);
    c->track_own = c->track[0] != '\0' ? track_own : 0;
    c->car_own = c->car[0] != '\0' ? car_own : 0;
    return 1;
}

int drive_choice_save(const char *dir, const DriveChoice *c)
{
    char path[1100];
    if (!path_of(dir, "", path, sizeof path)) return 0;
    path[strlen(path) - 1] = '\0';
    mkdir(path, 0755);   /* <dir>/studio, there already for most projects */
    if (!path_of(dir, "drive.ini", path, sizeof path)) return 0;
    FILE *f = fopen(path, "w");
    if (f == NULL) return 0;
    fprintf(f, "track=%s\ntrack_own=%d\ncar=%s\ncar_own=%d\nnight=%d\nrace=%d\n", c->track, c->track_own, c->car, c->car_own, c->night, c->race);
    return fclose(f) == 0;
}

void dash_drive_choice_default(DashDriveChoice *c)
{
    memset(c, 0, sizeof *c);
    c->screen = 3;
}

int dash_drive_choice_load(const char *dir, DashDriveChoice *c)
{
    char path[1100], line[100];
    if (!path_of(dir, "dash_drive.ini", path, sizeof path)) return 0;
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strcmp(line, "night=1") == 0) c->night = 1;
        else if (strcmp(line, "rain=1") == 0) c->rain = 1;
        else if (strncmp(line, "screen=", 7) == 0 && line[7] >= '1' && line[7] <= '4' && line[8] == '\0') c->screen = line[7] - '0';
    }
    fclose(f);
    return 1;
}

int dash_drive_choice_save(const char *dir, const DashDriveChoice *c)
{
    char path[1100];
    if (!path_of(dir, "", path, sizeof path)) return 0;
    path[strlen(path) - 1] = '\0';
    mkdir(path, 0755);
    if (!path_of(dir, "dash_drive.ini", path, sizeof path)) return 0;
    FILE *f = fopen(path, "w");
    if (f == NULL) return 0;
    fprintf(f, "night=%d\nrain=%d\nscreen=%d\n", c->night, c->rain, c->screen);
    return fclose(f) == 0;
}

int drive_file_hash(const char *path, uint32_t *hash)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    uint32_t h = 2166136261u;
    unsigned char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0)
        for (size_t i = 0; i < n; ++i) h = (h ^ buf[i]) * 16777619u;
    const int ok = !ferror(f);
    fclose(f);
    if (ok) *hash = h;
    return ok;
}

int drive_tested_is(const char *dir, uint32_t hash)
{
    char path[1100], line[100];
    if (!path_of(dir, "state.ini", path, sizeof path)) return 0;
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    int is = 0;
    while (fgets(line, sizeof line, f) != NULL)
        if (strncmp(line, "tested=", 7) == 0) is = strtoul(line + 7, NULL, 16) == hash && line[7] != '\n';
    fclose(f);
    return is;
}

int drive_tested_set(const char *dir, uint32_t hash)
{
    char path[1100];
    if (!path_of(dir, "state.ini", path, sizeof path)) return 0;
    FILE *f = fopen(path, "w");
    if (f == NULL) return 0;
    fprintf(f, "tested=%08x\n", (unsigned)hash);
    return fclose(f) == 0;
}

void drive_tested_clear(const char *dir)
{
    char path[1100];
    if (path_of(dir, "state.ini", path, sizeof path)) unlink(path);
}

void drive_folder_name(const char *dir, char *name, size_t cap)
{
    size_t end = strlen(dir);
    while (end > 0 && (dir[end - 1] == '/' || dir[end - 1] == '\\')) --end;
    size_t from = end;
    while (from > 0 && dir[from - 1] != '/' && dir[from - 1] != '\\') --from;
    snprintf(name, cap, "%.*s", (int)(end - from), dir + from);
}
