/* The app's original cars and tracks: projects, tweaks and track masks. app.h includes this at its end. */
#ifndef TNFS_TRACK_EDITOR_APP_ORIGINAL_H
#define TNFS_TRACK_EDITOR_APP_ORIGINAL_H

#include "app.h"

/* Original tracks (dep103; app_original.c). app_set_game_data says where the game's data/ and the art folder are (either may be ""; an empty art folder is looked for beside the
 * source tree). app_original_add_all makes the sixteen CD tracks projects of the workspace (copies, nothing overwritten); 1, or 0 with the reason in status. app_open_original closes what is
 * open (the caller asked first) and opens the Track light window on that original track's folder: its own light files, the track fixed. app_original_copy_ask makes the preview
 * (publish_text) and puts the window up; app_original_copy copies the changed light files into data/. */
void app_set_game_data(App *a, const char *data_dir, const char *art_dir);
/* The game repo's data/ folder: where Copy to game repo writes (cars' mask PNGs, an original track's light files and mask PNGs). "" unless it was given, by --port-data (app_set_repo_arg) or by
 * the kept setting (app_repo_data_set, or "repo data<TAB><path>" in workspace.txt by hand): the copy action is hidden without it, there is no dialog and nothing on the hub. Never in a packaged app's bundle. */
const char *app_repo_data(const App *a);
/* Developer mode: the Settings checkbox, or a --port-data on the command line (the team's own scripts and a source-tree run). Hides the game repo's row in Settings and Deliver > Game repo while off. */
int app_developer(const App *a);
int app_developer_set(App *a, int on);   /* keeps it in the settings file; 1 when written (a headless run keeps no file: holds for the run) */
void app_set_repo_arg(App *a, const char *dir);
int app_repo_data_set(App *a, const char *dir_or_empty);   /* keeps it; 1 when written */
int app_original_add_all(App *a);
int app_original_count(const App *a);   /* how many of the sixteen are in the workspace */
int app_original_read(App *next, const App *a, const char *dir);   /* the folder into `next` (only `next` is written: it can run in a thread); 1, or 0 with next->status */
void app_original_take(App *a, App *next);                       /* `next` takes `a`'s place and is freed */
int app_open_original(App *a, const char *dir);
int app_original_can_copy(const App *a);
int app_original_copy_ask(App *a);
int app_original_copy(App *a);
/* Copy to game repo for one of the game's own cars (app_car_copy.c, editor only): the changed and new masks of its kit against data/car_masks/<folder>/ of the repo.
 * app_car_copy_can: the car is one of the game's, has masks and the repo's data/ is set; app_car_copy_ask lists them in publish_text and puts the window up (publish_car);
 * app_car_copy writes them. 1, or 0 with the reason in status. (app_original_copy_ask and app_original_copy do these for a car.) */
int app_car_copy_can(const App *a);
int app_car_copy_ask(App *a);
int app_car_copy(App *a);

/* Edit tweak, step 1 (app_tweak.c): the tweak folder of the open original car or track in <workspace>/tweaks/<id>/ (made again from the project when there), and Apply of a tweak folder to the game repo
 * (what Copy to game repo writes, from the folder). 1, or 0 with the reason in status. */
int app_tweak_make(App *a);
int app_tweak_apply(App *a, const char *id);   /* id: the folder name in <workspace>/tweaks/ ("wagon-tweak") */
/* Edit tweak, step 2: the list of the game's cars and tracks with their tweaks (the rows are made once per call, not per frame), Open of a row (makes the tweak, opens the car or the track),
 * and the panel's calls. app_tweak_base is the game's data/ a tweak is compared with: the repo's when set, else the game's own. */
const char *app_tweak_base(const App *a);
void app_tweak_list_refresh(App *a);
int app_tweak_open_row(App *a, int row);
/* the same from a click in the window: a first opening's copy of the original is made in a thread (app_create.h) */
int app_tweak_open_row_window(App *a, int row);
int app_tweak_open_car(App *a, int index);
int app_tweak_open_track(App *a, int index);
int app_tweak_active(const App *a);               /* what is open is one of the game's own cars or tracks: the Tweak panel is for it */
int app_tweak_refresh(App *a);                    /* the tweak made again from the project, its fingerprints kept, its status read: 1 when a->tweak_st is it */
int app_tweak_zip_start(App *a);                  /* the same off the window's thread (zip_ask APP_ZIP_PACKING, app_zip_poll ends it); 1 when started */
/* Check, Game repo..., its list's Apply and the Replace / Skip answer off the window's thread (zip_ask APP_ZIP_CHECKING or APP_ZIP_APPLYING, app_zip_poll ends it):
 * each does what the call without _start does; 1 when started */
