#define _POSIX_C_SOURCE 200809L   /* mkdir, rename */
#include "project.h"

#include "formats/race_stage.h"
#include "formats/track_piece.h"
#include "formats/track_trace_bank.h"
#include "formats/track_trace_sides.h"
#include "formats/sha256.h"
#include "formats/tri.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum {
    DEFAULT_WIDTH = 40,
    PATH_MAX_LEN = 4096
};

#define GENERIC_ART "GENERIC.FAM"
#define LEGACY_ART "../generic-straight/GENERIC.FAM"

static char *read_text(const char *path, size_t *size, char *why, size_t why_cap)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        snprintf(why, why_cap, "%s: %s", path, strerror(errno));
        return NULL;
    }
    char *text = NULL;
    if (fseek(f, 0, SEEK_END) == 0) {
        const long n = ftell(f);
        if (n >= 0 && fseek(f, 0, SEEK_SET) == 0) {
            text = malloc((size_t)n + 1);
            if (text != NULL && fread(text, 1, (size_t)n, f) == (size_t)n) {
                text[n] = '\0';
                *size = (size_t)n;
            } else {
                free(text);
                text = NULL;
            }
        }
    }
    fclose(f);
    if (text == NULL) snprintf(why, why_cap, "%s: cannot read it", path);
    return text;
}

static int write_text(const char *path, const char *text, char *why, size_t why_cap)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        snprintf(why, why_cap, "%s: %s", path, strerror(errno));
        return 0;
    }
    const size_t n = strlen(text);
    const int ok = fwrite(text, 1, n, f) == n;
    if (fclose(f) != 0 || !ok) {
        snprintf(why, why_cap, "%s: cannot write it", path);
        return 0;
    }
    return 1;
}

static void trim(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    char *start = s;
    while (*start != '\0' && isspace((unsigned char)*start)) ++start;
    memmove(s, start, strlen(start) + 1);
}

/* the value of key `key` in project.ini text, copied to out; 1 when given */
static int ini_value(const char *text, const char *key, char *out, size_t cap)
{
    const size_t n = strlen(key);
    for (const char *line = text; *line != '\0';) {
        const char *end = strchr(line, '\n');
        const size_t len = end != NULL ? (size_t)(end - line) : strlen(line);
        if (len > n && strncmp(line, key, n) == 0 && line[n] == '=') {
            char buf[MOD_INI_DESCRIPTION_MAX + PROJECT_TEXT_MAX];   /* the longest value: a description */
            const size_t take = len - n - 1 < sizeof buf - 1 ? len - n - 1 : sizeof buf - 1;
            memcpy(buf, line + n + 1, take);
            buf[take] = '\0';
            trim(buf);
            snprintf(out, cap, "%s", buf);
            return 1;
        }
        if (end == NULL) break;
        line = end + 1;
    }
    return 0;
}

const char *const PROJECT_EDGES[] = { "grass", "gravel", "sand", "snow", "dirt", "water", NULL };

/* what each verge word does in the game (game/race/race_state.c, track_traits.c): grip, drag, sound and dust off the road; none changes the picture, which is the art's */
const char *project_edge_help(const char *edge)
{
    static const char *const HELP[] = {
        "Grass: off the road the car grips a little more than on it. No extra sound.",
        "Gravel: off the road the car grips less and slows down; the gravel sound.",
        "Sand: off the road the car slows down hard and kicks up dust.",
        "Snow: off the road the car grips less and slows down.",
        "Dirt: off the road the car grips little; how it drives depends on the race raced before.",
        "Water: off the road the car grips as on grass; the water sound.",
    };
    if (edge == NULL) return NULL;
    for (int i = 0; PROJECT_EDGES[i] != NULL; ++i)
        if (strcmp(edge, PROJECT_EDGES[i]) == 0) return HELP[i];
    return NULL;
}

static int edge_ok(const char *word)
{
    for (int i = 0; PROJECT_EDGES[i] != NULL; ++i)
        if (strcmp(word, PROJECT_EDGES[i]) == 0) return 1;
    return 0;
}

/* times=: some of dawn, day, dusk and night with commas, each once; "" too (the key unset) */
static int times_ok(const char *text)
{
    static const char *const WORDS[] = { "dawn", "day", "dusk", "night" };
    unsigned seen = 0;
    for (const char *at = text; *at != '\0';) {
        const size_t n = strcspn(at, ",");
        unsigned bit = 0;
        for (unsigned i = 0; i < 4; ++i)
            if (strlen(WORDS[i]) == n && strncmp(at, WORDS[i], n) == 0) bit = 1u << i;
        if (bit == 0 || (seen & bit) != 0 || (at[n] == ',' && at[n + 1] == '\0')) return 0;
        seen |= bit;
        at += n + (at[n] == ',' ? 1 : 0);
    }
    return 1;
}

/* `value` is digits alone, from `min` to `max` */
static int number_in(const char *value, long min, long max)
{
    char *end;
    const long n = strtol(value, &end, 10);
    return value[0] >= '0' && value[0] <= '9' && *end == '\0' && n >= min && n <= max;
}

/* four percentages from 1 to 99, each above the one before: track_piece.c's splits= */
static int splits_ok(const char *value)
{
    long above = 0;
    for (int k = 0; k < 4; ++k) {
        char *end;
        const long n = strtol(value, &end, 10);
        if (value[0] < '0' || value[0] > '9' || n <= above || n > 99 || *end != (k < 3 ? ',' : '\0')) return 0;
        above = n, value = end + 1;
    }
    return 1;
}

/* a Gameplay key's value is one the piece takes; `why` says which are */
static int gameplay_ok(const char *key, const char *value, char *why, size_t why_cap)
{
    const char *takes = NULL;
    if (strcmp(key, "road") == 0) takes = strcmp(value, "asphalt") == 0 || strcmp(value, "dirt") == 0 ? NULL : "asphalt or dirt";
    else if (strcmp(key, "traits_from") == 0)
        takes = value[0] == '\0' || strcmp(value, "city") == 0 || strcmp(value, "coastal") == 0 || strcmp(value, "alpine") == 0 ? NULL : "city, coastal or alpine";
    else if (strcmp(key, "laps") == 0) takes = value[0] == '\0' || strcmp(value, "short") == 0 || strcmp(value, "long") == 0 ? NULL : "short or long";
    else if (strcmp(key, "traffic") == 0 || strcmp(key, "police") == 0 || strcmp(key, "sound_gravel") == 0 || strcmp(key, "sound_water") == 0 || strcmp(key, "rally_dust") == 0)
        takes = value[0] == '\0' || strcmp(value, "yes") == 0 || strcmp(value, "no") == 0 ? NULL : "yes or no";
    else if (strcmp(key, "ground") == 0)
        takes = value[0] == '\0' || strcmp(value, "verge") == 0 || strcmp(value, "dirt") == 0 || strcmp(value, "sand") == 0 || strcmp(value, "grass") == 0 ? NULL : "verge, dirt, sand or grass";
    else if (strcmp(key, "start") == 0) takes = value[0] == '\0' || number_in(value, RACE_GRID_FRONT, TRACK_PIECE_POINT_MAX) ? NULL : "a point from 32 to 2000";
    else if (strcmp(key, "run_off") == 0) takes = value[0] == '\0' || number_in(value, TRACK_PIECE_RUN_OFF_MIN, TRACK_PIECE_POINT_MAX) ? NULL : "a number of points from 60 to 2000";
    else if (strcmp(key, "splits") == 0) takes = value[0] == '\0' || splits_ok(value) ? NULL : "four rising percentages from 1 to 99 (20,40,60,80)";
    else if (strcmp(key, "times") == 0) takes = times_ok(value) ? NULL : "some of dawn, day, dusk and night, each once";
    else if (strcmp(key, "length") == 0) takes = strlen(value) <= MOD_INI_FIGURE_MAX && strpbrk(value, "\r\n") == NULL ? NULL : "one line of up to 16 bytes";
    else takes = "a key of the Gameplay step";
    if (takes == NULL) return 1;
    snprintf(why, why_cap, "project.ini: %s=%s is not %s", key, value, takes);
    return 0;
}

