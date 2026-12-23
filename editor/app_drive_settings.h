/* Settings > Drive settings: the game settings the drives and the Live view use (car_race.h's Studio folder), copied from one of the installed game's modes, dropped, or changed in the game
 * itself, opened on that folder. No window. */
#ifndef TNFS_TRACK_EDITOR_APP_DRIVE_SETTINGS_H
#define TNFS_TRACK_EDITOR_APP_DRIVE_SETTINGS_H

#include "app.h"

#ifdef __cplusplus
extern "C" {
#endif


/* opens the game on its menus with Studio's settings folder, started from the installed game's when Studio has none, in a window; 1 when it started, else the reason is in the status */
int app_drive_settings_open(App *a);
/* every frame: 1 while that game is open */
int app_drive_settings_poll(void);
/* ends it if it is open */
void app_drive_settings_close(void);
/* copies a mode of the installed game (CAR_RACE_MODE_*), or drops Studio's own; the status says what happened */
void app_drive_settings_copy(App *a, int mode);
void app_drive_settings_installed(App *a);

#ifdef __cplusplus
}
#endif

#endif
