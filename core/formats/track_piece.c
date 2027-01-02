/* See track_piece.h. */
#include "formats/race_stage.h"
#include "formats/track_piece.h"
#include "formats/crc32.h"
#include "formats/showcase_tint.h"
#include "formats/tri.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

/* the CD's track roots begin with these two letters (AL, CL, CY, TR); race_sim_track_index tells a root by its first letters, so a piece
 * may not begin with one (an added track's number comes from track_traits_race_set, by the whole stem) */
static const char *const FACTORY_PREFIX[] = { "AL", "CL", "CY", "TR" };

int track_piece_stem_ok(const char *stem)
{
    const size_t n = strlen(stem);
    if (n < 1 || n > TRACK_PIECE_STEM_MAX) return 0;
    for (size_t i = 0; i < n; i++)
        if (!((stem[i] >= 'A' && stem[i] <= 'Z') || (stem[i] >= '0' && stem[i] <= '9'))) return 0;
    for (size_t i = 0; i < sizeof FACTORY_PREFIX / sizeof FACTORY_PREFIX[0]; i++)
        if (strncmp(stem, FACTORY_PREFIX[i], 2) == 0) return 0;
    return 1;
}

/* `value` (a word of a card, "" when not given) among `names` (NULL at the end): its index, `dflt` when not given, -1 otherwise */
static int word_index(const char *value, const char *const names[], int dflt)
{
    if (value[0] == '\0') return dflt;
    for (int i = 0; names[i] != NULL; i++)
        if (strcmp(value, names[i]) == 0) return i;
    return -1;
}

/* a list of `count` names after commas, each once, into `out` as bits: the i-th name is 1 << i; 0 when the list is not that */
static int set_of(const char *text, const char *const *names, int count, int *out)
{
    int set = 0;
    for (const char *p = text;;) {
        const char *comma = strchr(p, ',');
        const char *end = comma != NULL ? comma : p + strlen(p);
        const char *s = p, *e = end;
        while (s < e && *s == ' ') s++;
        while (e > s && e[-1] == ' ') e--;
        int found = -1;
        for (int i = 0; i < count; i++)
            if (strlen(names[i]) == (size_t)(e - s) && memcmp(names[i], s, (size_t)(e - s)) == 0) found = i;
        if (found < 0 || (set & 1 << found)) return 0;   /* an unknown name, an empty entry, or one twice */
        set |= 1 << found;
        if (comma == NULL) break;
        p = comma + 1;
    }
    *out = set;
    return 1;
}

/* looks_like= of a card into `out`: the CD track whose name the game picks the look by, one of the kind's own */
static void looks_like(const ModInfo *card, TrackPieceSpec *out, Report *r)
{
    static const char *const STAGES[] = { "al", "cl", "cy", NULL };
    static const char *const RINGS[] = { "tr1", "tr2", "tr3", "tr4", "tr5", "tr6", "tr7", NULL };
    const int ring = out->kind == TRACK_KIND_CIRCUIT;
    if (card->looks_like[0] == '\0') return;
    if (word_index(card->looks_like, ring ? RINGS : STAGES, -1) < 0) {
        report_add(r, "PIECE.LOOKS_LIKE", 0, "mod.ini: looks_like=%s: %s", card->looks_like, ring ? "a circuit looks like tr1..tr7" : "a stage track looks like al, cl or cy");
        return;
    }
    for (size_t i = 0; card->looks_like[i] != '\0' && i + 1 < sizeof out->looks_like; i++) out->looks_like[i] = (char)toupper((unsigned char)card->looks_like[i]);
}

/* `text` as digits alone, from `min` to `max`, into *out: 1, else 0; *end is left where the digits stop */
static int number_at(const char *text, const char **end, long min, long max, long *out)
{
    long n = 0;
    const char *c = text;
    while (*c >= '0' && *c <= '9' && n <= max) n = n * 10 + (*c++ - '0');
    *end = c;
    *out = n;
    return c != text && n >= min && n <= max;
}