void app_tweak_refresh_start(App *a);   /* the panel making it again, off the UI thread (APP_ZIP_REFRESHING while it runs) */
int app_tweak_check_start(App *a);
int app_tweak_apply_open_start(App *a);
int app_tweak_apply_confirmed_start(App *a);
int app_tweak_apply_answer_start(App *a, int replace);
int app_tweak_zip(App *a);                        /* Deliver > Zip of the tweak: app_tweak_pack, and the Library records the zip (Packed) */
int app_tweak_pack(App *a);                       /* the zip of what differs from the game, <tweak>/build/<id>.zip; the status says what went in or why not */
/* Test drive (not the In-game photo): the open original car with its tweak packed and installed into the scratch player folder, so the game takes it as a player's game would; any other run is app_race(a, 0) */
int app_race_drive(App *a);
/* the zip of the open original car's tweak for a photo through the game's installer (packed first when `pack`): 1 with the path in `zip`, 0 when no tweak of one of the game's cars is open (the photo then keeps the project's masks) */
int app_tweak_photo_zip(App *a, int pack, char *zip, size_t cap);
int app_tweak_check(App *a);                      /* the same, then the checks that need no game: tweak_report says */
int app_tweak_apply_open(App *a);                 /* Apply to game repo...: asks for the repo folder the first time, then the list of what it writes with Apply / Cancel (tweak_confirm_dialog) */
int app_tweak_apply_confirmed(App *a);            /* that list's Apply: with the repo's own changes it asks Replace / Skip / Cancel; else writes. 1 when it applied */
int app_tweak_apply_answer(App *a, int replace);  /* the answer to that question: Replace (1) or Skip (0) */
/* The Masks panel of an original track (app_track_masks.c, editor only). app_track_masks_load scans the folder and makes the PNGs of the PSDs that need them (NEW and STALE), once
 * per open; app_track_masks_refresh scans again. app_track_mask_select puts row `i`'s picture in tmask_rgba; app_track_mask_regenerate makes the selected one's PNG from its PSD
 * again (one painted in the PNG is carried into the PSD instead). 1, or 0 with the reason in tmask_note. */
/* The migration check: for every original track of the workspace the PNGs are made from the PSDs (what a track does when it opens), then each is compared, as marks, with data/track_masks.
 * `out` gets one line: "originals: 16 tracks, 107 masks: 107 equal, 0 differ, 0 new in the workspace; acceptance: 0 differences outside art-source/masks" (each track made by hand through the same code path and compared: only the mask folders may differ). 1 when none differs. */
int app_original_check_all(App *a, char *out, size_t cap);
int app_track_masks_load(App *a);
/* app_track_masks_load makes the PNGs in a thread (tmasks_making meanwhile): load_now waits for them (a step or a command that uses them at once), wait waits
 * for what is running, making_poll takes what was made once it has ended (every frame) */
int app_track_masks_load_now(App *a);
void app_track_masks_wait(App *a);
void app_track_masks_making_poll(App *a);
/* How many times the masks code has read the track's game file (the texture set: opened once and kept, again on Re-scan) and the mask PNGs a click shows: a click on a row reads at most
 * its one PNG and none of the game file (the test counts it).*/
int app_track_masks_reads(void);
int app_track_masks_fam_opens(void);
/* the track's textures, the set the masks panel keeps (opened again for another track or art); NULL when the game's files are not there. Never closed by the caller. */
const TrackTexSet *app_track_textures(const App *a, const char *stem);
int app_track_masks_refresh(App *a);
/* The Masks window's buttons. reveal: asks the window to show the PSD folder (art-source/masks) in the Finder; 1, or 0 with the reason in tmask_note
 * when the folder is not there. update: makes the PNGs of the PSDs newer than them (the ones the poll would make), and carries the painted ones into theirs; 1, or 0 with the reason in tmask_note.
 * rescan: scans the folder again (also the light photos) after an editor wrote a file. changes_text: the changes against the game repo
 * as the dialog's lines; 0 when the repo's data/ is not set. */
int app_track_masks_reveal(App *a);
int app_track_masks_update(App *a);
int app_track_masks_rescan(App *a);
void app_track_masks_stage(App *a, int stage);   /* a whole track's: shows stage `stage` (0 for stage 1), scanned at the next frame */
int app_track_masks_changes_text(const App *a, char *out, size_t cap);
/* Once a second, with the window's clock: a PSD saved again makes the PNGs again, the rows refresh and the photos are taken again with the new masks. 1 when it did. */
int app_track_masks_poll(App *a);
int app_track_mask_select(App *a, int i);
int app_track_mask_regenerate(App *a);
/* Create PSD on the selected texture, which has no PSD: its layered PSD (the texture locked, an empty mask layer over it) is written in art-source/masks, in C, never over a PSD that is there.
 * 1 when made, 0 with the words in tmask_note */
int app_track_mask_create_psd(App *a);

#endif
