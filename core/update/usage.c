/* SPDX-License-Identifier: GPL-3.0-or-later */
/* see usage.h */
#include "update/usage.h"

#include "formats/stock_content.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static const char *const MODES[] = { "stock", "restored", "restomod", NULL };
static const char *const LANGS[] = { "en", "de", NULL };
static const char *const INPUTS[] = { "keyboard", "gamepad", NULL };
static const char *const DATA[] = { "gamedata", "data", "original", NULL };
static const char *const KINDS[] = { "time_trial", "head_to_head", "single", "tournament", NULL };
static const char *const NETS[] = { "host", "guest", "watch", NULL };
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

/* `n` as snprintf gave it: the line's length when it fits, else 0 and `out` empty */
static int fitted(char *out, size_t cap, int n)
{
    if (n > 0 && (size_t)n < cap) return n;
    if (cap > 0) out[0] = '\0';
    return 0;
}

int usage_line_session_start(char *out, size_t cap, int64_t ts, const UsageSessionStart *e)
{
    if (!one_of(e->mode, MODES) || !one_of(e->lang, LANGS) || !one_of(e->input, INPUTS) || !one_of(e->data, DATA)) return fitted(out, cap, 0);
    return fitted(out, cap, snprintf(out, cap,
        "{\"type\":\"session_start\",\"ts\":%" PRId64 ",\"mode\":\"%s\",\"lang\":\"%s\",\"display\":\"%dx%d\",\"fullscreen\":%s,"
        "\"input\":\"%s\",\"data\":\"%s\"}",
        ts, e->mode, e->lang, (int)within(e->width, 1, 32767), (int)within(e->height, 1, 32767), e->fullscreen ? "true" : "false", e->input, e->data));
}

int usage_line_session_end(char *out, size_t cap, int64_t ts, int64_t seconds, int races)
{
    return fitted(out, cap, snprintf(out, cap, "{\"type\":\"session_end\",\"ts\":%" PRId64 ",\"seconds\":%d,\"races\":%d}",
                                     ts, (int)within(seconds, 0, 604800), (int)within(races, 0, 10000)));
}

int usage_line_race_end(char *out, size_t cap, int64_t ts, const UsageRaceEnd *e)
{
    if (!track_word(e->track) || !car_word(e->car) || !one_of(e->mode, MODES) || !one_of(e->kind, KINDS) || !one_of(e->result, RESULTS) ||
        (e->net != NULL && !one_of(e->net, NETS)))
        return fitted(out, cap, 0);
    const int position = e->position >= 0 && e->position <= 8 ? e->position : 0;
    return fitted(out, cap, snprintf(out, cap,
        "{\"type\":\"race_end\",\"ts\":%" PRId64 ",\"track\":\"%s\",\"car\":\"%s\",\"mode\":\"%s\",\"kind\":\"%s\",\"laps\":%d,"
        "\"result\":\"%s\",\"position\":%d,\"seconds\":%d%s%s%s}",
        ts, e->track, e->car, e->mode, e->kind, (int)within(e->laps, 0, 99), e->result, position, (int)within(e->seconds, 0, 86400),
        e->net ? ",\"net\":\"" : "", e->net ? e->net : "", e->net ? "\"" : ""));
}

int usage_line_crash(char *out, size_t cap, int64_t ts, const UsageCrash *e)
{
    if (!one_of(e->where, WHERES) || !version_word(e->version)) return fitted(out, cap, 0);
    const int racing = strcmp(e->where, "race") == 0 || strcmp(e->where, "net") == 0;
    const char *const track = racing && track_word(e->track) ? e->track : NULL;
    const char *const mode = racing && one_of(e->mode, MODES) ? e->mode : NULL;
    return fitted(out, cap, snprintf(out, cap, "{\"type\":\"crash\",\"ts\":%" PRId64 ",\"where\":\"%s\",\"version\":\"%s\"%s%s%s%s%s%s}",
        ts, e->where, e->version, track ? ",\"track\":\"" : "", track ? track : "", track ? "\"" : "",
        mode ? ",\"mode\":\"" : "", mode ? mode : "", mode ? "\"" : ""));
}

/* the length of the line at `p` (without its '\n') */
static size_t line_length(const char *p) { return strcspn(p, "\n"); }

/* a whole event on its line: not one a write cut short */
static int whole_event(const char *p, size_t n)
{
    return n >= 2 && n < USAGE_LINE_MAX && p[0] == '{' && p[n - 1] == '}';
}

const char *usage_queue_after(const char *queue, int lines)
{
    while (lines-- > 0 && *queue != '\0') {
        queue += line_length(queue);
        if (*queue == '\n') queue++;
    }
    return queue;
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

size_t usage_queue_add(const char *queue, const char *line, char *out, size_t cap)
{
    const char *p = queue;
    size_t n = 0, used = 0;
    int count = 0;
    while (next_event(&p, &n) != NULL) count++;
    const int add = whole_event(line, strlen(line));
    int skip = count + add - USAGE_QUEUE_LINES;
    p = queue;
    for (const char *old; (old = next_event(&p, &n)) != NULL;) {
        if (skip > 0) {
            skip--;
            continue;
        }
        if (used + n + 2 > cap) break;
        memcpy(out + used, old, n);
        used += n;
        out[used++] = '\n';
    }
    if (add && used + strlen(line) + 2 <= cap) used += (size_t)snprintf(out + used, cap - used, "%s\n", line);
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
