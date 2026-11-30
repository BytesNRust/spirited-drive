/* The dash (dep98, dep117): the Masks window warns when a PSD is newer than the PNG made from it (psd_stale.h; Convert PSD starts by itself), and the Preview's
 * Dash view shows the car's cockpit as the game draws it with this project's dash masks: four photos, by day and at night (the gauges lit by gauge light 5,
 * the car's own colours), at 16:9 and at 21:9, taken one after another through the Race photo job (App.race). Wipers move in a Test drive, not in these. */
#ifndef TNFS_TRACK_EDITOR_APP_DASH_H
#define TNFS_TRACK_EDITOR_APP_DASH_H

#include "app.h"

/* the cell of App.dash.photo for a time of day and a shape */
static inline int app_dash_cell(int night, int wide) { return (night != 0) * 2 + (wide != 0); }
/* 1 when the photos can be taken now; else 0 with the reason in `why` (not a car you drive, a run in progress) */
int app_dash_possible(const App *a, char *why, size_t why_cap);
/* starts the four photos (the ones there are go); 1 when they started, 0 with the status saying why */
int app_dash_start(App *a);
/* ends the run: the photo in progress is stopped, the ones not yet taken are not */
void app_dash_stop(App *a);
/* every frame, after app_psd_poll: takes a finished photo and starts the next, keeps App.dash_stale and App.dash.stale up to date; 1 while the photos are taken */
int app_dash_poll(App *a);
/* the photos go (another project, the app's end) */
void app_dash_free(App *a);
/* "day-16:9 1708x960, day-21:9 failed: ..., stale" for --steps print-dash */
void app_dash_describe(const App *a, char *out, size_t cap);
/* the warning again now (after a conversion, an open) */
void app_dash_stale_refresh(App *a);

#endif
