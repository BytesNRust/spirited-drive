/* The lists a run is chosen from (car_race.h): tracks, the game's car menu, the cars' originals and installed track mods; and reading what the game wrote (log lines, its picture). */
#include "car_race.h"
#include "car_race_internal.h"
#include "formats/mod_ini.h"

#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const RaceTrack TRACKS[] = {
    { "CY1", "City 1", 1 }, { "CY2", "City 2", 1 }, { "CY3", "City 3", 1 },
    { "CL1", "Coastal 1", 1 }, { "CL2", "Coastal 2", 1 }, { "CL3", "Coastal 3", 1 },
    { "AL1", "Alpine 1", 1 }, { "AL2", "Alpine 2", 1 }, { "AL3", "Alpine 3", 1 },
    { "TR5", "Rusty Springs rally", 0 }, { "TR1", "Rusty Springs", 0 }, { "TR2", "Autumn Valley", 0 }, { "TR6", "Burnt Sienna", 0 },
    { "TR3", "Vertigo Ridge", 0 }, { "TR7", "Transtropolis", 0 }, { "TR4", "Lost Vegas (no night)", 0 },
};
enum { TRACK_COUNT = sizeof TRACKS / sizeof TRACKS[0] };

int car_race_track_count(void)
{
    return TRACK_COUNT;
}

const RaceTrack *car_race_track(int index)
{
    return index >= 0 && index < TRACK_COUNT ? &TRACKS[index] : NULL;
}

int car_race_track_find(const char *stem)
{
    for (int i = 0; stem != NULL && i < TRACK_COUNT; ++i)
        if (strcasecmp(TRACKS[i].stem, stem) == 0) return i;
    return -1;
}

const char *car_race_track_label(const char *stem)
{
    const int i = car_race_track_find(stem);
    return i >= 0 ? TRACKS[i].label : stem != NULL ? stem : "";
}

int car_race_photo_ticks(const ExportCar *car)
{
    return car == NULL || car->kind == EXPORT_DRIVABLE ? RACE_TICKS_DRIVEN : car->kind == EXPORT_POLICE ? RACE_TICKS_POLICE : RACE_TICKS_TRAFFIC;
}

int car_race_default_track(const ExportCar *car)
{
    return car_race_track_find(car != NULL && car->kind != EXPORT_DRIVABLE ? "CL1" : "TR5");
}

int car_race_menu_pick(int model)
{
    static const int MODEL_OF_PICK[8] = { 7, 6, 0, 2, 3, 5, 4, 1 };   /* 00426620: the menu's number to the model (game/race/race_models.c HEAD_TO_HEAD) */
    for (int pick = 0; pick < 8; ++pick)
        if (MODEL_OF_PICK[pick] == model) return pick;
    return model == EXPORT_WARRIOR_MODEL ? model : -1;   /* the table swaps nothing past the eight: the Warrior's number is its model (dep120) */
}

const ExportCar *car_race_menu_car(int pick)
{
    for (int i = 0; pick >= 0 && car_export_car(i) != NULL; ++i)
        if (car_export_car(i)->kind == EXPORT_DRIVABLE && car_race_menu_pick(car_export_car(i)->model) == pick) return car_export_car(i);
    return NULL;
}

const char *car_race_player_label(const ExportCar *car)
{
    if (car == NULL) return NULL;
    if (car->kind == EXPORT_DRIVABLE) return car->label;
    for (int i = 0; car_export_car(i) != NULL; ++i)
        if (car_export_car(i)->kind == EXPORT_DRIVABLE && car_export_car(i)->model == RACE_TRAFFIC_PLAYER_MODEL) return car_export_car(i)->label;
    return NULL;
}

