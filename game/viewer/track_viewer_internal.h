#ifndef TRACK_VIEWER_INTERNAL_H
#define TRACK_VIEWER_INTERNAL_H
/* What track_viewer.c and track_viewer_field.c share: the race field's making (split out of track_viewer.c, no behaviour change). */
#include "viewer/drive_session.h"
#include "game/race/race_sim.h"

enum {
    HEAD_TO_HEAD = 1,       /* RaceField.race_type */
    SINGLE_RACE = 2,
    DRIVE_SEED = 0x2b67,    /* 004fb7f4's stand-in for --drive without the menus */
    REPLAY_KIND = 1,        /* 00524e9f for a replay played back (0042c498's 1..3): any set */
    WARRIOR_CAR = 11        /* the secret car (CONCEPTCAR), "Traffc" */
};

extern int drive_snow;   /* this race's track is a snowy one and the switch is on (set before the field is made) */

const ReplayConditions *drive_replay_extras(void);
int drive_lunar_gravity_race(const char *name, int arcade);
int drive_race_rain_grip(void);
int drive_race_reverse_rows(void);
int drive_field_init(RaceField *field, const char *name, int racers, int race_type, uint32_t seed, uint32_t flags);
int drive_field_entries(RaceField *field, const char *data_root, int model, int racers, const uint8_t *entries);
int drive_field_replay(RaceField *field, int *arcade, const char *data_root);
void drive_field_port(RaceField *field, const char *name, int arcade);
const uint8_t *drive_wet_open_make(const Tri *tri, const char *name, int reversed);

/* the replay being played (track_viewer_replay.c sets them) */
extern int drive_menus_on;
extern const ReplayRace *replay_of;
extern size_t drive_replay_file_size;
extern const uint8_t *drive_replay_file;
extern int drive_replay_request;

#endif
