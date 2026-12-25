/* The project's trace.json (project.h): reading it, version by version, and writing it. */
#include "project_internal.h"

#include "formats/track_trace_bank.h"
#include "formats/track_trace_sides.h"
#include "formats/tri.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
        double picture = 0;
        const int picture_at = version >= 8 ? object_value(obj, "road_picture", &picture) : 0;
        if (picture_at < 0 || (picture_at == 1 && !(picture >= 0 && picture <= TRACE_ROAD_PICTURE_MAX && picture == floor(picture)))) {
            snprintf(why, why_cap, "trace.json: the road key on point %.0f has a road_picture that is not a whole number from 0 to %d", point, TRACE_ROAD_PICTURE_MAX);
            return 0;
        }
        if (!has_width && !has_surface && sides.has == 0 && lanes == 0 && picture_at != 1) continue;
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
        if (stored && picture_at == 1) stored = track_trace_key_set_road_picture(&t->keys, &t->key_count, &t->key_cap, (int)point, (int)picture);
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
    char *ini = project_read_text(path, &size, why, why_cap);
    if (ini == NULL) return 0;
    const int ok_ini = project_parse_ini(ini, out, why, why_cap);
    free(ini);
    if (!ok_ini) return 0;
    snprintf(path, sizeof path, "%s/trace.json", dir);
    char *json = project_read_text(path, &size, why, why_cap);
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
    if (k->has & TRACE_KEY_ROAD_PICTURE) text_add(text, ", \"road_picture\": %d", k->road_picture);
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
    for (int i = 0; i < trace->key_count; ++i)
        if (trace->keys[i].has & TRACE_KEY_ROAD_PICTURE) version = 8;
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
    int ok = project_write_text(tmp, text.data, why, why_cap);
    if (ok && rename(tmp, path) != 0) {
        snprintf(why, why_cap, "%s: %s", path, strerror(errno));
        ok = 0;
    }
    free(text.data);
    return ok;
}
