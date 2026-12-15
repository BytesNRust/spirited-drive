/* SPDX-License-Identifier: GPL-3.0-or-later */
/* see usage.h */
#include "update/usage.h"

#include "formats/stock_content.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const char *const MODES[] = { "stock", "restored", "restomod", NULL };
static const char *const LANGS[] = { "en", "de", NULL };
static const char *const INPUTS[] = { "keyboard", "gamepad", "joystick", NULL };
static const char *const DATA[] = { "gamedata", "data", "original", NULL };
static const char *const KINDS[] = { "time_trial", "head_to_head", "single", "tournament", NULL };
static const char *const NETS[] = { "host", "guest", "watch", NULL };
static const char *const EDITIONS[] = { "standard", "own", NULL };
static const char *const UPDATES[] = { "shown", "opened", NULL };
static const char *const DROPS[] = { "none", "me", "others", NULL };
static const char *const WEATHERS[] = { "clear", "fog", "rain", "storm", "snow", NULL };
static const char *const LIGHTS[] = { "day", "dawn", "dusk", "night", NULL };
static const char *const DIFFICULTIES[] = { "original", "easy", "hard", NULL };
static const char *const GEARBOXES[] = { "auto", "manual", NULL };
static const char *const SCREENS[USAGE_SCREENS] = { "customize", "customize_2", "customize_3", "graphics", "controls", "audio", "network", "mode",
                                                    "load_replay", "mods" };
static const char *const ROLES[] = { "host", "join", "watch", NULL };
static const char *const TRIES[] = { "ok", "host_failed", "no_network", "no_answer", "full", "no_room", "unknown_track", NULL };
static const char *const FOUNDS[] = { "lan", "direct", NULL };
static const char *const WIZARDS[] = { "done", "quit", "copy_failed", NULL };
static const char *const SOURCES[] = { "folder", "iso", NULL };
static const char *const RESULTS[] = { "finished", "quit", "dnf", NULL };
static const char *const WHERES[] = { "wizard", "menu", "race", "net", NULL };
static const char *const PLATFORMS[] = { "windows", "macos", "linux", NULL };

#define ADDED "added"

static int one_of(const char *word, const char *const *list)
{
    if (word == NULL) return 0;
    for (; *list != NULL; list++)
        if (strcmp(*list, word) == 0) return 1;
    return 0;
}

const char *usage_track(int track)
{
    const char *const id = stock_track_id(track);
    return id != NULL && stock_track_name(track) != NULL ? id : ADDED;   /* the cut track has no name and is never raced */
}

const char *usage_car(int car)
{
    const char *const id = stock_car_id(car);
    return id != NULL ? id : ADDED;
}

static int track_word(const char *word)
{
    return word != NULL && (strcmp(word, ADDED) == 0 || stock_track_of_id(word) >= 0);
}

static int car_word(const char *word)
{
    return word != NULL && (strcmp(word, ADDED) == 0 || stock_car_of_id(word) >= 0);
}

/* a version in the API's form: digits, letters, '.' and '-' only */
static int version_word(const char *v)
{
    if (v == NULL || v[0] == '\0' || strlen(v) > 32) return 0;
    for (; *v != '\0'; v++)
        if (!((*v >= '0' && *v <= '9') || (*v >= 'a' && *v <= 'z') || (*v >= 'A' && *v <= 'Z') || *v == '.' || *v == '-')) return 0;
    return 1;
}

static int64_t within(int64_t v, int64_t low, int64_t high) { return v < low ? low : v > high ? high : v; }

/* one line being written: `bad` once a word is not its field's or it does not fit */
typedef struct {
    char *out;
    size_t cap, used;
    int bad;
} Line;

static void put(Line *l, const char *format, ...)
{
    if (l->bad) return;
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(l->out + l->used, l->cap - l->used, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= l->cap - l->used) l->bad = 1;
    else l->used += (size_t)n;
}

static Line begin(char *out, size_t cap, const char *type, int64_t ts)
{
    Line l = { out, cap, 0, cap == 0 };
    put(&l, "{\"type\":\"%s\",\"ts\":%" PRId64, type, ts);
    return l;
}

static int end(Line *l)
{
    put(l, "}");
    if (!l->bad) return (int)l->used;
    if (l->cap > 0) l->out[0] = '\0';
    return 0;
}

static void number(Line *l, const char *key, int64_t v, int64_t low, int64_t high) { put(l, ",\"%s\":%" PRId64, key, within(v, low, high)); }

/* left out at 0, the default */
static void some(Line *l, const char *key, int v, int high)
{
    if (v > 0) number(l, key, v, 1, high);
}

/* a word that must be there */
static void word(Line *l, const char *key, const char *w, const char *const *list)
{
    if (!one_of(w, list)) l->bad = 1;
    else put(l, ",\"%s\":\"%s\"", key, w);
}