/* the key's value into `out` (`cap` bytes), `fallback` when the line is not there; 0 with `why` when the piece would refuse it */
static int parse_gameplay(const char *text, const char *key, const char *fallback, char *out, size_t cap, char *why, size_t why_cap)
{
    char value[PROJECT_TEXT_MAX];
    snprintf(value, sizeof value, "%s", fallback);
    ini_value(text, key, value, sizeof value);
    if (!gameplay_ok(key, value, why, why_cap)) return 0;
    snprintf(out, cap, "%.*s", (int)cap - 1, value);
    return 1;
}

static int parse_project(const char *text, Project *p, char *why, size_t why_cap)
{
    memset(p, 0, sizeof *p);
    if (!ini_value(text, "id", p->id, sizeof p->id) || !mod_ini_id_ok(p->id)) {
        snprintf(why, why_cap, "project.ini: id must be given, of a-z 0-9 and '-', up to %d", MOD_INI_ID_MAX);
        return 0;
    }
    if (!ini_value(text, "name", p->name, sizeof p->name)) snprintf(p->name, sizeof p->name, "%s", p->id);
    ini_value(text, "author", p->author, sizeof p->author);
    ini_value(text, "licence", p->licence, sizeof p->licence);
    ini_value(text, "description", p->description, sizeof p->description);
    if (!ini_value(text, "stem", p->stem, sizeof p->stem)) snprintf(p->stem, sizeof p->stem, "EDIT");
    if (!track_piece_stem_ok(p->stem)) {
        snprintf(why, why_cap, "project.ini: stem '%s' must be 1..%d of A-Z and 0-9, not beginning AL, CL, CY or TR", p->stem, TRACK_PIECE_STEM_MAX);
        return 0;
    }
    ini_value(text, "art", p->art, sizeof p->art);
    char edge[PROJECT_TEXT_MAX] = "grass";
    ini_value(text, "edge", edge, sizeof edge);
    if (!edge_ok(edge)) {
        snprintf(why, why_cap, "project.ini: edge=%s is not grass, gravel, sand, snow, dirt or water", edge);
        return 0;
    }
    snprintf(p->edge, sizeof p->edge, "%s", edge);
    return parse_gameplay(text, "road", "asphalt", p->road, sizeof p->road, why, why_cap) &&
           parse_gameplay(text, "traits_from", "", p->traits_from, sizeof p->traits_from, why, why_cap) &&
           parse_gameplay(text, "times", "", p->times, sizeof p->times, why, why_cap) &&
           parse_gameplay(text, "length", "", p->length, sizeof p->length, why, why_cap) &&
           parse_gameplay(text, "laps", "", p->laps, sizeof p->laps, why, why_cap) &&
           parse_gameplay(text, "traffic", "", p->traffic, sizeof p->traffic, why, why_cap) &&
           parse_gameplay(text, "police", "", p->police, sizeof p->police, why, why_cap) &&
           parse_gameplay(text, "ground", "", p->ground, sizeof p->ground, why, why_cap) &&
           parse_gameplay(text, "sound_gravel", "", p->sound_gravel, sizeof p->sound_gravel, why, why_cap) &&
           parse_gameplay(text, "sound_water", "", p->sound_water, sizeof p->sound_water, why, why_cap) &&
           parse_gameplay(text, "rally_dust", "", p->rally_dust, sizeof p->rally_dust, why, why_cap) &&
           parse_gameplay(text, "start", "", p->start, sizeof p->start, why, why_cap) &&
           parse_gameplay(text, "run_off", "", p->run_off, sizeof p->run_off, why, why_cap) &&
           parse_gameplay(text, "splits", "", p->splits, sizeof p->splits, why, why_cap);
}

/* the numbers of the JSON array `[[x, z], ...]` after "points" (version 5: `[[x, z, h], ...]`, a pair there is height 0), into trace; 1 when well formed. A height is finite and
 * within TRACE_HEIGHT_MAX_M, and only a version 5 file has one. */
static int parse_points(const char *text, int version, Trace *t, char *why, size_t why_cap)
{
    const char *p = strstr(text, "\"points\"");
    p = p != NULL ? strchr(p, '[') : NULL;
    if (p == NULL) {
        snprintf(why, why_cap, "trace.json: no \"points\" array");
        return 0;
    }
    ++p;
    int cap = 0, closed = 0;
    t->points = NULL;
    t->count = 0;
    for (;;) {
        while (*p != '\0' && (isspace((unsigned char)*p) || *p == ',')) ++p;
        if (*p == ']') {
            closed = 1;
            break;
        }
        if (*p != '[') break;
        ++p;
        char *end = NULL;
        const double x = strtod(p, &end);
        if (end == p) break;
        p = end;
        while (*p != '\0' && (isspace((unsigned char)*p) || *p == ',')) ++p;
        const double z = strtod(p, &end);
        if (end == p) break;
        p = end;
        while (isspace((unsigned char)*p)) ++p;
        double h = 0;
        if (*p == ',') {   /* a third number: the height */
            ++p;
            h = strtod(p, &end);
            if (end == p) break;
            p = end;
            while (isspace((unsigned char)*p)) ++p;
            if (version < 5) {
                snprintf(why, why_cap, "trace.json: point %d has a height, which only a version 5 file has", t->count);
                free(t->points);
                t->points = NULL;
                t->count = 0;
                return 0;
            }
            if (!(fabs(h) <= TRACE_HEIGHT_MAX_M)) {   /* also false for a number that is not finite */
                snprintf(why, why_cap, "trace.json: point %d: the height must be a number within %.0f m of the start", t->count, TRACE_HEIGHT_MAX_M);
                free(t->points);
                t->points = NULL;
                t->count = 0;
                return 0;
            }
        }
        if (*p != ']') break;
        ++p;
        if (t->count == cap) {
            const int grown = cap == 0 ? 16 : cap * 2;
            TracePoint *more = realloc(t->points, sizeof *more * (size_t)grown);
            if (more == NULL) {
                snprintf(why, why_cap, "trace.json: out of memory");
                free(t->points);
                t->points = NULL;
                return 0;
            }
            t->points = more;
            cap = grown;
        }
        t->points[t->count].x = x;
        t->points[t->count].z = z;
        t->points[t->count].h = h;
        ++t->count;
        if (t->count > PROJECT_POINTS_MAX) break;
    }
    if (!closed || t->count < TRACE_POINTS_MIN || t->count > PROJECT_POINTS_MAX) {
        snprintf(why, why_cap, "trace.json: the points array must hold %d..%d [x, z] pairs and close", TRACE_POINTS_MIN, PROJECT_POINTS_MAX);
        free(t->points);
        t->points = NULL;
        t->count = 0;
        return 0;
    }
    return 1;
}

