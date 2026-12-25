/* The car page's dash view shortcuts: the game started straight at the dash, by day or by night, dry or in the rain, in the window shape picked. One of the game's cars is
 * driven as the Drive button drives it (its tweak or its masks as they are); a car of the workspace is built again first, so what was just changed is what is seen. */
#ifndef TNFS_TRACK_EDITOR_APP_DASH_DRIVE_H
#define TNFS_TRACK_EDITOR_APP_DASH_DRIVE_H

#include "app.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 1 when the open car has the shortcuts: one of the game's you drive, or one of the workspace's own */
int app_dash_drive_possible(const App *a);
/* a->dash_choice made the open project's last one (read once a project) */
void app_dash_drive_choice(App *a);
/* keeps a->dash_choice and starts: 1 when the game, or the build before it, was started */
int app_dash_drive(App *a);
/* every frame, after app_car_build_poll: the car built, its drive starts */
void app_dash_drive_poll(App *a);

#ifdef __cplusplus
}
#endif

#endif