/* port (P12): where a stage starts and finishes, and where a track's split times fall */
static void lines_of(const ModInfo *card, TrackPieceSpec *out, Report *r)
{
    const struct { const char *key, *value, *what; long min; uint16_t *into; } points[] = {
        { "start", card->start, "a point", RACE_GRID_FRONT, &out->keys.start },
        { "run_off", card->run_off, "a number of points", TRACK_PIECE_RUN_OFF_MIN, &out->keys.run_off },
    };
    const char *end;
    long n;
    for (size_t i = 0; i < sizeof points / sizeof points[0]; i++) {
        if (points[i].value[0] == '\0') continue;
        if (out->kind == TRACK_KIND_CIRCUIT)
            report_add(r, "PIECE.KEYS", 0, "mod.ini: %s=%s: a circuit takes no %s", points[i].key, points[i].value, points[i].key);
        else if (!number_at(points[i].value, &end, points[i].min, TRACK_PIECE_POINT_MAX, &n) || *end != '\0')
            report_add(r, "PIECE.KEYS", 0, "mod.ini: %s=%s is not %s from %ld to %d", points[i].key, points[i].value, points[i].what, points[i].min, TRACK_PIECE_POINT_MAX);
        else *points[i].into = (uint16_t)n;
    }
    if (card->splits[0] == '\0') return;
    uint8_t splits[4];
    const char *c = card->splits;
    long above = 0;
    int good = 1;
    for (int k = 0; k < 4 && good; k++) {
        good = number_at(c, &end, above + 1, 99, &n) && *end == (k < 3 ? ',' : '\0');
        if (good) splits[k] = (uint8_t)n, above = n, c = end + 1;
    }
    if (!good) report_add(r, "PIECE.KEYS", 0, "mod.ini: splits=%s is not four percentages from 1 to 99, each above the one before (20,40,60,80)", card->splits);
    else memcpy(out->keys.splits, splits, sizeof splits);
}

/* police_car=: 1..MOD_INI_POLICE_CARS mod ids after commas; whether each is installed and a police car is the race's to say */
int track_police_list_ok(const char *list)
{
    int count = 0;
    for (const char *at = list;; at++) {
        const size_t n = strcspn(at, ",");
        char id[MOD_INI_ID_MAX + 1];
        if (++count > MOD_INI_POLICE_CARS || n > MOD_INI_ID_MAX) return 0;
        memcpy(id, at, n), id[n] = '\0';
        if (!mod_ini_id_ok(id)) return 0;
        at += n;
        if (*at == '\0') return 1;
    }
}

/* port (studio P2): the traits keys. A circuit races without traffic or police, as the CD's do. */
static void keys_of(const ModInfo *card, TrackPieceSpec *out, Report *r)
{
    static const char *const YES_NO[] = { "", "no", "yes", NULL };   /* TRACK_KEY_* */
    static const char *const GROUNDS[] = { "", "verge", "dirt", "sand", "grass", NULL };   /* TRACK_KEY_GROUND_* */
    const struct { const char *key, *value; uint8_t *into; } yes_no[] = {
        { "traffic", card->traffic, &out->keys.traffic },
        { "police", card->police, &out->keys.police },
        { "sound_gravel", card->sound_gravel, &out->keys.sound_gravel },
        { "sound_water", card->sound_water, &out->keys.sound_water },
        { "rally_dust", card->rally_dust, &out->keys.rally_dust },
    };
    for (size_t i = 0; i < sizeof yes_no / sizeof yes_no[0]; i++) {
        const int word = word_index(yes_no[i].value, YES_NO, TRACK_KEY_UNSET);
        if (word < 0) report_add(r, "PIECE.KEYS", 0, "mod.ini: %s=%s is not yes or no", yes_no[i].key, yes_no[i].value);
        else *yes_no[i].into = (uint8_t)word;
    }
    const int ground = word_index(card->ground, GROUNDS, TRACK_KEY_UNSET);
    if (ground < 0) report_add(r, "PIECE.KEYS", 0, "mod.ini: ground=%s is not verge, dirt, sand or grass", card->ground);
    else out->keys.ground = (uint8_t)ground;
}