const char *const PROJECT_ROAD_TIP = "Width of the tarmac, edge to edge. Beyond it the surface changes and the barriers start further out. Default 10 m. A width set on a point in Points takes over from there.";

double project_road_metres(double width_byte)
{
    return width_byte / 4.0;
}

double project_width_from_road(double metres)
{
    return metres * 4.0;
}

static int parse_width(const char *text, double *width, char *why, size_t why_cap)
{
    const char *p = strstr(text, "\"width\"");
    p = p != NULL ? strchr(p, ':') : NULL;
    char *end = NULL;
    const double w = p != NULL ? strtod(p + 1, &end) : DEFAULT_WIDTH;
    if (p != NULL && end == p + 1) {
        snprintf(why, why_cap, "trace.json: width is not a number");
        return 0;
    }
    if (w < PROJECT_WIDTH_MIN || w > PROJECT_WIDTH_MAX) {
        snprintf(why, why_cap, "trace.json: width %g is outside %d..%d", w, PROJECT_WIDTH_MIN, PROJECT_WIDTH_MAX);
        return 0;
    }
    *width = w;
    return 1;
}

/* trace.json's version: none or 1 is the first Studio's, 2 has the road keys, 3 their shoulder surfaces, a newer one was written by a Studio that knows more than this one */
static int parse_version(const char *text, int *version, char *why, size_t why_cap)
{
    *version = 1;
    const char *p = strstr(text, "\"version\"");
    p = p != NULL ? strchr(p, ':') : NULL;
    if (p == NULL) return 1;
    char *end = NULL;
    const double v = strtod(p + 1, &end);
    if (end == p + 1 || v < 1 || v != floor(v)) {
        snprintf(why, why_cap, "trace.json: version is not a whole number from 1");
        return 0;
    }
    if (v > PROJECT_TRACE_VERSION) {
        snprintf(why, why_cap, "trace.json: version %.0f is newer than the version %d this Studio reads: update Studio", v, PROJECT_TRACE_VERSION);
        return 0;
    }
    *version = (int)v;
    return 1;
}

/* version 6's "closed": 0 or 1; a file without it is an open road */
static int parse_closed(const char *text, int version, int *closed, char *why, size_t why_cap)
{
    *closed = 0;
    const char *p = version >= 6 ? strstr(text, "\"closed\"") : NULL;
    p = p != NULL ? strchr(p, ':') : NULL;
    if (p == NULL) return 1;
    char *end = NULL;
    const double v = strtod(p + 1, &end);
    if (end == p + 1 || (v != 0 && v != 1)) {
        snprintf(why, why_cap, "trace.json: closed is 0 or 1");
        return 0;
    }
    *closed = v == 1;
    return 1;
}

/* a number after "name" inside the object text `obj`: 1 when there is one, 0 when the name is not there, -1 when its value is no number ("abc", null) */
static int object_value(const char *obj, const char *name, double *value)
{
    char key[32];
    snprintf(key, sizeof key, "\"%s\"", name);
    const char *p = strstr(obj, key);
    p = p != NULL ? strchr(p, ':') : NULL;
    if (p == NULL) return 0;
    char *end = NULL;
    *value = strtod(p + 1, &end);
    return end != p + 1 ? 1 : -1;
}

/* a number after "name" inside the object text `obj`; 1 when there is one */
static int object_number(const char *obj, const char *name, double *value)
{
    return object_value(obj, name, value) == 1;
}

/* a string after "name" inside the object text `obj` into `out` (cap bytes): 1 when there is one, 0 when the name is not there, -1 when its value is no string */
static int object_string(const char *obj, const char *name, char *out, size_t cap)
{
    char key[40];
    snprintf(key, sizeof key, "\"%s\"", name);
    const char *p = strstr(obj, key);
    p = p != NULL ? strchr(p + strlen(key), ':') : NULL;
    if (p == NULL) return 0;
    ++p;
    while (isspace((unsigned char)*p)) ++p;
    const char *end = *p == '"' ? strchr(p + 1, '"') : NULL;
    if (end == NULL || (size_t)(end - p - 1) >= cap) return -1;
    memcpy(out, p + 1, (size_t)(end - p - 1));
    out[end - p - 1] = '\0';
    return 1;
}

/* a side's shoulder surface of a key (version 3): "verge" or "tarmac"; none is TRACE_SURFACE_INHERIT. 0 with `why` for another value */
static int parse_surface(const char *obj, const char *name, double point, TraceSurface *out, char *why, size_t why_cap)
{
    char value[16];
    const int found = object_string(obj, name, value, sizeof value);
    *out = TRACE_SURFACE_INHERIT;
    if (found == 0) return 1;
    if (found > 0 && strcmp(value, "verge") == 0) *out = TRACE_SURFACE_VERGE;
    else if (found > 0 && strcmp(value, "tarmac") == 0) *out = TRACE_SURFACE_TARMAC;
    else {
        snprintf(why, why_cap, "trace.json: the road key on point %.0f has %s \"%s\": it is \"verge\" or \"tarmac\"", point, name, found > 0 ? value : "(not a string)");
        return 0;
    }
    return 1;
}

/* a key's lanes (version 3, step 4): "1+1", "1+2" or "2+1" into *lanes, 0 when the key has none; 0 with `why` for another value */
static int parse_lanes(const char *obj, double point, int *lanes, char *why, size_t why_cap)
{
    static const struct { const char *name; int lanes; } NAMES[] = { { "1+1", TRACK_GEN_LANES_1_1 }, { "1+2", TRACK_GEN_LANES_1_2 }, { "2+1", TRACK_GEN_LANES_2_1 } };
    char value[16];
    const int found = object_string(obj, "lanes", value, sizeof value);
    *lanes = 0;
    if (found == 0) return 1;
    for (size_t i = 0; found > 0 && i < sizeof NAMES / sizeof NAMES[0]; ++i)
        if (strcmp(value, NAMES[i].name) == 0) *lanes = NAMES[i].lanes;
    if (*lanes != 0) return 1;
    snprintf(why, why_cap, "trace.json: the road key on point %.0f has lanes \"%s\": it is \"1+1\", \"1+2\" or \"2+1\"", point, found > 0 ? value : "(not a string)");
    return 0;
}

enum { KEY_OBJECT_MAX = 768 };   /* the longest {...} of a key read: a full key (the width, the surfaces, every side value, the bank and the fence step's) is
                                    * about 420 characters */

/* the side fields of trace.json (version 3, step 3): [TRACE_SIDE_*][side] */
static const char *const SIDE_FIELD[TRACE_SIDE_FIELDS][2] = {
    { "shoulder_l_m", "shoulder_r_m" }, { "barrier_l_m", "barrier_r_m" }, { "wall_l", "wall_r" }, { "fence_l", "fence_r" },
};

/* the word after "name": inside `obj`: 1 with it in `out` ("hard", "true"; a string's quotes dropped), 0 when there is no such field */
static int object_word(const char *obj, const char *name, char *out, size_t cap)
{
    char key[40];
    snprintf(key, sizeof key, "\"%s\"", name);
    const char *p = strstr(obj, key);
    p = p != NULL ? strchr(p + strlen(key), ':') : NULL;
    if (p == NULL) return 0;
    ++p;
    while (isspace((unsigned char)*p)) ++p;
    const int quoted = *p == '"';
    p += quoted;
    size_t n = 0;
    while (p[n] != '\0' && (quoted ? p[n] != '"' : (isalnum((unsigned char)p[n]) || p[n] == '.' || p[n] == '-'))) ++n;
    snprintf(out, cap, "%.*s", (int)(n < cap ? n : cap - 1), p);
    return 1;
}

