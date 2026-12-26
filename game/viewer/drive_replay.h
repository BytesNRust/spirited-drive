/* --drive's replay: the race recorded as the original records it (0044edd8,
 * 00450020 on each tick) and played back through the ported director. */
#ifndef TNFS_DRIVE_REPLAY_H
#define TNFS_DRIVE_REPLAY_H

#include "game/race/dash_art.h"
#include "game/race/hud.h"
#include "game/race/race_replay_image.h"
#include "game/race/race_replay_seek.h"
#include "game/race/race_sim.h"
#include "game/race/race_view.h"
#include "game/race/replay_panel.h"
#include "viewer/drive_panel.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    RaceReplayDirector dir;
    uint8_t *recording;   /* 004c53b4: REPLAY_RECORDING_SIZE */
    int16_t *fine;        /* port (wheel fine steering): the wheel's value of each slot of the recording's words (race_replay_fine.h): REPLAY_FINE_VALUES; NULL none */
    RaceSim *sim;
    RaceViews *views;
    int key_down;         /* the development key's state the frame before */
    int32_t *pace;        /* race_run's copy of 004c53a0 (RaceRunWords), kept equal to the director's; NULL none */
    int32_t *timer;       /* race_run's 004bb8d8 and 004c5594, the director's words too (the controls' Esc waits on */
    int32_t *due;         /* the timer; a seek keeps and puts them back): read in before 00450020, out after; NULL none */
    HudState *hud;        /* 0041e358's 004f9a28 (hud->unknown_4f9a20[2]); NULL none */
    const uint8_t *key_flags;  /* 004c693c (drive_input's keys) for 0044f55c; NULL: the controls take no keys */
    DashArt *dash;        /* the controls' boxes, lit shapes and words 00513888.. (0044f55c); NULL none */
    int32_t last_key;     /* 004c53c4 */
    int32_t last_pressed; /* 004c53cc */
    int16_t mouse_buttons;     /* 00524792 as 0044f55c last read it */
    int32_t last_x, last_y;    /* 005137ec, 005137e8: the pointer 0044f55c saw */
    DrivePanel *panel;         /* the view panel's words 0052b8d4.. (00471460), drawn by drive_panel; NULL none */
    const ReplayArt *replay_art;  /* its buttons and boxes (0052b6a8.., 0052b804) */
    ReplayPanelMouse view_mouse;  /* 004718c0's 00524792, 004c5f90, 0052b900 / 0052b8fc */
    int32_t view_last_key;     /* 004c5f94: 00471a38's key the frame before */
    size_t file_size;     /* port: its size, the trailers past REPLAY_FILE_SIZE included (0: not given) */
    const uint8_t *file;  /* a .RPL played back (REPLAY_FILE_SIZE bytes, the caller's): 0044d514 reads it; NULL none */
    size_t file_at;       /* 0044d514's reads so far */
    uint32_t seed;        /* 004fb7f4: the race's seed, for the setup 0044d420 writes */
    int32_t *done;        /* race_run's 004c5590, the frames run: put back to the timer when a replay is left; NULL none */
} DriveReplay;

/* 0044edd8 on the sim's race, in a local game (004fbb0c 1): the recording
 * allocated and the replay's words set; the sim's tick then runs 00450020.
 * 0 when the recording could not be allocated (the race runs unrecorded). */
int drive_replay_start(DriveReplay *r, RaceSim *sim, RaceViews *views);

/* A development key standing in for the menus (the in-race menu's replay,
 * 00447564, is not wired; the controls, 0044f55c, are, through key_flags and
 * dash, and the view panel 00471460 through panel and replay_art):
 * pressed while racing, the director's replay from the start (request 2,
 * 0044f188 with 2); pressed during a replay, back to the race where it
 * stood (request 7, 0044f090). `down` is the key's state this frame. */
void drive_replay_key(DriveReplay *r, int down);

/* port (replay bare): 1 while the replay's controls and pointer are hidden (a double click on the picture during a
 * replay hides and shows them, game/race/replay_bare.h); drive_hud does not draw them then */
int drive_replay_bare(void);

/* A replay control pressed once (test harness: TNFS_REPLAY_BUTTONS): 1..4 the scrub buttons (to the start, to the end,
 * back, forward), 5..9 the transport's (pause, play, slow, slower, slowest) */
void drive_replay_press(DriveReplay *r, int which);

/* 0044eef8 at the race's end: Replay.rpl written to the player's directory (0044d420), then the recording freed (the file 0044d420
 * writes is left to the menus that read it back). */
void drive_replay_end(DriveReplay *r);

/* port (replay colours): the paint each racing slot wears in this race (PAINT_OWN, PAINT_SECOND, PAINT_CATALOGUE + k; REPLAY_PAINT_NONE for none), written after the replay's blocks when it is saved */
void drive_replay_set_paints(const uint8_t paint[8]);

/* port (snow_weather): whether this race runs on snow (its grip), written after the paints when the replay is saved */
void drive_replay_set_snow(int snow);

/* port (replay conditions): the time of day (port_light_time), weather and direction of this race, written after the snow record when the replay is saved */
void drive_replay_set_conditions(int light_time, int weather, int reverse);
/* port (replay mode): the mode this race runs in, with its wet grip, reversed rows and the rivals' grip */
void drive_replay_set_mode(int mode, int rain_grip, int reverse_rows, int rival_grip);
/* port (replay extras): the moon's textures (the switch), the moon's gravity (0/1) and the gravel (RALLY_GRAVEL_*) this race ran with */
void drive_replay_set_extras(int moon, int lunar_gravity, int gravel);

/* port (dep59 1b): the race's field: with an added car its replay is saved as Replay.rpx, the cars' block (race_replay_cars_write) last,
 * and Replay.rpl is left as it was */
void drive_replay_set_cars(const RaceField *field);
/* port (dep59 step 3): the skin and paint each slot's added car wears (race_replay_image.h's ReplayLook; all "" an original's), written
 * after the cars' block of a Replay.rpx */
void drive_replay_set_looks(const ReplayLook looks[RACE_PLAYERS]);
/* port (police_car): the added car each police car looks like this race, written with its replay when any does */
void drive_replay_set_police(const char ids[RACE_CARS][REPLAY_CARS_ID]);
/* port (dep59 step 5, T5): the race's added track (NULL a CD's): with one its replay is saved as Replay.rpx, the track's block
 * (race_replay_track_write) after the looks' */
void drive_replay_set_track(const TrackPiece *piece);
/* 1 when the last replay this run kept was a Replay.rpx */
int drive_replay_kept_added(void);

/* The replay drive_replay_end just wrote, its file's name; NULL with none. */
const char *drive_replay_written(void);

#endif
