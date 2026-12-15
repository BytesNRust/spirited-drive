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
    USAGE_LINE_MAX = 6144,      /* one event's line, its NUL included: "settings" with 150 names is the longest */
    USAGE_QUEUE_LINES = 200,    /* the most kept, lines and bytes: the oldest go first */
    USAGE_QUEUE_MAX = 65536,
    USAGE_SETTINGS_KEYS = 150,
    USAGE_NET_TRIES = 10,       /* the most a session tells */
    USAGE_NET_SEQ_MAX = 20,
    USAGE_BATCH_EVENTS = 50,    /* the server's limits for one request */
    USAGE_BODY_MAX = 16384,
};

/* The screens a session can have opened (session_end's "screens") */
typedef enum {
    USAGE_SCREEN_CUSTOMIZE, USAGE_SCREEN_CUSTOMIZE_2, USAGE_SCREEN_CUSTOMIZE_3, USAGE_SCREEN_GRAPHICS, USAGE_SCREEN_CONTROLS, USAGE_SCREEN_AUDIO,
    USAGE_SCREEN_NETWORK, USAGE_SCREEN_MODE, USAGE_SCREEN_LOAD_REPLAY, USAGE_SCREEN_MODS, USAGE_SCREENS
} UsageScreen;

/* In every struct a field left zero (NULL) is the default and is left out of the line, but the ones marked "always". */
typedef struct {
    const char *mode, *lang;    /* always. "stock" "restored" "restomod"; "en" "de" */
    int width, height, fullscreen;   /* always */
    const char *input, *data;   /* always. "keyboard" "gamepad" "joystick"; "gamedata" "data" "original" */
    const char *edition;        /* "standard" "own" (a player's own edition's name never goes) */
    int mods;                   /* 0..99 */
} UsageSessionStart;

typedef struct {
    int64_t seconds;            /* always */
    int races;                  /* always */
    unsigned screens;           /* bits 1 << UsageScreen */
    int replays_seen, replays_saved;
    const char *update;         /* "shown" "opened" */
} UsageSessionEnd;

typedef struct {
    const char *track, *car;    /* always. usage_track / usage_car */
    const char *mode, *kind;    /* always. kind: "time_trial" "head_to_head" "single" "tournament" */
    int laps;                   /* always */
    const char *result;         /* always. "finished" "quit" "dnf" */
    int position, seconds;      /* always; position 0: none */
    const char *net;            /* "host" "guest" "watch"; NULL outside a network race */
    int humans;                 /* 1..8 */
    const char *drop;           /* "me" "others" ("none" is the default) */
    int net_seq;                /* the race's number on its link, 1..20 */
    const char *weather, *light;     /* "fog" "rain" "storm" "snow"; "dawn" "dusk" "night" */
    int mirror, rally, reverse, cheats;
    const char *difficulty;     /* "easy" "hard" */
    const char *gearbox;        /* "auto" "manual" */
    int has_camera, camera;     /* camera 0..5, sent when has_camera */
    int racers;                 /* 1..8 */
    int has_progress, progress; /* per cent of the race distance the car reached, 0..100, sent when has_progress */
    int first;                  /* 1: the install's first race */
    int fps, hz;                /* 1..1000 */
} UsageRaceEnd;

typedef struct {
    const char *where, *version;   /* "wizard" "menu" "race" "net"; the version of the session that ended badly */
    const char *track, *mode;      /* NULL: left out; only with "race" or "net" */
} UsageCrash;

typedef struct {
    const char *result;         /* always. "done" "quit" "copy_failed" */
    int seconds;                /* always */
    const char *source, *mode;  /* "folder" "iso"; a mode */
    int retries, use_anyway;    /* 0..9; 0 1 */
} UsageWizard;

/* The id a stock track or car goes by (formats/stock_content.h's number), "added" for anything else */
const char *usage_track(int track);
const char *usage_car(int car);

/* Each writes one event's line (JSON, no line end) into `out`: its length, or 0 when a word is not one of the field's, or it does not fit.
 * Numbers out of the field's range are brought into it. `ts`: seconds UTC. */
int usage_line_session_start(char *out, size_t cap, int64_t ts, const UsageSessionStart *e);
int usage_line_session_end(char *out, size_t cap, int64_t ts, const UsageSessionEnd *e);
int usage_line_race_end(char *out, size_t cap, int64_t ts, const UsageRaceEnd *e);
int usage_line_crash(char *out, size_t cap, int64_t ts, const UsageCrash *e);
/* role "host" "join" "watch"; result "ok" "host_failed" "no_network" "no_answer" "full" "no_room" "unknown_track"; found "lan" "direct" or NULL */
int usage_line_net_try(char *out, size_t cap, int64_t ts, const char *role, const char *result, const char *found);
int usage_line_wizard(char *out, size_t cap, int64_t ts, const UsageWizard *e);
/* the settings' file key names that differ from the mode's own (names only): a name that is not [a-z0-9_]{1,32}, and the machine's own keys
 * (psx_dir, profile, light_edit), are left out */
int usage_line_settings(char *out, size_t cap, int64_t ts, const char *mode, const char *const *keys, int count);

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