/* the side values of a key object (version 3, step 3) into `k`; 0 with `why` for a wall that is not "hard" or "soft", a fence that is not true or false */
static int parse_key_sides(const char *obj, double point, TraceKey *k, char *why, size_t why_cap)
{
    for (int f = 0; f < TRACE_SIDE_FIELDS; ++f)
        for (int side = 0; side < 2; ++side) {
            double v = 0;
            char word[32];
            if (f == TRACE_SIDE_SHOULDER || f == TRACE_SIDE_BARRIER) {
                const int at = object_value(obj, SIDE_FIELD[f][side], &v);
                if (at < 0) {
                    snprintf(why, why_cap, "trace.json: the road key on point %.0f has a %s that is not a number of metres", point, SIDE_FIELD[f][side]);
                    return 0;
                }
                if (at == 0) continue;
            } else if (!object_word(obj, SIDE_FIELD[f][side], word, sizeof word)) {
                continue;
            } else if (f == TRACE_SIDE_WALL) {
                if (strcmp(word, "hard") != 0 && strcmp(word, "soft") != 0) {
                    snprintf(why, why_cap, "trace.json: the road key on point %.0f has %s \"%s\": hard or soft", point, SIDE_FIELD[f][side], word);
                    return 0;
                }
                v = strcmp(word, "hard") == 0 ? TRACK_GEN_WALL_HARD : TRACK_GEN_WALL_SOFT;
            } else {
                if (strcmp(word, "true") != 0 && strcmp(word, "false") != 0) {
                    snprintf(why, why_cap, "trace.json: the road key on point %.0f has %s %s: true or false", point, SIDE_FIELD[f][side], word);
                    return 0;
                }
                v = strcmp(word, "true") == 0;
            }
            k->has |= TRACE_KEY_SIDE(f, side);
            k->side[f][side] = v;
        }
    return 1;
}

/* the fence step's values of a key object (version 4) into `k`: "fence_height" low / tall, "fence_art" planks / rail / parapet, "barrier_l_custom" and
 * "barrier_r_custom" true / false; 0 with `why` naming the field and the word for another value */
static int parse_key_fence(const char *obj, double point, TraceKey *k, char *why, size_t why_cap)
{
    static const char *const HEIGHT[] = { "low", "tall" }, *const ART[TRACE_FENCE_PICTURES] = { "planks", "rail", "parapet" };
    static const char *const CUSTOM[2] = { "barrier_l_custom", "barrier_r_custom" };
    char word[32];
    if (object_word(obj, "fence_height", word, sizeof word)) {
        int v = -1;
        for (int i = 0; i < 2; ++i) if (strcmp(word, HEIGHT[i]) == 0) v = i;
        if (v < 0) return snprintf(why, why_cap, "trace.json: the road key on point %.0f has fence_height \"%s\": low or tall", point, word), 0;
        k->has |= TRACE_KEY_FENCE_HEIGHT, k->fence_tall = v;
    }
    if (object_word(obj, "fence_art", word, sizeof word)) {
        int v = -1;
        for (int i = 0; i < TRACE_FENCE_PICTURES; ++i) if (strcmp(word, ART[i]) == 0) v = i;
        if (v < 0) return snprintf(why, why_cap, "trace.json: the road key on point %.0f has fence_art \"%s\": planks, rail or parapet", point, word), 0;
        k->has |= TRACE_KEY_FENCE_ART, k->fence_art = v;
    }
    for (int side = 0; side < 2; ++side) {
        if (!object_word(obj, CUSTOM[side], word, sizeof word)) continue;
        if (strcmp(word, "true") != 0 && strcmp(word, "false") != 0)
            return snprintf(why, why_cap, "trace.json: the road key on point %.0f has %s %s: true or false", point, CUSTOM[side], word), 0;
        k->has |= TRACE_KEY_BARRIER_CUSTOM(side), k->barrier_custom[side] = strcmp(word, "true") == 0;
    }
    return 1;
}

/* a file from before the fence step (version 3 or less) had no Custom: a barrier key was the barrier from the start (blended from the template's), so a side
 * with one is Custom from point 0, and the road is built as before. 0 when out of memory */
static int old_barriers_custom(Trace *t)
{
    for (int side = 0; side < 2; ++side) {
        int any = 0;
        for (int k = 0; k < t->key_count; ++k) any |= (t->keys[k].has & TRACE_KEY_SIDE(TRACE_SIDE_BARRIER, side)) != 0;
        if (any && !track_trace_key_set_fence(&t->keys, &t->key_count, &t->key_cap, 0, TRACE_KEY_BARRIER_CUSTOM(side), 1)) return 0;
    }
    return 1;
}

/* the objects of the JSON array after "keys" (version 2 on): [{"point": 3, "width_m": 14.0, "shoulder_l_surface": "tarmac"}, ...] into trace->keys; the
 * surfaces and the road's sides (step 3) are version 3's. A field this version does not know is left alone (the next steps' fields are additive); a key that sets nothing this version
 * knows is no key. 1 when well formed and every key is on a point and in the road's range */