int track_piece_spec(const ModInfo *card, TrackPieceSpec *out, Report *r)
{
    static const char *const KINDS[] = { "stage", "circuit", NULL };
    static const char *const ROADS[] = { "asphalt", "dirt", NULL };
    static const char *const EDGES[] = { "grass", "gravel", "sand", "snow", "dirt", "water", NULL };
    static const char *const BASES[] = { "", "city", "coastal", "alpine", NULL };   /* TrackBase's order */
    const size_t fatal_before = report_fatal_count(r);
    memset(out, 0, sizeof *out);
    out->segments = 1, out->times = TRACK_TIME_DAY, out->weathers = TRACK_WEATHER_ALL;
    if (card->type != MOD_TYPE_TRACK) report_add(r, "PIECE.TYPE", card->type, "mod.ini: type is not track");
    const int kind = word_index(card->kind, KINDS, TRACK_KIND_STAGE);
    if (kind < 0) report_add(r, "PIECE.KIND", 0, "mod.ini: kind=%s is not stage or circuit", card->kind);
    else out->kind = (TrackKind)kind;
    if (card->segments[0] != '\0') {
        const int n = card->segments[0] - '0';
        if (card->segments[1] != '\0' || n < 1 || n > TRACK_PIECE_SEGMENTS_MAX)
            report_add(r, "PIECE.SEGMENTS", 0, "mod.ini: segments=%s is not 1, 2 or 3", card->segments);
        else out->segments = n;
    }
    const int road = word_index(card->road, ROADS, TRACK_ROAD_ASPHALT);
    if (road < 0) report_add(r, "PIECE.ROAD", 0, "mod.ini: road=%s is not asphalt or dirt", card->road);
    else out->road = (TrackRoad)road;
    const int edge = word_index(card->edge, EDGES, TRACK_EDGE_GRASS);
    if (edge < 0) report_add(r, "PIECE.EDGE", 0, "mod.ini: edge=%s is not grass, gravel, sand, snow, dirt or water", card->edge);
    else out->edge = (TrackEdge)edge;
    const int base = word_index(card->traits_from, BASES, TRACK_BASE_NONE);
    if (base < 0) report_add(r, "PIECE.TRAITS_FROM", 0, "mod.ini: traits_from=%s is not city, coastal or alpine", card->traits_from);
    else out->traits_from = (TrackBase)base;
    if (out->kind == TRACK_KIND_CIRCUIT) {
        static const char *const LAPS[] = { "long", "short", NULL };   /* TrackLaps' order */
        if (out->segments != 1) report_add(r, "PIECE.SEGMENTS", out->segments, "mod.ini: segments=%d: a circuit is one piece of road", out->segments);
        if (out->traits_from != TRACK_BASE_NONE) report_add(r, "PIECE.TRAITS_FROM", 0, "mod.ini: traits_from=%s: a circuit takes no traits_from", card->traits_from);
        const int laps = word_index(card->laps, LAPS, TRACK_LAPS_LONG);
        if (laps < 0) report_add(r, "PIECE.LAPS", 0, "mod.ini: laps=%s is not short or long", card->laps);
        else out->laps = (TrackLaps)laps;
    }
    looks_like(card, out, r);
    static const char *const TIMES[] = { "dawn", "day", "dusk", "night" };   /* TRACK_TIME_*'s order */
    static const char *const WEATHERS[] = { "clear", "fog", "rain", "storm" };   /* TRACK_WEATHER_*'s, WEATHER_*'s */
    if (card->times[0] != '\0') {
        out->times_given = set_of(card->times, TIMES, 4, &out->times) != 0;
        if (!out->times_given) report_add(r, "PIECE.TIMES", 0, "mod.ini: times=%s is not some of dawn, day, dusk and night, each once", card->times);
    }
    if (strcmp(out->looks_like, "TR4") == 0) out->times = TRACK_TIME_NIGHT, out->times_given = 1;   /* Lost Vegas' clone is raced as it is */
    if (card->weathers[0] != '\0' && !set_of(card->weathers, WEATHERS, 4, &out->weathers))
        report_add(r, "PIECE.WEATHERS", 0, "mod.ini: weathers=%s is not some of clear, fog, rain and storm, each once", card->weathers);
    keys_of(card, out, r);
    if (card->police_car[0] != '\0') {
        if (track_police_list_ok(card->police_car)) snprintf(out->police_car, sizeof out->police_car, "%s", card->police_car);
        else report_add(r, "PIECE.KEYS", 0, "mod.ini: police_car=%s is not the ids of 1 to %d cars, after commas", card->police_car, MOD_INI_POLICE_CARS);
    }
    lines_of(card, out, r);
    uint8_t tint[3];
    if (card->showcase_tint[0] != '\0' && !showcase_tint_parse(card->showcase_tint, tint))
        report_add(r, "PIECE.TINT", 0, "mod.ini: showcase_tint=%s is not #RRGGBB (hex digits)", card->showcase_tint);
    return report_fatal_count(r) == fatal_before;
}

