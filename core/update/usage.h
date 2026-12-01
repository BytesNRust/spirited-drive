/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Usage statistics v2, the pure part: the events' lines, the queue of them, the batch posted and what an answer means. The JSON is the one agreed with
 * the server (POST <api>/spirited-drive/v2/events): every value is of a closed list or a bounded number, so nothing a player or a mod wrote can go out.
 * Who may send, and the files, are game/sys/port_usage.h. */
#ifndef TNFS_USAGE_H
#define TNFS_USAGE_H

#include <stddef.h>
#include <stdint.h>

#define USAGE_API_URL "https://api.bytesnrust.com/spirited-drive/v2/events"

enum {
    USAGE_ID_LEN = 32,          /* hex characters */
    USAGE_LINE_MAX = 256,       /* one event's line, its NUL included */
    USAGE_QUEUE_LINES = 200,    /* the most kept: the oldest go first */
    USAGE_QUEUE_MAX = USAGE_QUEUE_LINES * USAGE_LINE_MAX,
    USAGE_BATCH_EVENTS = 50,    /* the server's limits for one request */
    USAGE_BODY_MAX = 16384,
};

typedef struct {
    const char *mode, *lang;    /* "stock" "restored" "restomod"; "en" "de" */
    int width, height, fullscreen;
    const char *input, *data;   /* "keyboard" "gamepad"; "gamedata" "data" "original" */
} UsageSessionStart;

typedef struct {
    const char *track, *car;    /* usage_track / usage_car */
    const char *mode, *kind;    /* kind: "time_trial" "head_to_head" "single" "tournament" */
    int laps;
    const char *result;         /* "finished" "quit" "dnf" */
    int position, seconds;      /* position 0: none */
    const char *net;            /* "host" "guest" "watch"; NULL (left out) outside a network race */
} UsageRaceEnd;

typedef struct {
    const char *where, *version;   /* "wizard" "menu" "race" "net"; the version of the session that ended badly */
    const char *track, *mode;      /* NULL: left out; only with "race" or "net" */
} UsageCrash;

/* The id a stock track or car goes by (formats/stock_content.h's number), "added" for anything else */
const char *usage_track(int track);
const char *usage_car(int car);

/* Each writes one event's line (JSON, no line end) into `out`: its length, or 0 when a word is not one of the field's, or it does not fit.
 * Numbers out of the field's range are brought into it. `ts`: seconds UTC. */
int usage_line_session_start(char *out, size_t cap, int64_t ts, const UsageSessionStart *e);
int usage_line_session_end(char *out, size_t cap, int64_t ts, int64_t seconds, int races);
int usage_line_race_end(char *out, size_t cap, int64_t ts, const UsageRaceEnd *e);
int usage_line_crash(char *out, size_t cap, int64_t ts, const UsageCrash *e);

/* `queue` (lines, each ending in '\n') with `line` added at its end, the oldest lines dropped past USAGE_QUEUE_LINES, into `out` (cap >=
 * USAGE_QUEUE_MAX holds any): its length. A line that is not a whole event ({...}) or is too long is not added. */
size_t usage_queue_add(const char *queue, const char *line, char *out, size_t cap);

/* `queue` past its first `lines` lines */
const char *usage_queue_after(const char *queue, int lines);

/* 32 lowercase hex characters from 16 random bytes; usage_id_ok: 1 for exactly that shape */
void usage_id_format(const uint8_t random[16], char out[USAGE_ID_LEN + 1]);
int usage_id_ok(const char *id);

/* The request's body from the queue's first lines (at most USAGE_BATCH_EVENTS, `cap` and USAGE_BODY_MAX): how many lines went in; 0 when there is
 * nothing to send, or the id or the version cannot be. `version` in the API's form (update_api_version), `internal` 1 for a machine of ours. */
int usage_batch(const char *queue, const char *id, const char *version, const char *platform, int internal, char *body, size_t cap);

/* 1 when the lines sent leave the queue after the answer `status` (HTTP's; 0: no answer): only on the server's word about that batch, taken (2xx) or
 * never to be (400, 413: kept, it would hold back every later event). Anything else (no network, 404 before the server has the endpoint, 429 the
 * day's limit, 5xx) keeps them. The queue's own limit (USAGE_QUEUE_LINES) is the one other way a line goes. */
int usage_reply_drops(int status);

#endif
