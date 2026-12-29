/* The live view of the track being edited: a scratch player folder with the last build installed, the game on it (live_client.h), and the edits sent as
 * they come: the newest road at most every 50 ms, the light made again on release or after 300 ms still. No file is written while editing. */
#ifndef TNFS_TRACK_EDITOR_LIVE_VIEW_H
#define TNFS_TRACK_EDITOR_LIVE_VIEW_H

#include "install_job.h"
#include "live_client.h"

#include <stddef.h>
#include <stdint.h>

typedef enum { LIVE_VIEW_OFF = 0, LIVE_VIEW_INSTALLING, LIVE_VIEW_RUNNING, LIVE_VIEW_FAILED } LiveViewState;

typedef struct {
    LiveViewState state;
    InstallJob install;     /* its run.log while installing, or when that failed */
    LiveClient client;      /* the frames and the picks; its run.log is the game's */
    char why[300];          /* FAILED: what happened */
    int stale;              /* the light is older than the road: "light updating" */
    unsigned sent, settled; /* roads sent and lights asked again, since the start */
    unsigned lights;        /* light texts sent (live_view_light), since the start */
    /* the rest is the session's */
    char *const *base;
    char game[1024], data[1024], temp[1024], user[1024], id[64];
    char masks_from[1040];   /* set by the caller after live_view_start: a flat folder of this track's mask PNGs the view shows instead of the game's own; "" for none */
    char rows[1040];   /* a track of the game's: where it writes the light rows it makes */
    int stage;              /* LiveClientSetup's */
    int car;                /* LiveClientSetup's: set after the start, before the game runs, as the next */
    LiveConditions conditions;   /* its rally is dropped when the track has no rally art */
    int rally_art;          /* RUNNING: the installed track has rally art (_R01.FAM) */
    uint8_t *road;          /* the newest road told, `road_len` bytes */
    size_t road_len;
    int waiting;            /* it has not been sent */
    int held, released;
    double sent_at, edited_at;
    int time, sent_time;    /* live_view_time's; the one the game has (it starts at `conditions.time`) */
    int game_track;         /* the game's own track, nothing installed */
    char *light;            /* the newest light text told, `light_len` bytes */
    size_t light_len;
    int tod_flying;         /* a time of day told, no picture since */
    unsigned tod_frame;     /* the client's frames when it was told */
    int light_waiting, light_flying;   /* not sent yet; sent, its picture not here yet */
    unsigned light_frame, light_refused;   /* the client's counts when it was sent */
} LiveView;

/* Installs `zip` (the piece `id`'s build) into a scratch player folder, then runs the game on it. `v` all zero or stopped; `base` is the environment
 * (kept, not copied), `stage` LiveClientSetup's. `zip` NULL: the game's own track `id`, nothing installed. 1, or 0 with `why`. */
int live_view_start(LiveView *v, const char *game, const char *data, const char *zip, const char *id, int stage, char *const *base, char *why, size_t why_cap);
/* every frame, `now` in seconds */
void live_view_poll(LiveView *v, double now);
/* the road as it is now (build_road_tri's): kept and sent when it differs from the last told. `road` is taken (freed here). */
void live_view_road(LiveView *v, uint8_t *road, size_t len, double now);
/* the track's light as it is edited (a track_light text): kept, and sent when it differs from the last told, one at a time: the next waits for the picture of
 * the one before, so none queues and the last one always goes. `text` is taken (freed here). */
void live_view_light(LiveView *v, char *text, size_t len);
/* 1 while a light or a time of day told has no picture yet */
int live_view_light_pending(const LiveView *v);
/* the time of day to show (the game's LIGHT_TIME_*, 0 day): told when the game runs, and when it changes */
void live_view_time(LiveView *v, int time);
/* 1 while the person drags: the light waits for the release, or for the road to be still */
void live_view_hold(LiveView *v, int held);
/* ends the game, removes the scratch folder, frees all; `v` is ready for a start */
void live_view_stop(LiveView *v);

#endif
