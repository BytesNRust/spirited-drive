/* The app's kit car: showcase photos, sounds, zip, catalogue, model import and masks. app.h includes this at its end. */
#ifndef TNFS_TRACK_EDITOR_APP_CAR_H
#define TNFS_TRACK_EDITOR_APP_CAR_H

#include "app.h"

/* The showcase photos (app_photos.c; the card's photos= line is CE_PHOTOS, so each is one undo step). Add copies the picture at `source` into the car's folder under a safe
 * name (size-checked: 100x60 to 1280x960) and names it last; 1, or 0 with the reason in a->status. Remove and Move (by -1 up, +1 down) change the list only. */
int app_add_photo(App *a, const char *source);
int app_photo_remove(App *a, int index);
/* app_engine.c (pieces 2, 3): the car's own sounds, engine.wav, engine_off.wav and shift.wav (`which`): where, whether it is there, a chosen WAV checked and copied
 * in (0: told in a->status), and removed (removing engine.wav removes engine_off.wav too) */
enum { APP_SOUND_ENGINE, APP_SOUND_ENGINE_OFF, APP_SOUND_SHIFT, APP_SOUNDS };
/* true when the file dialog main.c opens for `kind` asks for a WAV: the car's own sounds */
int app_act_picks_sound(AppAction kind);
void app_engine_path(const App *a, int which, char *out, size_t cap);
int app_engine_has(const App *a, int which);
int app_engine_add(App *a, const char *source, int which);
void app_engine_remove(App *a, int which);
int app_photo_move(App *a, int index, int by);
/* after a Save of the card: the files Studio made that the card does not name are removed */
void app_photos_swept(App *a);
/* 1 with the reason in `why` when the card lists a photo the car's folder has no file for (Save refuses: the piece would fail its check) */
int app_photos_missing(const App *a, char *why, size_t cap);
/* the folder the showcase pictures are in (car_project_photos_dir) */
void app_photos_dir(const App *a, char *out, size_t cap);
/* 1 when the car's folder has a file called `name` */
int app_photo_file_ok(const App *a, const char *name);
/* before a build: not while the game installs, and the light saved; 0 with why in the status */
int app_build_ready(App *a);
int app_build(App *a);
int app_track_zip(App *a);                        /* Deliver > Zip of a track: app_build, and the Library records the zip (Packed) */
/* a kit's build/piece made again in the build's thread, without the zip (app_car_build_poll tells its end) */
int app_build_files(App *a);
/* Deliver > Zip of a kit car (app_zip.c): the files are built, then the table of where each comes from is up (APP_ZIP_ASKING) until it is written or closed */
int app_zip_ask(App *a);
/* Deliver > Catalogue (app_catalogue.c). shown: it is offered; ask: the window, filled from the card (refused with unsaved changes); send: the card written, the zip made
 * and a->open_url set; poll: each frame, goes on once a kit car's zip is written. 0 with the reason in the status. */
int app_catalogue_shown(void);
int app_catalogue_ask(App *a);
int app_catalogue_send(App *a);
void app_catalogue_poll(App *a);
void app_zip_files_built(App *a);
int app_zip_write(App *a);   /* refused while a file of the table is not on the CD */
/* The dialog's Write zip: the same, the zip made off the window's thread (app_job.h); 0 when refused. app_zip_poll every frame finishes it: 1 while it is being made */
int app_zip_write_start(App *a);
int app_zip_poll(App *a);
enum { APP_BUILD_FAILED, APP_BUILT, APP_BUILD_STARTED };
/* app_build (app_car.h) for what goes on with its zip: a whole or imported track builds in a thread (APP_BUILD_STARTED; app_zip_busy meanwhile) and app_build_poll runs `again`
 * when it has ended well, where the same call answers APP_BUILT; anything else is built here */
int app_build_async(App *a, void (*again)(App *a));
/* every frame: 1 while such a build runs */
int app_build_poll(App *a);
/* a headless run: waited for, `again` run too; 0 when the build was refused */
int app_build_wait(App *a);
void app_zip_close(App *a);
int app_zip_busy(const App *a);   /* 1 while the zip's thread reads or writes the project: nothing else may change or build it */
/* Changes > Compare of a kit car, a whole track or an import (app_zip.c): built as Deliver > Zip builds it, then the table's files that are not the CD's unchanged are kept in App::compare. No window, no zip. */
int app_zip_compare(App *a);
void app_compare_clear(App *a);
/* Install starts the game's installer and returns (1 when it started): app_install_poll (every frame) says its end in the status, "installed into ..." or
 * "install failed: ..."; 1 while it runs. One at a time; no test drive and nothing opened while it runs. */