static int parse_keys(const char *text, int version, Trace *t, char *why, size_t why_cap)
{
    const char *p = strstr(text, "\"keys\"");
    p = p != NULL ? strchr(p, '[') : NULL;
    if (p == NULL) return 1;
    ++p;
    for (;;) {
        while (*p != '\0' && (isspace((unsigned char)*p) || *p == ',')) ++p;
        if (*p == ']') return 1;
        const char *close = *p == '{' ? strchr(p, '}') : NULL;
        if (close == NULL || (size_t)(close - p) >= KEY_OBJECT_MAX) {
            snprintf(why, why_cap, "trace.json: the keys array must hold {...} objects of at most %d characters, and close", KEY_OBJECT_MAX - 1);
            return 0;
        }
        char obj[KEY_OBJECT_MAX];
        memcpy(obj, p, (size_t)(close - p));
        obj[close - p] = '\0';
        p = close + 1;
        double point = 0, metres = 0;
        if (!object_number(obj, "point", &point) || point != floor(point)) {
            snprintf(why, why_cap, "trace.json: a road key has no point number");
            return 0;
        }
        const int width_at = object_value(obj, "width_m", &metres), has_width = width_at == 1;
        if (width_at < 0) {
            snprintf(why, why_cap, "trace.json: the road key on point %.0f has a width_m that is not a number of metres", point);
            return 0;
        }
        TraceSurface left = TRACE_SURFACE_INHERIT, right = TRACE_SURFACE_INHERIT;
        if (version >= 3 && (!parse_surface(obj, "shoulder_l_surface", point, &left, why, why_cap) || !parse_surface(obj, "shoulder_r_surface", point, &right, why, why_cap)))
            return 0;
        const int has_surface = left != TRACE_SURFACE_INHERIT || right != TRACE_SURFACE_INHERIT;
        TraceKey sides;   /* the road's sides (step 3) */
        memset(&sides, 0, sizeof sides);
        if (version >= 3 && !parse_key_sides(obj, point, &sides, why, why_cap)) return 0;
        double bank = 0;   /* the bank: version 3's too */
        const int bank_at = version >= 3 ? object_value(obj, "bank_deg", &bank) : 0, has_bank = bank_at == 1;
        if (bank_at < 0) {
            snprintf(why, why_cap, "trace.json: the road key on point %.0f has a bank_deg that is not a number of degrees", point);
            return 0;
        }
        if (has_bank) sides.has |= TRACE_KEY_BANK, sides.bank_deg = bank;
        if (version >= 4 && !parse_key_fence(obj, point, &sides, why, why_cap)) return 0;
        int lanes = 0;
        if (version >= 3 && !parse_lanes(obj, point, &lanes, why, why_cap)) return 0;
        if (!has_width && !has_surface && sides.has == 0 && lanes == 0) continue;
        if (point < 0 || point >= t->count) {
            snprintf(why, why_cap, "trace.json: a road key is on point %.0f, and the trace has points 0..%d", point, t->count - 1);
            return 0;
        }
        sides.point = (int)point;   /* only now: a point out of range (1e999 is inf, a whole number) is no int */
        if (has_width && !(metres >= TRACE_ROAD_MIN_M && metres <= TRACE_ROAD_MAX_M)) {
            snprintf(why, why_cap, "trace.json: the road key on point %.0f has width %g m, outside %g..%g m", point, metres, TRACE_ROAD_MIN_M, TRACE_ROAD_MAX_M);
            return 0;
        }
        if (track_trace_key_find(t->keys, t->key_count, (int)point) >= 0) {
            snprintf(why, why_cap, "trace.json: point %.0f has a road key twice", point);
            return 0;
        }
        ExchangeError err;
        if (!trace_sides_check(t->count, &sides, 1, &err) || !trace_bank_check(t->count, &sides, 1, &err)) {
            snprintf(why, why_cap, "trace.json: %s", err.message);
            return 0;
        }
        int stored = !(has_width && !track_trace_key_set_width(&t->keys, &t->key_count, &t->key_cap, (int)point, metres)) &&
                     track_trace_key_set_surface(&t->keys, &t->key_count, &t->key_cap, (int)point, TRACK_GEN_LEFT, left) &&
                     track_trace_key_set_surface(&t->keys, &t->key_count, &t->key_cap, (int)point, TRACK_GEN_RIGHT, right);
        for (int f = 0; f < TRACE_SIDE_FIELDS; ++f)
            for (int side = 0; side < 2; ++side)
                if (stored && (sides.has & TRACE_KEY_SIDE(f, side)))
                    stored = track_trace_key_set_side(&t->keys, &t->key_count, &t->key_cap, (int)point, f, side, sides.side[f][side]);
        if (stored && has_bank) stored = track_trace_key_set_bank(&t->keys, &t->key_count, &t->key_cap, (int)point, bank);
        if (stored && lanes != 0) stored = track_trace_key_set_lanes(&t->keys, &t->key_count, &t->key_cap, (int)point, lanes);
        static const unsigned FENCE_BITS[] = { TRACE_KEY_FENCE_HEIGHT, TRACE_KEY_FENCE_ART, TRACE_KEY_BARRIER_CUSTOM(0), TRACE_KEY_BARRIER_CUSTOM(1) };
        for (size_t b = 0; b < sizeof FENCE_BITS / sizeof FENCE_BITS[0]; ++b) {
            const unsigned bit = FENCE_BITS[b];
            if (!stored || !(sides.has & bit)) continue;
            const int v = bit == TRACE_KEY_FENCE_HEIGHT ? sides.fence_tall : bit == TRACE_KEY_FENCE_ART ? sides.fence_art : sides.barrier_custom[bit == TRACE_KEY_BARRIER_CUSTOM(1)];
            stored = track_trace_key_set_fence(&t->keys, &t->key_count, &t->key_cap, (int)point, bit, v);
        }
        if (!stored) {
            snprintf(why, why_cap, "trace.json: out of memory");
            return 0;
        }
    }
}

/* version 7's "scenery": [{"node": 12, "side_m": 8, "height_m": 0, "turn_deg": 0, "picture": 0}, ...]; node and picture are needed, the rest are 0. The
 * node is checked against the road when it is built */
static int parse_scenery(const char *text, Trace *t, char *why, size_t why_cap)
{
    const char *p = strstr(text, "\"scenery\"");
    p = p != NULL ? strchr(p, '[') : NULL;
    if (p == NULL) return 1;
    ++p;
    static const char *const NAME[] = { "side_m", "height_m", "turn_deg" };
    static const double MOST[] = { TRACK_SCENERY_SIDE_MAX_M, TRACK_SCENERY_HEIGHT_MAX_M, 360 };
    for (;;) {
        while (*p != '\0' && (isspace((unsigned char)*p) || *p == ',')) ++p;
        if (*p == ']') return 1;
        const char *close = *p == '{' ? strchr(p, '}') : NULL;
        if (close == NULL || (size_t)(close - p) >= KEY_OBJECT_MAX || t->scenery_count == TRI_SCENERY_MAX) {
            snprintf(why, why_cap, "trace.json: the scenery array holds at most %d {...} objects, and closes", TRI_SCENERY_MAX);
            return 0;
        }
        char obj[KEY_OBJECT_MAX];
        memcpy(obj, p, (size_t)(close - p));
        obj[close - p] = '\0';
        p = close + 1;
        double node = -1, picture = -1, value[3] = { 0, 0, 0 };
        if (!object_number(obj, "node", &node) || !(node >= 0 && node < TRI_NODE_CAPACITY) || node != floor(node)) {
            snprintf(why, why_cap, "trace.json: scenery object %d needs a node, a whole number from 0", t->scenery_count);
            return 0;
        }
        if (!object_number(obj, "picture", &picture) || !(picture >= 0 && picture < TRACK_SCENERY_PICTURES_MAX) || picture != floor(picture)) {
            snprintf(why, why_cap, "trace.json: scenery object %d needs a picture, 0..%d", t->scenery_count, TRACK_SCENERY_PICTURES_MAX - 1);
            return 0;
        }
        for (int i = 0; i < 3; ++i) {
            const char *given = strstr(obj, NAME[i]);
            if (given != NULL && (!object_number(obj, NAME[i], &value[i]) || !(fabs(value[i]) <= MOST[i]))) {
                snprintf(why, why_cap, "trace.json: scenery object %d: %s is a number within %.0f", t->scenery_count, NAME[i], MOST[i]);
                return 0;
            }
        }
        TrackSceneryItem *more = realloc(t->scenery, sizeof *more * (size_t)(t->scenery_count + 1));
        if (more == NULL) {
            snprintf(why, why_cap, "trace.json: out of memory");
            return 0;
        }
        t->scenery = more;
        t->scenery[t->scenery_count++] = (TrackSceneryItem){ .node = (int)node, .side_m = value[0], .height_m = value[1], .turn_deg = value[2], .picture = (int)picture };
    }
}