void track_piece_paths(const char *stem, int stage, char paths[TRACK_PIECE_FILES][TRACK_PIECE_PATH])
{
    snprintf(paths[0], TRACK_PIECE_PATH, "SIMDATA/MISC/%s%d.TRI", stem, stage);
    snprintf(paths[1], TRACK_PIECE_PATH, "SIMDATA/MISC/%s%dINFO", stem, stage);
    snprintf(paths[2], TRACK_PIECE_PATH, "SIMDATA/ETRACKFM/%s%d_001.FAM", stem, stage);
    snprintf(paths[3], TRACK_PIECE_PATH, "SIMDATA/GTRACKFM/%s%d_001.FAM", stem, stage);
}

void track_piece_light_path(const char *stem, int stage, char path[TRACK_PIECE_PATH]) { snprintf(path, TRACK_PIECE_PATH, "track_light/%s%d.txt", stem, stage); }

/* the lines of a stage's light file that change the grip (mod_track_light_changes_race): one record each of a tag, the kind and the two numbers,
 * low byte first. A `lit` hall is a kind of its own: it is roofed but leaves the road's cover. `snow 0`, a tunnel's gradient and the looks change nothing, so they are no record. */
static void feed_light_facts(const SetFile *f, TrackPieceFeed *feed, void *ctx)
{
    for (size_t i = 0; f != NULL && i < f->size; i++) {
        char line[128];
        size_t n = 0;
        for (; i < f->size && f->data[i] != '\n'; i++)
            if (n + 1 < sizeof line) line[n++] = (char)f->data[i];
        line[n] = '\0';
        line[strcspn(line, "#")] = '\0';
        char key[12] = "", extra[8] = "";
        unsigned a = 0, b = 0;
        const int got = sscanf(line, " %11s %u %u %7s", key, &a, &b, extra);
        uint8_t kind = 0;
        if (got >= 3 && strcmp(key, "tunnel") == 0) kind = strcmp(extra, "lit") == 0 ? 4 : 1;
        else if (got == 2 && strcmp(key, "snow") == 0 && a == 1) kind = 2;
        else if (got == 3 && strcmp(key, "snow_map") == 0) kind = 3;
        if (kind == 0) continue;
        const uint8_t record[6] = { 0x30, kind, (uint8_t)a, (uint8_t)(a >> 8), (uint8_t)b, (uint8_t)(b >> 8) };
        feed(ctx, record, sizeof record);
    }
}

/* the length of `dir` (with its '/') when `rel` begins with it, any case; 0 otherwise */
static size_t under(const char *rel, const char *dir)
{
    const size_t n = strlen(dir);
    return strncasecmp(rel, dir, n) == 0 ? n : 0;
}

int track_piece_owns(const char *stem, const char *rel)
{
    static const char *const ART[] = { "_T01.FAM", "_M01.FAM", "_R01.FAM" };
    char paths[TRACK_PIECE_FILES][TRACK_PIECE_PATH], root[TRACK_PIECE_STEM_MAX + 2];
    if (!track_piece_stem_ok(stem)) return 0;
    for (int stage = 1; stage <= TRACK_PIECE_SEGMENTS_MAX; stage++) {
        track_piece_paths(stem, stage, paths);
        for (int i = 0; i < TRACK_PIECE_FILES; i++)
            if (strcasecmp(rel, paths[i]) == 0) return 1;
        char art[TRACK_PIECE_PATH];
        for (size_t i = 0; i < sizeof ART / sizeof ART[0]; i++) {
            snprintf(art, sizeof art, "SIMDATA/NTRACKFM/%s%d%s", stem, stage, ART[i]);
            if (strcasecmp(rel, art) == 0) return 1;
        }
        snprintf(root, sizeof root, "%s%d", stem, stage);
        const size_t rl = strlen(root);
        size_t at;
        if ((at = under(rel, "track_light/")) != 0 || (at = under(rel, "track/")) != 0) {   /* a text file named by the root */
            const size_t n = strlen(rel);
            if (strncasecmp(rel + at, root, rl) == 0 && strchr(rel + at, '/') == NULL && n > 4 && strcasecmp(rel + n - 4, ".txt") == 0) return 1;
        }
        if ((at = under(rel, "track_masks/")) != 0 && strncasecmp(rel + at, root, rl) == 0) {   /* a folder named by it, one PNG in it */
            const char *slash = strchr(rel + at, '/');
            const size_t n = strlen(rel);
            if (slash != NULL && strchr(slash + 1, '/') == NULL && n > 4 && strcasecmp(rel + n - 4, ".png") == 0) return 1;
        }
    }
    return 0;
}