int app_install(App *a);
int app_install_poll(App *a);
/* A kit with no car file is built when it is opened (a thread: Preview says "building..." and the window stays alive). Every frame: 1 while the build runs; when it
 * ends the status says so, and the car is read again (its textures, its masks, its file). A headless run waits for it. */
int app_car_build_poll(App *a);
/* Check: the kit's report (what is wrong before a build: the model, its wheels, its masks) in the build's thread; app_car_build_poll says its end, and a->car_build.list holds
 * the findings when a->car_build.checked. 1 when it started */
int app_check(App *a);
int app_car_building(const App *a);
/* a kit being built as it opens has no car file yet: what the views say in its place; NULL when there is a car to show */
const char *app_car_wait(const App *a);
/* Import a model (car_model_import.h) from a->import_* into the open kit, in the build's thread, then the check and the build; app_car_build_poll says its end. 1 when
 * it started. Undo takes it back (app_model_import_undo), and builds again */
int app_model_import(App *a);
int app_model_import_undo(App *a);
/* «Add texture…» (resize 0) or «Resize…» (1) from a->tex_*, in the build's thread like Import a model, and taken back the same way. 1 when it started */
int app_model_texture(App *a, int resize);
/* Wheels... on the open kit (car_model_import.h car_model_wheels), with a->wheel_png and a->wheel_percent */
int app_model_wheels(App *a);
/* 1 when the open car is a kit in the current layout: the shape Build and Install are for (build_car: the build in a thread, then Install takes build/<id>.zip) */
int app_car_is_kit(const App *a);
/* the open car is one of the game's own (a kit of an original): Build and Install are off for it (the game has its package; look at it, retouch its masks, take a photo) */
int app_car_is_original(const App *a);
int app_install_busy(const App *a);
/* Convert PSD (dep98): app_psd_setup finds the PSD folder (`root`, else TNFS_PSD_ROOT, else
 * ~/workspace/bytes-n-rust/art/tnfs-masks). app_psd_psd_dir gives this car's PSD folder (names match without case; 0 when there is none). app_psd_start converts
 * the PSDs (the C reader, in a thread) into a scratch folder and copies the PNGs into the project only when all were made.
 * app_psd_poll (every frame) tells the result in the status and reads the car's lists again (the open mask is closed: it was just remade). 1 while it runs. */
void app_psd_setup(App *a, const char *base, const char *root);
int app_psd_psd_dir(const App *a, char *out, size_t cap);   /* kept for a second (the panels ask every frame) */
void app_psd_forget_dir(void);
int app_psd_start(App *a);
/* The PNGs the masks have that were edited by hand since Studio made them (the manifest's hash is not theirs): how many, and their names ("frnt_mask.png, dash_mask.png"). Convert PSD keeps them. */
int app_psd_edited(const App *a, char *names, size_t cap);
/* Regenerate from PSD: Convert PSD that replaces the PNGs edited by hand too; 1 when it started */
int app_psd_regenerate(App *a);
/* where this car's masks, dash masks and manifest are (car_project.h): a kit's art-generated, else the piece's folders */
void app_psd_dirs(const App *a, char *masks, char *dash, char *manifest, size_t cap);
/* Convert PSD by itself (the stale refresh calls it with what it found): when some PSD is newer than its mask or has none, it starts, once for each state: a state it
 * already tried (a conversion that failed, or left a PSD with no mask) is not tried again until a PSD is saved again, or another is stale, or Convert PSD is pressed.
 * 1 when it started. */
int app_psd_auto(App *a, const StaleReport *r);
int app_psd_poll(App *a);
int app_psd_busy(const App *a);
void app_psd_stop(App *a);
/* the car's lists (project, textures, masks) and its card read again, as after Convert PSD */
void app_car_reread(App *a);
void app_install_stop(App *a);   /* asks the installer to end (a hung one): app_install_poll says "install failed: the install was stopped" */

#endif
