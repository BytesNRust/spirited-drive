/* Drive's session: what a test drive puts in the scratch player folder so that the game takes the pieces the way a player's game would. The pieces are installed
 * by the game's own installer (install_job); this module writes the edition that names them ("Studio test", editions/studio-test.ini, edition=studio-test in
 * restomod.cfg) and says which `--mods` folder, if any, goes over the edition (the live copy of the light). The text is made by pure functions. */
#ifndef TNFS_TRACK_EDITOR_DRIVE_SESSION_H
#define TNFS_TRACK_EDITOR_DRIVE_SESSION_H

#include "formats/edition_ini.h"

#include <stddef.h>

#define DRIVE_SESSION_EDITION "studio-test"
#define DRIVE_SESSION_NAME "Studio test"

typedef struct {
    int tweaks, cars, tracks;                          /* the pieces of the session, by the ids the installer gave them (the first tweak wins) */
    char tweak[EDITION_TWEAKS_MAX][EDITION_ID_MAX + 1];
    char car[EDITION_LIST_MAX][EDITION_ID_MAX + 1];    /* added cars: after the game's own */
    char track[EDITION_TRACKS_MAX][EDITION_ID_MAX + 1];
} DriveSession;

/* adds a piece of a kind; 0 with `why` when its id is not a piece's, the list is full or it is there already */
int drive_session_add_tweak(DriveSession *s, const char *id, char *why, size_t why_cap);
int drive_session_add_car(DriveSession *s, const char *id, char *why, size_t why_cap);
int drive_session_add_track(DriveSession *s, const char *id, char *why, size_t why_cap);

/* the edition's file text: the game's own cars and tracks in their order (so the numbers of the menus mean the same), then the session's pieces, then its tweaks.
 * The length; 0 with `why` when it does not fit */
int drive_session_edition_text(const DriveSession *s, char *out, size_t cap, char *why, size_t why_cap);

/* the line that makes restomod.cfg use the edition */
const char *drive_session_cfg_line(void);

/* editions/studio-test.ini in the player folder `user`, and its line at the end of restomod.cfg (which car_race_user_files wrote). 1; 0 with `why` */
int drive_session_write(const char *user, const DriveSession *s, char *why, size_t why_cap);

#endif
