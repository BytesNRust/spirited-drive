/* Drive's memory of a project (Studio M3): the last choice made in the Drive dialog (<project>/studio/drive.ini) and whether the build that was last driven is the one
 * the project has now, "Tested" (<project>/studio/state.ini, the hash of the zip that was driven). Plain text files, read and written by pure functions. */
#ifndef TNFS_TRACK_EDITOR_DRIVE_STATE_H
#define TNFS_TRACK_EDITOR_DRIVE_STATE_H

#include <stddef.h>
#include <stdint.h>

/* whose a piece of the choice is: the game's, a project of the workspace, a mod installed in the player's folder */
enum { DRIVE_GAME = 0, DRIVE_WORKSPACE = 1, DRIVE_INSTALLED = 2 };

typedef struct {
    char track[64];   /* a track's id (an own project's, or an original's stem of the game's list); "" for none picked */
    int track_own;    /* DRIVE_*: whose piece `track` is */
    char car[64];     /* a car's id (an own project's) or the number of the game's menu as text ("0".."11") */
    int car_own;      /* DRIVE_*, as track_own */
    int night;        /* 1: at night, 0: by day */
    int race;         /* the game's race type: 0 a time trial, 1 head to head, 2 a single race */
} DriveChoice;

void drive_choice_default(DriveChoice *c);
/* reads <dir>/studio/drive.ini into `c` (which the caller made default): 1 when the file was there; a value that is not valid is left as the default */
int drive_choice_load(const char *dir, DriveChoice *c);
/* writes it, making <dir>/studio when needed: 1 when written */
int drive_choice_save(const char *dir, const DriveChoice *c);

/* the car page's dash view shortcuts (app_dash_drive.h) keep their own last choice, <dir>/studio/dash_drive.ini */
typedef struct {
    int night, rain;   /* 1: by night, in the rain */
    int screen;        /* 1 4:3, 2 16:10, 3 16:9, 4 21:9 (RaceLook screen) */
} DashDriveChoice;

void dash_drive_choice_default(DashDriveChoice *c);
int dash_drive_choice_load(const char *dir, DashDriveChoice *c);
int dash_drive_choice_save(const char *dir, const DashDriveChoice *c);

/* the last part of the folder path `dir`, whichever separator it uses (Windows resolves a path with backslashes) and with or without one at its end */
void drive_folder_name(const char *dir, char *name, size_t cap);

/* the hash of a file's bytes (FNV-1a, 32 bits): 1, or 0 when it cannot be read */
int drive_file_hash(const char *path, uint32_t *hash);

/* "Tested": 1 when state.ini of <dir> holds exactly this build's hash */
int drive_tested_is(const char *dir, uint32_t hash);
/* records the build that was driven to its end without a failure: 1 when written */
int drive_tested_set(const char *dir, uint32_t hash);
/* forgets it (the project changed or the drive failed) */
void drive_tested_clear(const char *dir);

#endif