void car_race_note(const ExportCar *car, const char *track, char *out, size_t cap)
{
    if (cap == 0) return;
    out[0] = '\0';
    const int ti = car_race_track_find(track);
    const char *driver = car_race_player_label(car);
    if (car == NULL || ti < 0 || driver == NULL) return;
    if (car->kind == EXPORT_DRIVABLE)
        snprintf(out, cap, "You drive the %s on %s, with this project's masks.", driver, TRACKS[ti].label);
    else if (car->kind == EXPORT_POLICE)
        snprintf(out, cap, "You drive the %s on %s: the %s cannot be driven (it has no specs of its own). It is the police car of this race with traffic.", driver,
                 TRACKS[ti].label, car->label);
    else
        snprintf(out, cap, "You drive the %s on %s: the %s cannot be driven (a traffic car has no specs of its own). It is one of the traffic's cars, which the game "
                 "draws at random for each race: look for it on the road, ahead of you or coming the other way. Some races do not have it; In-game photo finds one that does.",
                 driver, TRACKS[ti].label, car->label);
}

int car_race_find_slot(const char *log, const char *stem)
{
    static const char KEY[] = "race car: slot ";
    for (const char *p = log; p != NULL && (p = strstr(p, KEY)) != NULL; p += sizeof KEY - 1) {
        char name[32];
        int slot = -1;
        if (sscanf(p + sizeof KEY - 1, "%d is %31s", &slot, name) == 2 && strcasecmp(name, stem) == 0) return slot;
    }
    return -1;
}

static int has_word(const char *line, size_t len, const char *word)
{
    const size_t w = strlen(word);
    for (size_t i = 0; i + w <= len; ++i)
        if (strncasecmp(line + i, word, w) == 0) return 1;
    return 0;
}

RaceLineKind car_race_line_kind(const char *line, size_t len)
{
    static const char *const BAD[] = { "error", "fatal", "cannot", "failed", "no such", "not found", "bad ", "crash", "abort", "assert", "unsupported", NULL };
    if (len >= 9 && strncmp(line, "car mask:", 9) == 0 && !has_word(line, len, "cannot")) return RACE_LINE_MASK;
    if (len >= 22 && strncmp(line, "platform: cannot read ", 22) == 0 && has_word(line, len, "_mask.png: Couldn't open")) return RACE_LINE_NOTE;
    for (int i = 0; BAD[i] != NULL; ++i)
        if (has_word(line, len, BAD[i])) return RACE_LINE_ERROR;
    return RACE_LINE_PLAIN;
}

int car_race_count_notes(const char *text, size_t len)
{
    int count = 0;
    for (const char *p = text, *end = text + len; p != NULL && p < end;) {
        const char *nl = memchr(p, '\n', (size_t)(end - p)), *line_end = nl != NULL ? nl : end;
        count += car_race_line_kind(p, (size_t)(line_end - p)) == RACE_LINE_NOTE;
        p = nl != NULL ? nl + 1 : NULL;
    }
    return count;
}

int car_race_read_ppm(const char *path, uint8_t **rgba, int *w, int *h, char *why, size_t why_cap)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return refuse(why, why_cap, "the game wrote no picture (%s)", path);
    int width = 0, height = 0, max = 0, used = 0;
    char head[64] = { 0 };
    const size_t got = fread(head, 1, sizeof head - 1, f);
    const int parsed = got >= 12 && sscanf(head, "P6 %d %d %d%n", &width, &height, &max, &used) == 3 && max == 255;
    const int scale = height == RACE_PHOTO_H ? 1 : height == 2 * RACE_PHOTO_H ? 2 : 0;   /* 4:3, and the 16:9 and 21:9 frames of the dash photos */
    if (!parsed || scale == 0 || (width != scale * RACE_PHOTO_W && width != scale * RACE_PHOTO_W_16X9 && width != scale * RACE_PHOTO_W_21X9)) {
        fclose(f);
        return refuse(why, why_cap, "the game's picture is not a %dx%d or %dx%d PPM", RACE_PHOTO_W, RACE_PHOTO_H, 2 * RACE_PHOTO_W, 2 * RACE_PHOTO_H);
    }
    const size_t pixels = (size_t)width * height;
    uint8_t *rgb = malloc(pixels * 3), *out = malloc(pixels * 4);
    if (rgb == NULL || out == NULL) {
        free(rgb), free(out), fclose(f);
        return refuse(why, why_cap, "out of memory");
    }
    const int ok = fseek(f, (long)used + 1, SEEK_SET) == 0 && fread(rgb, 1, pixels * 3, f) == pixels * 3;
    fclose(f);
    if (!ok) {
        free(rgb), free(out);
        return refuse(why, why_cap, "the game's picture is cut short");
    }
    for (size_t i = 0; i < pixels; ++i) out[4 * i] = rgb[3 * i], out[4 * i + 1] = rgb[3 * i + 1], out[4 * i + 2] = rgb[3 * i + 2], out[4 * i + 3] = 255;
    free(rgb);
    *rgba = out, *w = width, *h = height;
    return 1;
}

