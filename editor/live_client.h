/* Studio's end of the live view of a track: it runs `tnfs --live` (game/viewer/live_run.h), writes the commands to its input (core/live/live_wire.h),
 * reads its replies from its output and its frames from the shared memory (core/live/live_frame.h). Nothing here waits for the game but the stop. */
#ifndef TNFS_TRACK_EDITOR_LIVE_CLIENT_H
#define TNFS_TRACK_EDITOR_LIVE_CLIENT_H

#include "live/live_shm.h"
#include "proc_run.h"

#include <stddef.h>
#include <stdint.h>

/* what the track is shown in; the time can be changed while the game runs (live_client_tod), the rest takes a start */
typedef struct {
    int time;           /* LIGHT_TIME_* (game/sys/port_settings.h), 0 day */
    int weather;        /* 0 clear, 1 fog, 2 rain, 3 storm */
    int mirror, rally;
} LiveConditions;

typedef struct {
    const char *game;   /* the game's program */
    const char *data;   /* the game's files (--data), only read */
    const char *user;   /* a player folder of its own */
    const char *mods;   /* NULL for none */
    const char *stem;   /* the track: "AL1" */
    int stage;          /* of a track of its own with several roads, from 1; 0 for the first */
    int car;            /* the game's --car; 0 its first */
    LiveConditions conditions;
    const char *rows;   /* NULL for none, else where the game writes the rows it makes, at each load of the light (TNFS_LIGHT_ROWS_BEFORE) */
    const char *masks;  /* NULL for none, else a folder of <TRACK>/<name>.png in front of the game's own track masks (TNFS_TRACK_MASKS) */
} LiveClientSetup;

typedef struct {
    ProcRun run;           /* running, exit_code and the game's log */
    LiveShm shm;
    size_t seen;           /* of run.log_total: what has been read for replies */
    char line[160];
    size_t line_len;
    uint32_t frame_seen;   /* live_frame_read's */
    unsigned frames;       /* frames told so far */
    unsigned picks;        /* picks answered so far; the last one's: */
    int pick_kind, pick_node, pick_column, pick_object;   /* game/race/view_pick_id.h: ViewPickId's fields */
    unsigned refused;      /* tracks and lights the game could not read */
    int nodes;             /* the road's nodes, told once the track is loaded; 0 until then */
    int car_model;         /* the car the game has on the road, -1 not told yet; then where it stands (x, z, 16.16 metres) and its heading (24-bit angle) */
    int32_t car_at[2];
    int car_heading;
    unsigned cars;         /* times it was told */
    int at_node;           /* the last node asked about with live_client_at and answered, -1 none yet; then where it is (16.16 metres) and the road's heading there */
    int32_t at_pos[3];
    int at_heading;
} LiveClient;

/* `c` all zero or stopped. `base` is the environment it starts from (NULL terminated, NULL for none): its TNFS_* and SDL_* are dropped. 1, or 0 with `why`. */
int live_client_start(LiveClient *c, const LiveClientSetup *s, char *const *base, char *why, size_t why_cap);
/* takes its replies: 1 while it runs */
int live_client_poll(LiveClient *c);
/* 1 with a frame not taken yet copied into rgb (cap bytes, 3 a pixel, rows top down) */
int live_client_frame(LiveClient *c, uint8_t *rgb, size_t cap, int *w, int *h);
/* the commands: 0 when the game takes no more. Positions are 16.16 metres, angles 0x1000000 a turn, the lane offset right positive. */
int live_client_chase(LiveClient *c, int32_t node, int32_t lane);
int live_client_at(LiveClient *c, int32_t node);   /* where the node is, in at_* */
/* LIVE_CAR: where the car stands (the turn from the road's heading), whatever the camera */
int live_client_car(LiveClient *c, int32_t node, int32_t lane, int32_t turn);
/* LIVE_LOOK: the view (0..LIVE_VIEWS-1), whether the car shows and whether its headlights are turned off (with no car there are none either way) */
int live_client_look(LiveClient *c, int view, int car_shown, int headlights_off);
int live_client_cam(LiveClient *c, int32_t x, int32_t y, int32_t z, int32_t yaw, int32_t pitch);
int live_client_tri(LiveClient *c, const void *tri, size_t size);   /* the whole TRI */
int live_client_light(LiveClient *c, const void *text, size_t size);   /* a track_light text to light the track with; refused counts one it could not read */
int live_client_settle(LiveClient *c);                              /* make the light again */
int live_client_tod(LiveClient *c, int time);                       /* the light's time of day (the game's LIGHT_TIME_*) */
int live_client_pick(LiveClient *c, int x, int y);                  /* what is under the frame's pixel */
/* 1 while the game has not taken all that was written: hold the next TRI back */
int live_client_busy(const LiveClient *c);
/* asks it to leave, waits two seconds at most, ends it, frees all; `c` is ready for a start */
void live_client_stop(LiveClient *c);

#endif