int project_open(const char *dir, Project *out, Trace *trace, char *why, size_t why_cap)
{
    char path[PATH_MAX_LEN];
    size_t size = 0;
    snprintf(path, sizeof path, "%s/project.ini", dir);
    char *ini = read_text(path, &size, why, why_cap);
    if (ini == NULL) return 0;
    const int ok_ini = parse_project(ini, out, why, why_cap);
    free(ini);
    if (!ok_ini) return 0;
    snprintf(path, sizeof path, "%s/trace.json", dir);
    char *json = read_text(path, &size, why, why_cap);
    if (json == NULL) return 0;
    trace->points = NULL;
    trace->count = 0;
    trace->keys = NULL;
    trace->key_count = trace->key_cap = 0;
    trace->closed = 0;
    trace->scenery = NULL;
    trace->scenery_count = 0;
    int version = 1;
    const int ok = parse_version(json, &version, why, why_cap) && parse_width(json, &trace->width, why, why_cap) && parse_closed(json, version, &trace->closed, why, why_cap) && parse_points(json, version, trace, why, why_cap) &&
                   (version < 2 || parse_keys(json, version, trace, why, why_cap)) &&   // keys are version 2's: an older file with a "keys" array has none
                   (version < 7 || parse_scenery(json, trace, why, why_cap)) &&
                   (version >= 4 || old_barriers_custom(trace) || (snprintf(why, why_cap, "trace.json: out of memory"), 0));
    free(json);
    if (!ok) {   // what was read before the fault goes with it
        free(trace->points);
        free(trace->keys);
        free(trace->scenery);
        trace->points = NULL;
        trace->keys = NULL;
        trace->scenery = NULL;
        trace->count = trace->key_count = trace->key_cap = trace->scenery_count = 0;
    }
    return ok;
}


/* `text` into `path` through a temporary file, then renamed: a write that fails leaves the old file as it was, not a short one */
static int write_atomic(const char *path, const void *bytes, size_t size, char *why, size_t why_cap)
{
    char tmp[PATH_MAX_LEN];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    const int ok = f != NULL && fwrite(bytes, 1, size, f) == size;
    const int closed = f == NULL || fclose(f) == 0;
    if (!ok || !closed || rename(tmp, path) != 0) {
        snprintf(why, why_cap, "%s: cannot write it", path);
        remove(tmp);
        return 0;
    }
    return 1;
}

static int copy_file(const char *from, const char *to, char *why, size_t why_cap)
{
    size_t size = 0;
    char *bytes = read_text(from, &size, why, why_cap);   /* the art is binary: read_text keeps every byte (and adds a NUL beyond them) */
    if (bytes == NULL) return 0;
    const int ok = write_atomic(to, bytes, size, why, why_cap);
    free(bytes);
    return ok;
}

/* the start of the line of `ini` that begins with `key` (key and '='), or NULL */
static char *line_of(char *ini, const char *key)
{
    const size_t n = strlen(key);
    for (char *line = ini; *line != '\0';) {
        if (strncmp(line, key, n) == 0 && line[n] == '=') return line;
        char *end = strchr(line, '\n');
        if (end == NULL) break;
        line = end + 1;
    }
    return NULL;
}

/* the project's own copy of the generic art, made when it is not there: `art` (project.ini's art=) is empty, names it as GENERIC.FAM, or names the
 * ../generic-straight/GENERIC.FAM the first Studio wrote, which only the source tree had. The author's own art= is never touched. */
static int adopt_art(const char *dir, const char *ini_path, const char *ini, const char *generic, char *why, size_t why_cap)
{
    char art[PROJECT_PATH_MAX], path[PATH_MAX_LEN];
    if (!ini_value(ini, "art", art, sizeof art)) return 1;
    if (art[0] != '\0' && strcmp(art, GENERIC_ART) != 0 && strcmp(art, LEGACY_ART) != 0) return 1;
    snprintf(path, sizeof path, "%s/%s", dir, art[0] != '\0' ? art : GENERIC_ART);
    struct stat st;
    if (stat(path, &st) == 0) return 1;
    if (generic == NULL) return 1;   /* the build says the art cannot be read */
    snprintf(path, sizeof path, "%s/%s", dir, GENERIC_ART);
    if (stat(path, &st) != 0 && !copy_file(generic, path, why, why_cap)) return 0;
    if (strcmp(art, GENERIC_ART) == 0) return 1;
    char *copy = strdup(ini);
    char *line = copy != NULL ? line_of(copy, "art") : NULL;
    if (line == NULL) {
        free(copy);
        snprintf(why, why_cap, "%s: no art= line to give the copied art to", ini_path);
        return 0;
    }
    char *end = strchr(line, '\n');
    const size_t cap = strlen(ini) + sizeof GENERIC_ART;
    char *text = malloc(cap);
    if (text == NULL) {
        free(copy);
        snprintf(why, why_cap, "out of memory");
        return 0;
    }
    const int n = snprintf(text, cap, "%.*sart=%s%s", (int)(line - copy), copy, GENERIC_ART, end != NULL ? end : "");
    const int ok = n > 0 && write_atomic(ini_path, text, (size_t)n, why, why_cap);
    free(text);
    free(copy);
    return ok;
}

/* the SHA-256 of every GENERIC.FAM Studio carried before the one it carries now (the road lines' shades, editor/art/README.md): a project's copy that is
 * byte for byte one of these is the author's untouched copy of an old Studio's, and is replaced */
const char *const PROJECT_OLD_ARTS[] = {
    "ad2a9b645848ad93fcb939ac954baf6c543233a28db898b58ab708049617e59d",   /* the first: its road's yellow line went green under a car */
    "a715e01ce5bd6e088e74ad51c0b5d0015de30ec97d138f27499a4f0fd4fc9151",   /* bank 4 a white filler: a tarmac shoulder (phase 2 step 2b) drew white */
    "d0e0c18cafb9303cc73c3344c37b247ecb8d0a86a57ef8f5841698b420dee861",   /* banks 5 and 6 white fillers: a 1+2 stretch's lanes (step 4) drew white */
    "ecb55854df0af20f03359b9e41bf9459ec96ecaadc20a892193e11b3034f8767",   /* no rail or parapet (banks 11, 12): the fence step's pictures could not build */
    "45279ab3c8e41cf23de3a0c390f0780924e70b53ad5ed7d9ddbe92ed9420e2d8",   /* a dark parapet, near the rock verge's shade: a low one hardly showed */
    "72160d0e59695af9e09f520b8b3884e9a4636823979db42efba6ca3d3f195354",   /* no scenery pictures (M9): no object could stand beside the road */
    NULL,
};

static void sha256_of(const void *bytes, size_t size, char out[65])
{
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, bytes, size);
    sha256_hex(&s, out);
}

int project_art_refresh(const char *dir, const char *generic, const char *const old[], char *note, size_t note_cap)
{
    note[0] = '\0';
    if (generic == NULL) return 0;
    char path[PATH_MAX_LEN], why[160], art[PROJECT_PATH_MAX];
    snprintf(path, sizeof path, "%s/project.ini", dir);
    size_t size = 0, copy_size = 0, bundled_size = 0;
    char *ini = read_text(path, &size, why, sizeof why);
    const int own = ini != NULL && ini_value(ini, "art", art, sizeof art) && strcmp(art, GENERIC_ART) == 0;   /* an art= of the author's own is never touched */
    free(ini);
    if (!own) return 0;
    snprintf(path, sizeof path, "%s/%s", dir, GENERIC_ART);
    char *copy = read_text(path, &copy_size, why, sizeof why), *bundled = read_text(generic, &bundled_size, why, sizeof why);
    int replaced = 0;
    if (copy != NULL && bundled != NULL && (copy_size != bundled_size || memcmp(copy, bundled, copy_size) != 0)) {
        char hex[65];
        sha256_of(copy, copy_size, hex);
        int known = 0;
        for (int i = 0; old != NULL && old[i] != NULL; i++) known |= strcmp(old[i], hex) == 0;
        if (known && write_atomic(path, bundled, bundled_size, why, sizeof why)) {
            snprintf(note, note_cap, "art: GENERIC.FAM was the one of an older Studio and is now the current one");
            replaced = 1;
        } else if (!known) {
            snprintf(note, note_cap, "art: this project's GENERIC.FAM is not Studio's (edited, or from another version): left as it is");
        }
    }
    free(copy);
    free(bundled);
    return replaced;
}