/* the file of `path` in `files`, as it is, in upper case or in lower case (the overlay's rule, docs/modding.md) */
static const SetFile *find_any_case(const FileSet *files, const char *path)
{
    const SetFile *f = fileset_find(files, path);
    char other[TRACK_PIECE_PATH];
    for (int lower = 0; f == NULL && lower < 2; lower++) {
        size_t i = 0;
        for (; path[i] != '\0' && i + 1 < sizeof other; i++)
            other[i] = (char)(lower ? tolower((unsigned char)path[i]) : toupper((unsigned char)path[i]));
        other[i] = '\0';
        f = fileset_find(files, other);
    }
    return f;
}

/* a circuit's road is a ring: the game goes round it by masking its nodes, so circuit_segments is its segment count, a power of two
 * (track_gen.h's track_generate_ring). A file that does not open is validate_file's to say. */
static void check_ring(const SetFile *f, const char *path, Report *r)
{
    Tri tri;
    if (tri_open(&tri, f->data, f->size) != TRI_OK) return;
    const unsigned n = tri.segment_count;
    if (tri.circuit_segments != n || n == 0 || (n & (n - 1u)) != 0)
        report_add(r, "PIECE.RING", tri.circuit_segments, "%s: not a closed circuit of 2^n segments (%u segments, ring of %u)", path, n, (unsigned)tri.circuit_segments);
}

/* port (studio P7): a circuit whose files hold a second stage's TRI carries a rally road */
static uint8_t has_rally_road(const TrackPieceSpec *spec, const char *stem, const FileSet *files)
{
    char paths[TRACK_PIECE_FILES][TRACK_PIECE_PATH];
    if (spec->kind != TRACK_KIND_CIRCUIT) return 0;
    track_piece_paths(stem, TRACK_PIECE_RALLY_STAGE, paths);
    return find_any_case(files, paths[0]) != NULL;
}

/* the roads of the piece's files: its stages, or a circuit's one and its rally road */
static int stages_with(const TrackPieceSpec *spec, int rally_road) { return rally_road ? TRACK_PIECE_RALLY_STAGE : spec->segments; }

/* port (P12): a stage whose card moves its start or its finish must still have road between them */
static void check_lines(const SetFile *f, const char *path, const TrackPieceKeys *keys, Report *r)
{
    Tri tri;
    if (tri_open(&tri, f->data, f->size) != TRI_OK) return;
    const long points = (long)tri.segment_count * 4;
    const long front = keys->start != 0 ? keys->start : RACE_GRID_FRONT, tail = keys->run_off != 0 ? keys->run_off : RACE_STAGE_END;
    if (front + 2 >= points - tail)
        report_add(r, "PIECE.KEYS", points, "mod.ini: start and run_off leave %s no road to race: %ld points, the front row at %ld and the finish %ld before the last", path, points,
                   front, tail);
}

