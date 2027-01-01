/* What of the editor's App looks after the open car's files: the Masks window (its list, the dash's mask, the masks folder) and the look at the masks, the card
 * and the car file when another program changes them. Included by app.h, after App. */
#ifndef TNFS_TRACK_EDITOR_APP_CAR_FILES_H
#define TNFS_TRACK_EDITOR_APP_CAR_FILES_H

/* The Masks window (masks are painted elsewhere; Studio shows them). app_mask_scan lists the textures of the open car's file and which have a mask in car_masks/<folder>/ (done when a car opens and after Convert PSD);
 * app_mask_open shows texture `index`'s mask over its texture, app_mask_close lets it go. app_mask_open_by_name takes "topv" or "frnt_lo" (the mask file's name without _mask.png). Each sets the status and mask.error when it refuses. */
void app_mask_scan(App *a);
int app_mask_open(App *a, int index);
int app_mask_open_by_name(App *a, const char *name);
void app_mask_close(App *a);
/* How texture `index`'s mask stands, for the Masks window's list: "in sync", "PSD newer" or "PSD found, no mask yet" when the car has PSDs to compare with
 * (a->stale, a->stale_ok), else "in sync" for a car kit's texture with its PSD, "PNG only" (the PNG is the source) or "no mask". Never NULL. */
const char *app_mask_state(const App *a, int index);
/* the state of the dash's mask against its dash.psd, as app_mask_state words it; NULL when the car has no dash.psd to show (the Masks window's read-only row) */
/* The dash's mask of any car (dash_psd.h): missing is 1 while this car kit has no art-source/masks/dash.psd; create writes it from the car's cockpit (its own or its
 * donor's), 0 with the status line saying why. */
int app_dash_psd_missing(const App *a);
int app_dash_psd_create(App *a);
const char *app_mask_dash_state(const App *a);
/* «Reveal masks folder»: asks the window to show the folder the masks are edited in (car_project_edit_dir: a kit's art-source/masks, not the generated PNGs); 0, with the status saying why, when it is not there */
int app_reveal_masks(App *a);
/* Masks changed on disk by another program (W4). app_mask_watch looks at the car's mask files when `now` (seconds, any clock that only grows) is a
 * second or more after its last look: a changed, new or removed file moves mask.generation (the Preview and the Model read the masks again) and
 * has_mask; the open mask is read again (closed when its file went). 1 when something changed. */
MaskStamp app_file_stamp(const char *path);   /* a file's time and size now; zeros when there is none */
int app_mask_watch(App *a, double now);
void app_mask_look_free(App *a);   /* waits for a look still going on (app_free) */
/* The same for the card and the car's files (W4, app_card_watch.c). mod.ini changed by another program: read again when the card has no unsaved
 * edits; else the edits stay, cdisk.card_changed says «Changed on disk», Save refuses until app_card_reload (the file's card over the edits) or
 * app_card_keep_mine (the next Save writes the edits over the file). The car file or a texture of modelo/c1 or c3 changed: the lists are read again; the car file
 * also moves cdisk.serial and mask.generation (Model, Preview), and the open mask is opened again.
 * 1 when something changed. app_card_arm records the files as they are now (a car opened or read again). */
int app_card_watch(App *a, double now);
int app_card_reload(App *a);
void app_card_keep_mine(App *a);
void app_card_arm(App *a);
int app_card_save_ok(App *a);   /* 0, with the status, when mod.ini changed on disk under the card's edits */

#endif