int project_art_is_generic(const char *dir, const char *generic)
{
    if (generic == NULL) return 0;
    char path[PATH_MAX_LEN], why[160], art[PROJECT_PATH_MAX];
    snprintf(path, sizeof path, "%s/project.ini", dir);
    size_t size = 0, copy_size = 0, bundled_size = 0;
    char *ini = read_text(path, &size, why, sizeof why);
    const int named = ini != NULL && ini_value(ini, "art", art, sizeof art) && strcmp(art, GENERIC_ART) == 0;
    free(ini);
    if (!named) return 0;
    snprintf(path, sizeof path, "%s/%s", dir, GENERIC_ART);
    char *copy = read_text(path, &copy_size, why, sizeof why), *bundled = read_text(generic, &bundled_size, why, sizeof why);
    const int same = copy != NULL && bundled != NULL && copy_size == bundled_size && memcmp(copy, bundled, copy_size) == 0;
    free(copy);
    free(bundled);
    return same;
}

static int make_dir(const char *dir, char *why, size_t why_cap)
{
    if (mkdir(dir, 0777) == 0 || errno == EEXIST) return 1;
    snprintf(why, why_cap, "%s: %s", dir, strerror(errno));
    return 0;
}

int project_create(const char *dir, const char *id, const char *generic_art, char *why, size_t why_cap)
{
    if (!mod_ini_id_ok(id)) {
        snprintf(why, why_cap, "id '%s' must be of a-z 0-9 and '-', up to %d, not first", id, MOD_INI_ID_MAX);
        return 0;
    }
    if (!make_dir(dir, why, why_cap)) return 0;
    char path[PATH_MAX_LEN], text[1024];
    snprintf(path, sizeof path, "%s/project.ini", dir);
    struct stat st;
    if (stat(path, &st) != 0) {
        snprintf(text, sizeof text,
                 "# Spirited Drive track project: the source. build/ is regenerated by the track editor.\n"
                 "id=%s\nname=%s\nauthor=\nstem=EDIT\nart=%s\n", id, id, generic_art != NULL ? GENERIC_ART : "");
        if (!write_text(path, text, why, why_cap)) return 0;
    }
    char ini_path[PATH_MAX_LEN];
    snprintf(ini_path, sizeof ini_path, "%s", path);
    size_t ini_size = 0;
    char *ini = read_text(ini_path, &ini_size, why, why_cap);
    if (ini == NULL) return 0;
    const int adopted = adopt_art(dir, ini_path, ini, generic_art, why, why_cap);
    free(ini);
    if (!adopted) return 0;
    snprintf(path, sizeof path, "%s/trace.json", dir);
    if (stat(path, &st) != 0) {
        const int count = project_start_points();
        const double length = track_trace_stage_min_length();
        TracePoint *pts = calloc((size_t)count, sizeof *pts);
        if (pts == NULL) {
            snprintf(why, why_cap, "out of memory");
            return 0;
        }
        for (int i = 0; i < count; ++i) pts[i].z = i + 1 < count ? length * i / (count - 1) : length;   /* the last one exactly the length */
        Trace straight = { .points = pts, .count = count, .width = DEFAULT_WIDTH };
        const int saved = project_save_trace(dir, &straight, why, why_cap);
        free(pts);
        return saved;
    }
    return 1;
}

int project_save_loop(const char *dir, char *why, size_t why_cap)
{
    enum { LOOP_SEGMENTS = 64, LOOP_POINTS = 16 };
    const double radius = TRACE_METRES(LOOP_SEGMENTS * 4 * (TRACK_GEN_NODE_LENGTH / 65536.0)) / (2 * acos(-1.0));
    TracePoint pts[LOOP_POINTS];
    memset(pts, 0, sizeof pts);
    for (int i = 0; i < LOOP_POINTS; ++i) {
        const double turn = 2 * acos(-1.0) * i / LOOP_POINTS;
        pts[i].x = round(100 * radius * (1 - cos(turn))) / 100;
        pts[i].z = round(100 * radius * sin(turn)) / 100;
    }
    Trace loop = { .points = pts, .count = LOOP_POINTS, .width = DEFAULT_WIDTH, .closed = 1 };
    return project_save_trace(dir, &loop, why, why_cap);
}

int project_start_points(void)
{
    return (int)ceil(track_trace_stage_min_length() / PROJECT_START_GAP) + 1;
}

/* project.ini's line `key` set to `value` (added when there is none), every other line as it was */
static int set_line(const char *dir, const char *key, const char *value, char *why, size_t why_cap)
{
    char path[PATH_MAX_LEN];
    snprintf(path, sizeof path, "%s/project.ini", dir);
    size_t size = 0;
    char *ini = read_text(path, &size, why, why_cap);
    if (ini == NULL) return 0;
    const char *line = line_of(ini, key);
    const char *end = line != NULL ? strchr(line, '\n') : NULL;
    const size_t cap = size + strlen(key) + strlen(value) + 8;
    char *text = malloc(cap);
    if (text == NULL) {
        free(ini);
        snprintf(why, why_cap, "out of memory");
        return 0;
    }
    int n;
    if (line != NULL) n = snprintf(text, cap, "%.*s%s=%s%s", (int)(line - ini), ini, key, value, end != NULL ? end : "");
    else n = snprintf(text, cap, "%s%s%s=%s\n", ini, size > 0 && ini[size - 1] != '\n' ? "\n" : "", key, value);
    const int ok = n > 0 && write_atomic(path, text, (size_t)n, why, why_cap);
    free(text);
    free(ini);
    return ok;
}

int project_set_edge(const char *dir, const char *edge, char *why, size_t why_cap)
{
    if (!edge_ok(edge)) {
        snprintf(why, why_cap, "project.ini: edge=%s is not grass, gravel, sand, snow, dirt or water", edge);
        return 0;
    }
    return set_line(dir, "edge", edge, why, why_cap);
}

int project_key_ok(const char *key, const char *value, char *why, size_t why_cap) { return gameplay_ok(key, value, why, why_cap); }

int project_set_key(const char *dir, const char *key, const char *value, char *why, size_t why_cap)
{
    return gameplay_ok(key, value, why, why_cap) && set_line(dir, key, value, why, why_cap);
}

int project_set_text(const char *dir, const char *key, const char *value, char *why, size_t why_cap)
{
    if ((strcmp(key, "author") != 0 && strcmp(key, "licence") != 0 && strcmp(key, "description") != 0) || strpbrk(value, "\r\n") != NULL) {
        snprintf(why, why_cap, "project.ini: %s must be one line of text", key);
        return 0;
    }
    return set_line(dir, key, value, why, why_cap);
}

int project_set_name(const char *dir, const char *name, char *why, size_t why_cap)
{
    if (name == NULL || name[0] == '\0' || strpbrk(name, "\r\n") != NULL) {
        snprintf(why, why_cap, "project.ini: the name must be one line of text");
        return 0;
    }
    return set_line(dir, "name", name, why, why_cap);
}

/* a text that grows as it is written: nothing is ever cut short; `failed` once memory ran out */
typedef struct {
    char *data;
    size_t len, cap;
    int failed;
} Text;

