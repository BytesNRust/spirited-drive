/* What the parts of the editor's App (app.c and the app_*.c split from it) share and app.h does not offer the window. */
#ifndef TNFS_TRACK_EDITOR_APP_INTERNAL_H
#define TNFS_TRACK_EDITOR_APP_INTERNAL_H

#include "app.h"

/* 1 when a track project is open: the track's actions say so when it is not */
int app_track_open(App *a);

/* an own track's build ended with `zip`: it is the project's zip now, and the status says it */
void app_track_built(App *a, const char *zip);
/* the package car build writes: build/<id>.zip */
int app_car_zip_path(const App *a, char *out, size_t cap);
/* a kit with no car file yet is built, in a thread, as it opens */
void app_build_unbuilt_kit(App *a);
/* Build on a kit: car build's work, in a thread */
int app_build_car(App *a, int files_only);
/* a track's check is recorded when the track is opened or saved */
void app_record_track_check(App *a);
/* the open whole track's plan, points and scenery are read again after a write, the view as it was */
void app_kit_plan_reread(App *a);

#endif
