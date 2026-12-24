/* Making a project from the New project and Clone windows: the files are written off the window's thread (app_job.h), since a car or a track takes
 * seconds, more on a slow or network disk. The four creators (app_new_car.c, app_clone.c, app_track_kit.c, app_export_track.c) fill App::create and
 * call app_create_run; what follows the files (the error said, the list read, the project opened) is app_create_run's or app_create_poll's. No window. */
#ifndef TNFS_TRACK_EDITOR_APP_CREATE_H
#define TNFS_TRACK_EDITOR_APP_CREATE_H

#ifdef __cplusplus
extern "C" {
#endif

struct App;

enum { APP_CREATE_CAR, APP_CREATE_CLONE, APP_CREATE_KIT, APP_CREATE_EXPORT, APP_CREATE_TWEAK_CAR, APP_CREATE_TWEAK_TRACK };

/* makes what App::create says: with App::create.async set, in a thread (1 when started; app_create_poll ends it), else here and now (1 when made and open) */
int app_create_run(struct App *a, int kind);
/* every frame: 1 while the files are being written; when they are, the project is opened and the wizard closed, or the reason said and the wizard left up */
int app_create_poll(struct App *a);

#ifdef __cplusplus
}
#endif

#endif