static void text_add(Text *t, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void text_add(Text *t, const char *format, ...)
{
    if (t->failed) return;
    va_list args;
    va_start(args, format);
    va_list again;
    va_copy(again, args);
    const int n = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (n < 0 || t->len + (size_t)n + 1 > t->cap) {
        const size_t want = n < 0 ? 0 : (t->len + (size_t)n + 1) * 2;
        char *more = want > 0 ? realloc(t->data, want) : NULL;
        if (more == NULL) {
            t->failed = 1;
            va_end(again);
            return;
        }
        t->data = more;
        t->cap = want;
    }
    vsnprintf(t->data + t->len, t->cap - t->len, format, again);
    va_end(again);
    t->len += (size_t)n;
}

/* the fields a key sets, each ", \"name\": value" */
static void key_fields(Text *text, const TraceKey *k)
{
    if (k->has & TRACE_KEY_WIDTH) text_add(text, ", \"width_m\": %.2f", k->width_m);
    const TraceSurface sides[2] = { k->shoulder_l_surface, k->shoulder_r_surface };
    static const char *const NAMES[2] = { "shoulder_l_surface", "shoulder_r_surface" };
    for (int side = 0; side < 2 && (k->has & TRACE_KEY_SHOULDER_SURFACE); ++side)
        if (sides[side] != TRACE_SURFACE_INHERIT) text_add(text, ", \"%s\": \"%s\"", NAMES[side], sides[side] == TRACE_SURFACE_TARMAC ? "tarmac" : "verge");
    for (int f = 0; f < TRACE_SIDE_FIELDS; ++f)
        for (int side = 0; side < 2; ++side) {
            if (!(k->has & TRACE_KEY_SIDE(f, side))) continue;
            const double v = k->side[f][side];
            if (f == TRACE_SIDE_WALL) text_add(text, ", \"%s\": \"%s\"", SIDE_FIELD[f][side], v == TRACK_GEN_WALL_HARD ? "hard" : "soft");
            else if (f == TRACE_SIDE_FENCE) text_add(text, ", \"%s\": %s", SIDE_FIELD[f][side], v != 0 ? "true" : "false");
            else text_add(text, ", \"%s\": %.2f", SIDE_FIELD[f][side], v);
        }
    if (k->has & TRACE_KEY_BANK) text_add(text, ", \"bank_deg\": %.2f", k->bank_deg);
    if (k->has & TRACE_KEY_LANES) text_add(text, ", \"lanes\": \"%d+%d\"", (k->lanes >> 4) & 0xf, k->lanes & 0xf);
    if (k->has & TRACE_KEY_FENCE_HEIGHT) text_add(text, ", \"fence_height\": \"%s\"", k->fence_tall ? "tall" : "low");
    static const char *const ART[TRACE_FENCE_PICTURES] = { "planks", "rail", "parapet" };
    if ((k->has & TRACE_KEY_FENCE_ART) && k->fence_art >= 0 && k->fence_art < TRACE_FENCE_PICTURES) text_add(text, ", \"fence_art\": \"%s\"", ART[k->fence_art]);
    for (int side = 0; side < 2; ++side)
        if (k->has & TRACE_KEY_BARRIER_CUSTOM(side)) text_add(text, ", \"barrier_%c_custom\": %s", side == TRACK_GEN_LEFT ? 'l' : 'r', k->barrier_custom[side] ? "true" : "false");
}

int project_save_trace(const char *dir, const Trace *trace, char *why, size_t why_cap)
{
    if (trace->count < TRACE_POINTS_MIN) {
        snprintf(why, why_cap, "a trace has %d points or more", TRACE_POINTS_MIN);
        return 0;
    }
    if (!(trace->width >= PROJECT_WIDTH_MIN && trace->width <= PROJECT_WIDTH_MAX)) {   /* what parse_width would refuse on the way back */
        snprintf(why, why_cap, "trace.json: width %g is outside %d..%d", trace->width, PROJECT_WIDTH_MIN, PROJECT_WIDTH_MAX);
        return 0;
    }
    for (int i = 0; i < trace->count; ++i)   /* what the reader would refuse on the way back */
        if (!(fabs(trace->points[i].h) <= TRACE_HEIGHT_MAX_M)) {
            snprintf(why, why_cap, "trace.json: point %d: the height must be a number within %.0f m of the start", i, TRACE_HEIGHT_MAX_M);
            return 0;
        }
    Text text = { NULL, 0, 0, 0 };
    int version = 2;   /* 3 only when a key has a value past the width (a surface, a side, the bank): a file with none stays readable by a version 2 Studio */
    const unsigned fence = TRACE_KEY_FENCE_HEIGHT | TRACE_KEY_FENCE_ART | TRACE_KEY_BARRIER_CUSTOM(0) | TRACE_KEY_BARRIER_CUSTOM(1);   /* 4 only with the fence step's */
    for (int i = 0; i < trace->key_count; ++i) {
        if ((trace->keys[i].has & ~(unsigned)TRACE_KEY_WIDTH) && version < 3) version = 3;
        if (trace->keys[i].has & fence) version = 4;
    }
    int heights = 0;   /* 5 only when a point has a height: a flat project is written as before */
    for (int i = 0; i < trace->count; ++i)
        if (trace->points[i].h != 0) heights = 1;
    if (heights) version = 5;
    if (trace->closed) version = 6;
    if (trace->scenery_count > 0) version = 7;
    text_add(&text, "{\n  \"version\": %d,\n  \"width\": %.1f,\n%s  \"points\": [\n", version, trace->width, trace->closed ? "  \"closed\": 1,\n" : "");
    for (int i = 0; i < trace->count; ++i) {
        const char *comma = i + 1 < trace->count ? "," : "";
        if (heights) text_add(&text, "    [%.3f, %.3f, %.3f]%s\n", trace->points[i].x, trace->points[i].z, trace->points[i].h, comma);
        else text_add(&text, "    [%.3f, %.3f]%s\n", trace->points[i].x, trace->points[i].z, comma);
    }
    if (trace->key_count == 0) {
        text_add(&text, "  ]");
    } else {
        text_add(&text, "  ],\n  \"keys\": [\n");
        for (int i = 0; i < trace->key_count; ++i) {
            text_add(&text, "    {\"point\": %d", trace->keys[i].point);
            key_fields(&text, &trace->keys[i]);
            text_add(&text, "}%s\n", i + 1 < trace->key_count ? "," : "");
        }
        text_add(&text, "  ]");
    }
    if (trace->scenery_count > 0) {
        text_add(&text, ",\n  \"scenery\": [\n");
        for (int i = 0; i < trace->scenery_count; ++i) {
            const TrackSceneryItem *it = &trace->scenery[i];
            text_add(&text, "    {\"node\": %d, \"side_m\": %.2f, \"height_m\": %.2f, \"turn_deg\": %.1f, \"picture\": %d}%s\n", it->node, it->side_m, it->height_m,
                     it->turn_deg, it->picture, i + 1 < trace->scenery_count ? "," : "");
        }
        text_add(&text, "  ]");
    }
    text_add(&text, "\n}\n");
    if (text.failed) {   /* never a file cut short */
        free(text.data);
        snprintf(why, why_cap, "trace.json: out of memory");
        return 0;
    }
    char path[PATH_MAX_LEN], tmp[PATH_MAX_LEN];
    snprintf(path, sizeof path, "%s/trace.json", dir);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    int ok = write_text(tmp, text.data, why, why_cap);
    if (ok && rename(tmp, path) != 0) {
        snprintf(why, why_cap, "%s: %s", path, strerror(errno));
        ok = 0;
    }
    free(text.data);
    return ok;
}
