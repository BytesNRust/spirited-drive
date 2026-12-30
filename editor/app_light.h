/* The app's Track light window and Light step (app_light.c). app.h includes this at its end. */
#ifndef TNFS_TRACK_EDITOR_APP_LIGHT_H
#define TNFS_TRACK_EDITOR_APP_LIGHT_H

#include "app.h"

/* The Track light window (dep98 step 2, part C; app_light.c). app_set_light_dir says which folder it tunes (a->light_dir). app_open_light closes what is open (the
 * caller asked first: app_ask APP_ACT_OPEN_LIGHT) and opens the window on that folder, at the first track's day; 0, with open_error, when the folder is no light folder. */
void app_set_light_dir(App *a, const char *dir);
int app_open_light(App *a);
int app_light_read(App *next, const App *a, const char *dir, int track);   /* the light folder `dir` into `next`, which is all this writes (it can run in a thread); 1, or 0 with next->status */
void app_light_take(App *a, App *next);                                     /* `next` takes `a`'s place and is freed */
int app_open_light_on(App *a, int track);   /* the same on the light folder a->light_dir, at that track (light_ui_track's index) */
/* The game's own light folder: <program's folder>/../Resources/data (a packaged app) or <program's folder>/data, the first that holds a track_light/ folder; 1 and its
 * path in `out`, else 0. A packaged Studio has no source tree to tune, so this is what it offers until a folder is chosen. */
/* 1 when a path runs through a folder named *.app (Save refuses those; no default is taken there) */
int app_light_in_bundle(const char *path);
int app_light_default_dir(const char *game, char *out, size_t cap);

/* The window edited a->light.session.file (light_file_set_*): the photo is due. */
void app_light_touch(App *a);
/* the same for a change that keeps its own history (a stroke of the brush, an Undo) */
void app_light_touch_kept(App *a);
/* Copy to... (light_track_copy.h): the `index`-th line of `kind` (LT_BRIGHTNESS, LT_TONE, LT_LAMP) at the open time, to the times in `times` (bit t). `mode` 0: a clash waits for the window's Replace /
 * Skip / Cancel (light.copy_pending); 1 replaces the lines that clash, 2 leaves them. The result is in light.copy_note (and copy_detail); the game's limits refuse the whole copy with light.error. 1 when
 * it did what was asked or is waiting, 0 when refused. */
int app_light_copy(App *a, int kind, int index, unsigned times, int mode);
/* The window's answer to a waiting clash: 1 Replace, 2 Skip, 3 Cancel. */
int app_light_copy_answer(App *a, int answer);
/* takes back the last brush stroke on the light band; 1 when there was one */
int app_light_undo(App *a);
int app_light_redo(App *a);
/* Revert and Save of the file (light_session.h); Save says why it refused in light.error and the status. */
void app_light_revert(App *a);
int app_light_save(App *a);
/* The photo: takes one now of the working copy at the track, time and node (the game headless, light_photo.h); refused, with light.error, with no game, no CD data or no file. */
int app_light_photo(App *a);
/* one photo of the A/B pair on LightUi::ab: the working light, or with `original` the game's own at `node` with the camera and time of the last one. 1, or 0 with `why` */
int app_light_ab_photo(App *a, int original, unsigned node, char *why, size_t cap);
/* Every frame, with the clock `now` in seconds: takes the photo job's output and picture, and starts the photo that is due once `now` is LIGHT_UI_SETTLE past the last
 * change. 1 while a job runs. */
int app_light_poll(App *a, double now);
/* 1 while a change still waits for its photo (the settle time, before app_light_poll starts it) */
int app_light_photo_due(const App *a);
/* part D: what is shown beside the photo, LIGHT_COMPARE_OFF, _BEFORE (the files as they are on disk) or _FOUR (the four times of day); the pictures are made on the poll */
void app_light_set_compare(App *a, int mode);
/* The test drive (light_drive.h): the game in a window of its own on this track, time and node, the working copy in front of the real files; each edit rewrites the copy and the
 * game reads it again without Save. A change of track, time, node or weather restarts it (once it settles), so the game never shows the old one. The photos wait while it runs
 * (one game at a time). app_light_drive starts it (0 with the status saying why: the game, the files, another game running); app_light_drive_stop ends it. */
char *app_light_game_text(App *a, size_t *size);   /* the working light as the game reads it (unsaved edits too), malloc'd; NULL without a file or out of memory */
int app_light_drive(App *a);
void app_light_drive_stop(App *a);
int app_light_drive_running(const App *a);
/* The light engine of the Track light window's switch (1 old, 2 new), when it is shown (LightUi.engine): the file edited and saved, the photo, Drive and Live view follow. */
void app_light_set_engine(App *a, int engine);
void app_light_set_weather(App *a, int weather);
/* the look switches of the Retouch's Drive window */
RaceLook *app_retouch_look(App *a);
/* a car, race or look picked there: a running drive starts again with it */
void app_light_drive_again(App *a);
int app_light_busy(const App *a);
/* lets go of the window's session and photo (app_free) */
void app_light_free(App *a);
/* 1 when the Track light panels have a file open: the Track light window, or an own track's Light step */
int app_light_here(const App *a);
/* A whole track's Light step shows another stage's light.txt (0 for stage 1); 0, with the reason shown, while the open one is unsaved. */
int app_light_kit_stage(App *a, int stage);
/* An own track's Light step: opens <project>/light/track_light/<STEM>1.txt (made with nothing set when it is not there) on the road as it is; again when the road's node
 * count changed and nothing is unsaved. Called while the step is drawn. */
void app_light_own_sync(App *a);
/* the road's lamp textures into light.pools, for the track or stage whose light is open: read then and when the masks change, never per frame */
void app_light_pools(App *a);

/* The window on another light folder (the Choose... button): refused, with light.error and the status, while the working copy has unsaved changes or when the folder
 * is no light folder (light_session_open's reason); then nothing changes. 1 when it is on the folder, kept as a->light_dir for the rest of the session. */
int app_light_set_folder(App *a, const char *dir);
/* The track (light_ui_track's index) and time (0..3) of the file: refused, with light.error, while the working copy has unsaved changes (Save or Revert first). */
int app_light_select(App *a, int track, int time);
/* The photo's node, clamped to the file's road. */
void app_light_set_node(App *a, long node);
/* The photo's camera (light_photo_view_name), clamped; the person's choice for the next sessions too (light_photo_view_pref_set). */
void app_light_set_view(App *a, int view);
/* The HUD in the photo (off by default: the photo is for the light); kept like the view. */
void app_light_set_hud(App *a, int hud);

#endif