/* a word that may be left out: NULL, or `usual` (the default, not told) */
static void maybe(Line *l, const char *key, const char *w, const char *const *list, const char *usual)
{
    if (w == NULL) return;
    if (!one_of(w, list)) l->bad = 1;
    else if (usual == NULL || strcmp(w, usual) != 0) put(l, ",\"%s\":\"%s\"", key, w);
}

int usage_line_session_start(char *out, size_t cap, int64_t ts, const UsageSessionStart *e)
{
    Line l = begin(out, cap, "session_start", ts);
    word(&l, "mode", e->mode, MODES);
    word(&l, "lang", e->lang, LANGS);
    put(&l, ",\"display\":\"%dx%d\",\"fullscreen\":%s", (int)within(e->width, 1, 32767), (int)within(e->height, 1, 32767),
        e->fullscreen ? "true" : "false");
    word(&l, "input", e->input, INPUTS);
    word(&l, "data", e->data, DATA);
    maybe(&l, "edition", e->edition, EDITIONS, NULL);
    some(&l, "mods", e->mods, 99);
    return end(&l);
}

int usage_line_session_end(char *out, size_t cap, int64_t ts, const UsageSessionEnd *e)
{
    Line l = begin(out, cap, "session_end", ts);
    number(&l, "seconds", e->seconds, 0, 604800);
    number(&l, "races", e->races, 0, 10000);
    const char *comma = ",\"screens\":[";
    for (int s = 0; s < USAGE_SCREENS; s++)
        if (e->screens & 1u << s) put(&l, "%s\"%s\"", comma, SCREENS[s]), comma = ",";
    if (comma[1] == '\0') put(&l, "]");
    some(&l, "replays_seen", e->replays_seen, 10000);
    some(&l, "replays_saved", e->replays_saved, 10000);
    maybe(&l, "update", e->update, UPDATES, NULL);
    return end(&l);
}

int usage_line_race_end(char *out, size_t cap, int64_t ts, const UsageRaceEnd *e)
{
    Line l = begin(out, cap, "race_end", ts);
    if (!track_word(e->track) || !car_word(e->car)) l.bad = 1;
    put(&l, ",\"track\":\"%s\",\"car\":\"%s\"", l.bad ? "" : e->track, l.bad ? "" : e->car);
    word(&l, "mode", e->mode, MODES);
    word(&l, "kind", e->kind, KINDS);
    number(&l, "laps", e->laps, 0, 99);
    word(&l, "result", e->result, RESULTS);
    number(&l, "position", e->position >= 0 && e->position <= 8 ? e->position : 0, 0, 8);
    number(&l, "seconds", e->seconds, 0, 86400);
    maybe(&l, "net", e->net, NETS, NULL);
    some(&l, "humans", e->humans, 8);
    maybe(&l, "drop", e->drop, DROPS, "none");
    some(&l, "net_seq", e->net_seq, USAGE_NET_SEQ_MAX);
    maybe(&l, "weather", e->weather, WEATHERS, "clear");
    maybe(&l, "light", e->light, LIGHTS, "day");
    some(&l, "mirror", e->mirror != 0, 1);
    some(&l, "rally", e->rally != 0, 1);
    some(&l, "reverse", e->reverse != 0, 1);
    some(&l, "cheats", e->cheats != 0, 1);
    maybe(&l, "difficulty", e->difficulty, DIFFICULTIES, "original");
    maybe(&l, "gearbox", e->gearbox, GEARBOXES, NULL);
    if (e->has_camera && e->camera >= 0 && e->camera <= 5) number(&l, "camera", e->camera, 0, 5);
    some(&l, "racers", e->racers, 8);
    if (e->has_progress) number(&l, "progress", e->progress, 0, 100);
    some(&l, "first", e->first != 0, 1);
    some(&l, "fps", e->fps, 1000);
    some(&l, "hz", e->hz, 1000);
    return end(&l);
}

int usage_line_crash(char *out, size_t cap, int64_t ts, const UsageCrash *e)
{
    Line l = begin(out, cap, "crash", ts);
    word(&l, "where", e->where, WHERES);
    if (!version_word(e->version)) l.bad = 1;
    else put(&l, ",\"version\":\"%s\"", e->version);
    if (!l.bad && (strcmp(e->where, "race") == 0 || strcmp(e->where, "net") == 0)) {
        if (track_word(e->track)) put(&l, ",\"track\":\"%s\"", e->track);
        if (one_of(e->mode, MODES)) put(&l, ",\"mode\":\"%s\"", e->mode);
    }
    return end(&l);
}

int usage_line_net_try(char *out, size_t cap, int64_t ts, const char *role, const char *result, const char *found)
{
    Line l = begin(out, cap, "net_try", ts);
    word(&l, "role", role, ROLES);
    word(&l, "result", result, TRIES);
    maybe(&l, "found", found, FOUNDS, NULL);
    return end(&l);
}

int usage_line_wizard(char *out, size_t cap, int64_t ts, const UsageWizard *e)
{
    Line l = begin(out, cap, "wizard", ts);
    word(&l, "result", e->result, WIZARDS);
    number(&l, "seconds", e->seconds, 0, 86400);
    maybe(&l, "source", e->source, SOURCES, NULL);
    maybe(&l, "mode", e->mode, MODES, NULL);
    some(&l, "retries", e->retries, 9);
    some(&l, "use_anyway", e->use_anyway != 0, 1);
    return end(&l);
}

