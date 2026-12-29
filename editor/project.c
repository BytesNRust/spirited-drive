#define _POSIX_C_SOURCE 200809L   /* mkdir, rename */
#include "project.h"
#include "project_internal.h"

#include "formats/race_stage.h"
#include "formats/track_piece.h"
#include "formats/sha256.h"

#include <inttypes.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define GENERIC_ART "GENERIC.FAM"
#define LEGACY_ART "../generic-straight/GENERIC.FAM"

char *project_read_text(const char *path, size_t *size, char *why, size_t why_cap)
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

int project_write_text(const char *path, const char *text, char *why, size_t why_cap)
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

uint64_t project_models_removed(const Project *p) { return strtoull(p->models_removed, NULL, 16); }

int project_model_removed(const Project *p, int k) { return k >= 0 && k < 64 && (project_models_removed(p) >> k & 1) != 0; }

void project_model_set_removed(Project *p, int k, int removed)
{
    if (k < 0 || k >= 64) return;
    const uint64_t bit = (uint64_t)1 << k, mask = removed ? project_models_removed(p) | bit : project_models_removed(p) & ~bit;
    if (mask == 0) p->models_removed[0] = '\0';
    else snprintf(p->models_removed, sizeof p->models_removed, "%" PRIx64, mask);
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
    else if (strcmp(key, "police_car") == 0) takes = value[0] == '\0' || track_police_list_ok(value) ? NULL : "the ids of 1 to 4 cars, after commas";
    else if (strcmp(key, "ground") == 0)
        takes = value[0] == '\0' || strcmp(value, "verge") == 0 || strcmp(value, "dirt") == 0 || strcmp(value, "sand") == 0 || strcmp(value, "grass") == 0 ? NULL : "verge, dirt, sand or grass";
    else if (strcmp(key, "start") == 0) takes = value[0] == '\0' || number_in(value, RACE_GRID_FRONT, TRACK_PIECE_POINT_MAX) ? NULL : "a point from 32 to 2000";
    else if (strcmp(key, "run_off") == 0) takes = value[0] == '\0' || number_in(value, TRACK_PIECE_RUN_OFF_MIN, TRACK_PIECE_POINT_MAX) ? NULL : "a number of points from 60 to 2000";
    else if (strcmp(key, "models_removed") == 0) takes = strspn(value, "0123456789abcdef") == strlen(value) && strlen(value) <= 16 ? NULL : "up to 16 hex digits";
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
    char value[MOD_INI_POLICE_MAX + 1 > PROJECT_TEXT_MAX ? MOD_INI_POLICE_MAX + 1 : PROJECT_TEXT_MAX];   /* the longest is police_car's */
    snprintf(value, sizeof value, "%s", fallback);
    ini_value(text, key, value, sizeof value);
    if (!gameplay_ok(key, value, why, why_cap)) return 0;
    snprintf(out, cap, "%.*s", (int)cap - 1, value);
    return 1;
}

int project_parse_ini(const char *text, Project *p, char *why, size_t why_cap)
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
           parse_gameplay(text, "police_car", "", p->police_car, sizeof p->police_car, why, why_cap) &&
           parse_gameplay(text, "ground", "", p->ground, sizeof p->ground, why, why_cap) &&
           parse_gameplay(text, "sound_gravel", "", p->sound_gravel, sizeof p->sound_gravel, why, why_cap) &&
           parse_gameplay(text, "sound_water", "", p->sound_water, sizeof p->sound_water, why, why_cap) &&
           parse_gameplay(text, "rally_dust", "", p->rally_dust, sizeof p->rally_dust, why, why_cap) &&
           parse_gameplay(text, "start", "", p->start, sizeof p->start, why, why_cap) &&
           parse_gameplay(text, "run_off", "", p->run_off, sizeof p->run_off, why, why_cap) &&
           parse_gameplay(text, "splits", "", p->splits, sizeof p->splits, why, why_cap) &&
           parse_gameplay(text, "models_removed", "", p->models_removed, sizeof p->models_removed, why, why_cap);
}

/* `text` into `path` through a temporary file, then renamed: a write that fails leaves the old file as it was, not a short one */
int project_write_atomic(const char *path, const void *bytes, size_t size, char *why, size_t why_cap)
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
    char *bytes = project_read_text(from, &size, why, why_cap);   /* the art is binary: project_read_text keeps every byte (and adds a NUL beyond them) */
    if (bytes == NULL) return 0;
    const int ok = project_write_atomic(to, bytes, size, why, why_cap);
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
    const int ok = n > 0 && project_write_atomic(ini_path, text, (size_t)n, why, why_cap);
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
    char *ini = project_read_text(path, &size, why, sizeof why);
    const int own = ini != NULL && ini_value(ini, "art", art, sizeof art) && strcmp(art, GENERIC_ART) == 0;   /* an art= of the author's own is never touched */
    free(ini);
    if (!own) return 0;
    snprintf(path, sizeof path, "%s/%s", dir, GENERIC_ART);
    char *copy = project_read_text(path, &copy_size, why, sizeof why), *bundled = project_read_text(generic, &bundled_size, why, sizeof why);
    int replaced = 0;
    if (copy != NULL && bundled != NULL && (copy_size != bundled_size || memcmp(copy, bundled, copy_size) != 0)) {
        char hex[65];
        sha256_of(copy, copy_size, hex);
        int known = 0;
        for (int i = 0; old != NULL && old[i] != NULL; i++) known |= strcmp(old[i], hex) == 0;
        if (known && project_write_atomic(path, bundled, bundled_size, why, sizeof why)) {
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
    char *ini = project_read_text(path, &size, why, sizeof why);
    const int named = ini != NULL && ini_value(ini, "art", art, sizeof art) && strcmp(art, GENERIC_ART) == 0;
    free(ini);
    if (!named) return 0;
    snprintf(path, sizeof path, "%s/%s", dir, GENERIC_ART);
    char *copy = project_read_text(path, &copy_size, why, sizeof why), *bundled = project_read_text(generic, &bundled_size, why, sizeof why);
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
        if (!project_write_text(path, text, why, why_cap)) return 0;
    }
    char ini_path[PATH_MAX_LEN];
    snprintf(ini_path, sizeof ini_path, "%s", path);
    size_t ini_size = 0;
    char *ini = project_read_text(ini_path, &ini_size, why, why_cap);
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
    char *ini = project_read_text(path, &size, why, why_cap);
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
    const int ok = n > 0 && project_write_atomic(path, text, (size_t)n, why, why_cap);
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