int track_piece_check(const ModInfo *card, const FileSet *files, TrackPieceSpec *spec, Report *r)
{
    const size_t fatal_before = report_fatal_count(r);
    TrackPieceSpec local;
    if (spec == NULL) spec = &local;
    track_piece_spec(card, spec, r);
    if (!track_piece_stem_ok(card->stem)) {
        report_add(r, "PIECE.STEM", (int64_t)strlen(card->stem), "mod.ini: stem \"%s\" is not 1..%d of A-Z 0-9, or begins like one of the CD's (AL, CL, CY, TR)",
                   card->stem, TRACK_PIECE_STEM_MAX);
        return 0;   /* no files to look for */
    }
    if (report_fatal_count(r) != fatal_before) return 0;   /* a card that is not good has no stages to look in */
    spec->rally_road = has_rally_road(spec, card->stem, files);
    for (int stage = 1; stage <= stages_with(spec, spec->rally_road); stage++) {
        char paths[TRACK_PIECE_FILES][TRACK_PIECE_PATH];
        track_piece_paths(card->stem, stage, paths);
        for (int i = 0; i < TRACK_PIECE_FILES; i++) {
            const SetFile *f = find_any_case(files, paths[i]);
            if (f == NULL) report_add(r, "PIECE.FILE_MISSING", 0, "%s is not in the piece", paths[i]);
            else validate_file(f->data, f->size, paths[i], r);
            if (f != NULL && i == 0 && spec->kind == TRACK_KIND_CIRCUIT) check_ring(f, paths[i], r);
            if (f != NULL && i == 0 && (spec->keys.start != 0 || spec->keys.run_off != 0)) check_lines(f, paths[0], &spec->keys, r);
        }
    }
    return report_fatal_count(r) == fatal_before;
}

int track_piece_stream(const TrackPieceSpec *spec, const char *stem, const FileSet *files, TrackPieceFeed *feed, void *ctx)
{
    for (int stage = 1; stage <= stages_with(spec, has_rally_road(spec, stem, files)); stage++) {
        char paths[TRACK_PIECE_FILES][TRACK_PIECE_PATH];
        track_piece_paths(stem, stage, paths);
        const SetFile *f = find_any_case(files, paths[0]);
        if (f == NULL) return 0;
        feed(ctx, f->data, f->size);
        char light[TRACK_PIECE_PATH];
        track_piece_light_path(stem, stage, light);
        feed_light_facts(find_any_case(files, light), feed, ctx);
    }
    const uint8_t tail[4] = { (uint8_t)spec->kind, (uint8_t)spec->segments, (uint8_t)spec->road, (uint8_t)spec->edge };
    feed(ctx, tail, sizeof tail);
    const uint8_t base = (uint8_t)spec->traits_from;
    if (spec->traits_from != TRACK_BASE_NONE) feed(ctx, &base, sizeof base);   /* without the key, the print it always had */
    const uint8_t laps = (uint8_t)spec->laps;   /* a circuit's (never with traits_from, so the two bytes cannot be taken one for the other) */
    if (spec->laps != TRACK_LAPS_LONG) feed(ctx, &laps, sizeof laps);
    /* port (studio P2): each traits key given as a tagged pair, so no optional byte is taken for another; none given, the print it always had */
    const uint8_t keys[] = { spec->keys.traffic, spec->keys.police, spec->keys.ground, spec->keys.sound_gravel, spec->keys.sound_water, spec->keys.rally_dust };
    for (size_t i = 0; i < sizeof keys; i++) {
        const uint8_t pair[2] = { (uint8_t)(0x10 + i), keys[i] };
        if (keys[i] != TRACK_KEY_UNSET) feed(ctx, pair, sizeof pair);
    }
    /* port (P12): the lines likewise, tags of their own, the points low byte first */
    const uint16_t points[] = { spec->keys.start, spec->keys.run_off };
    for (size_t i = 0; i < sizeof points / sizeof points[0]; i++) {
        const uint8_t at[3] = { (uint8_t)(0x20 + i), (uint8_t)points[i], (uint8_t)(points[i] >> 8) };
        if (points[i] != 0) feed(ctx, at, sizeof at);
    }
    const uint8_t splits[5] = { 0x22, spec->keys.splits[0], spec->keys.splits[1], spec->keys.splits[2], spec->keys.splits[3] };
    if (spec->keys.splits[0] != 0) feed(ctx, splits, sizeof splits);
    return 1;
}

static void crc_feed(void *ctx, const void *data, size_t size) { *(uint32_t *)ctx = crc32_update(*(uint32_t *)ctx, data, size); }

uint32_t track_piece_fingerprint(const TrackPieceSpec *spec, const char *stem, const FileSet *files)
{
    uint32_t crc = 0;
    if (!track_piece_stream(spec, stem, files, crc_feed, &crc)) return 0;
    return crc != 0 ? crc : 1;
}