/* a settings key's name that may go: [a-z0-9_]{1,32}, not one of the machine's own */
static int key_name(const char *k)
{
    const size_t n = k != NULL ? strlen(k) : 0;
    return n >= 1 && n <= 32 && strspn(k, "abcdefghijklmnopqrstuvwxyz0123456789_") == n && strcmp(k, "psx_dir") != 0 &&
           strcmp(k, "profile") != 0 && strcmp(k, "light_edit") != 0;
}

int usage_line_settings(char *out, size_t cap, int64_t ts, const char *mode, const char *const *keys, int count)
{
    Line l = begin(out, cap, "settings", ts);
    word(&l, "mode", mode, MODES);
    put(&l, ",\"keys\":[");
    const char *comma = "";
    for (int i = 0, told = 0; i < count && told < USAGE_SETTINGS_KEYS; i++)
        if (key_name(keys[i])) put(&l, "%s\"%s\"", comma, keys[i]), comma = ",", told++;
    put(&l, "]");
    return end(&l);
}

/* the length of the line at `p` (without its '\n') */
static size_t line_length(const char *p) { return strcspn(p, "\n"); }

/* a whole event on its line: not one a write cut short */
static int whole_event(const char *p, size_t n)
{
    return n >= 2 && n < USAGE_LINE_MAX && p[0] == '{' && p[n - 1] == '}';
}

/* the whole events of `text`, one at a time: the next from `*p` (its length in `*n`), NULL at the end */
static const char *next_event(const char **p, size_t *n)
{
    while (**p != '\0') {
        const char *const line = *p;
        const size_t length = line_length(line);
        *p = line + length + (line[length] == '\n');
        if (whole_event(line, length)) {
            *n = length;
            return line;
        }
    }
    return NULL;
}

const char *usage_queue_after(const char *queue, int lines)
{
    size_t n = 0;
    while (lines-- > 0 && next_event(&queue, &n) != NULL) {}
    return queue;
}

size_t usage_queue_add(const char *queue, const char *line, char *out, size_t cap)
{
    const size_t limit = cap < USAGE_QUEUE_MAX ? cap : USAGE_QUEUE_MAX;
    const size_t added = strlen(line);
    const int add = whole_event(line, added);
    const char *p = queue;
    size_t n = 0, used = 0, bytes = add ? added + 1 : 0;
    int count = add;
    while (next_event(&p, &n) != NULL) count++, bytes += n + 1;
    p = queue;
    for (const char *old; (old = next_event(&p, &n)) != NULL;) {
        if (count > USAGE_QUEUE_LINES || bytes + 1 > limit) {   /* the oldest go */
            count--, bytes -= n + 1;
            continue;
        }
        memcpy(out + used, old, n);
        used += n;
        out[used++] = '\n';
    }
    if (add && used + added + 2 <= limit) used += (size_t)snprintf(out + used, limit - used, "%s\n", line);
    if (cap > 0) out[used] = '\0';
    return used;
}

void usage_id_format(const uint8_t random[16], char out[USAGE_ID_LEN + 1])
{
    for (int i = 0; i < 16; i++) snprintf(out + 2 * i, 3, "%02x", (unsigned)random[i]);
}

int usage_id_ok(const char *id)
{
    return id != NULL && strlen(id) == USAGE_ID_LEN && strspn(id, "0123456789abcdef") == USAGE_ID_LEN;
}

int usage_batch(const char *queue, const char *id, const char *version, const char *platform, int internal, char *body, size_t cap)
{
    if (cap > 0) body[0] = '\0';
    if (!usage_id_ok(id) || !version_word(version) || !one_of(platform, PLATFORMS)) return 0;
    const size_t limit = cap > USAGE_BODY_MAX + 1u ? USAGE_BODY_MAX + 1u : cap;
    const int head = snprintf(body, limit, "{\"id\":\"%s\",\"v\":\"%s\",\"p\":\"%s\",%s\"events\":[", id, version, platform,
                              internal ? "\"internal\":1," : "");
    if (head <= 0 || (size_t)head >= limit) return 0;
    size_t used = (size_t)head, n = 0;
    int took = 0, lines = 0;
    const char *p = queue;
    for (const char *line; took < USAGE_BATCH_EVENTS && (line = next_event(&p, &n)) != NULL;) {
        if (used + n + 1 + 3 > limit) break;   /* the comma, "]}" and the NUL */
        if (took > 0) body[used++] = ',';
        memcpy(body + used, line, n);
        used += n;
        took++;
        lines = took;
    }
    if (took == 0) {
        body[0] = '\0';
        return 0;
    }
    memcpy(body + used, "]}", 3);
    return lines;
}

int usage_reply_drops(int status)
{
    return (status >= 200 && status < 300) || status == 400 || status == 413;
}