const ExportCar *car_race_original_of(const CarProject *c)
{
    for (int i = 0; car_export_car(i) != NULL; ++i) {
        const ExportCar *car = car_export_car(i);
        if (c->masks_only ? strcasecmp(c->folder, car->folder) == 0 : strcasecmp(c->info.stem, car->file) == 0) return car;   /* a kit of an original (any kind) or a piece folder of one */
    }
    return NULL;
}

#define CARD_MAX (64 * 1024)   /* a card is a few lines: more is not one */

static int read_card(const char *dir, ModInfo *info)
{
    char path[EXPORT_PATH + 16];
    if (snprintf(path, sizeof path, "%s/mod.ini", dir) >= (int)sizeof path) return 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    uint8_t *text = malloc(CARD_MAX);
    const size_t n = text != NULL ? fread(text, 1, CARD_MAX, f) : 0;
    fclose(f);
    char why[200];
    const int ok = text != NULL && n > 0 && n < CARD_MAX && mod_ini_parse(text, n, info, why, sizeof why);
    free(text);
    return ok;
}

int race_mod_is_circuit(const char *dir)
{
    ModInfo info;
    memset(&info, 0, sizeof info);
    return read_card(dir, &info) && strcmp(info.kind, "circuit") == 0;
}

static int by_label(const void *a, const void *b)
{
    const RaceModTrack *x = a, *y = b;
    const int c = strcasecmp(x->label, y->label);
    return c != 0 ? c : strcmp(x->id, y->id);
}

int race_mods_scan(const char *user, RaceModTrack *out, int cap)
{
    return race_mods_scan_type(user, MOD_TYPE_TRACK, out, cap);
}

int race_mods_scan_type(const char *user, int type, RaceModTrack *out, int cap)
{
    char mods[EXPORT_PATH];
    if (user == NULL || user[0] == '\0' || snprintf(mods, sizeof mods, "%s/mods", user) >= (int)sizeof mods) return 0;
    DIR *d = opendir(mods);
    if (d == NULL) return 0;
    int n = 0;
    for (struct dirent *e; n < cap && (e = readdir(d)) != NULL;) {
        if (e->d_name[0] == '.') continue;
        RaceModTrack *t = &out[n];
        ModInfo info;
        memset(&info, 0, sizeof info);
        if (snprintf(t->dir, sizeof t->dir, "%s/%s", mods, e->d_name) >= (int)sizeof t->dir || !read_card(t->dir, &info) || info.type != type) continue;
        if (strcmp(info.id, e->d_name) != 0) continue;   /* the game finds an installed mod by its folder's name: a card that says another id is not that */
        snprintf(t->id, sizeof t->id, "%s", info.id);
        snprintf(t->label, sizeof t->label, "%s", info.name[0] != '\0' ? info.name : info.id);
        n++;
    }
    closedir(d);
    qsort(out, (size_t)n, sizeof *out, by_label);
    return n;
}
