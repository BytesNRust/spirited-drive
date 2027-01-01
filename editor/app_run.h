/* What of the editor's App runs the game: the A/B pair, Test in race and Race photo, Test drive and the Drive dialog, and the Live view. Included by app.h,
 * after App. */
#ifndef TNFS_TRACK_EDITOR_APP_RUN_H
#define TNFS_TRACK_EDITOR_APP_RUN_H

/* app_ab.c: "A/B with the original" */
/* starts the pair (Stop on the race ends it): 1, or 0 with the status saying why, as app_race(a, 1) */
int app_ab_start(App *a);
/* The same pair of a whole track: its photo at the Card step's picked node, then the CD stage's it looks like. 0 with why in the status. */
int app_track_ab_start(App *a);
/* a retouched light: the working light at the window's node, time and camera, then the game's own there (app_ab.c) */
int app_retouch_ab_start(App *a);
/* a photo of the pair is being taken or due */
int app_ab_busy(const App *a);
/* app_race_poll's: the race job ended */
void app_ab_finished(App *a);
void app_ab_flip(App *a);
/* closes the window and drops the photos (app_free calls it too) */
void app_ab_close(App *a);

/* Test in race (the game in its window, on a scratch player folder, with this project's masks) and Race photo (the same headless, one picture in a->race.photo): for
 * the open car when it is one of the game's (car_race_original_of). Refused, with the status saying why, when no car is open, it is not an original, the game is not
 * there or a race goes. app_race_poll (every frame) takes the output and the picture; 1 while a job runs. While one runs nothing else is opened (app_ask). */
int app_race(App *a, int photo);
/* the open car's runs: `look` the Race window's with the Preview's colour; returns the folder its masks are taken from (a kit's root, else the piece) */
const char *app_race_look(const App *a, const ExportCar *car, RaceLook *look);
int app_race_poll(App *a);
void app_race_stop(App *a);
int app_race_busy(const App *a);

/* Test drive of the open track (the Drive window): refused, with the status saying why (the Problems' text for a road the game does not race, no game), else the
 * piece is built (app_build) and the game runs on it in its window as a time trial, from a scratch player folder it is installed into, never a->user, with the
 * car a->drive_pick and the look a->race_look. The job is a->race: app_race_poll, app_race_stop and app_race_busy run it as Test in race's. 1 when it started. */
int app_test_drive(App *a);
/* The Drive dialog (Studio M3): the one entry the top bar calls. Opens it on the open project's last choice (<project>/studio/drive.ini); 1 when it is up, 0 with the status saying why. */
int app_drive_open(App *a);
/* Test drive of a->drive: the workspace's own track and/or car with the game's, through car_race_start_pieces (the open project is built first when it is the track; a car is the zip
 * of its last build). 1 when it started, 0 with the status saying why. */
int app_drive_start(App *a);
/* The Live view (live_view.h) of the open track: the project built and the session started (0 with the status saying why); polled every frame with the trace as it is (1 while
 * something is on its way, so the window goes on drawing); ended when stopped or the project is closed. No file is written while it runs. */
int app_live_start(App *a);
int app_live_rows_due(const App *a);   /* 1 while a Retouch's view has not yet given the rows of the light and time it shows */
int app_live_retouch(const App *a);   /* a track Retouch: the Live view draws the original track, lit with the light being edited */
/* a Retouch's Live view starts by itself the first time its Light step is shown; Stop is respected */
void app_live_auto(App *a);
int app_live_poll(App *a, double now);
void app_live_stop(App *a);
/* a texture, mask or sky of the track changed: a running view starts again by itself, once for changes that follow each other */
void app_live_art_changed(App *a);
/* a click at the game's pixel (x, y): the node drawn there is selected when the game answers */
void app_live_pick(App *a, int x, int y);
/* the mouse on the picture: a drag of (dx, dy) pixels turns the camera around the selected point or moves it, the wheel brings it closer, app_live_lift raises it by a drag of dy pixels (down is up); app_live_follow goes back behind the point */
void app_live_turn(App *a, double dx, double dy);
void app_live_pan(App *a, double dx, double dy);
void app_live_lift(App *a, double dy);
void app_live_zoom(App *a, double notches);
/* Shift and the wheel over the picture: `delta` wheel notches along the road's middle, a node a notch (parts of one add up), up forward. The camera goes back behind the node and the
 * car to the middle, straight. A circuit goes round, a stage stops at its ends. It moves what the slider moves. */
void app_live_rail(App *a, float delta);
void app_live_camera(App *a);        /* the next of the Live view's cameras, behind the selected point */
void app_live_conditions(App *a, const LiveConditions *c);   /* the time is shown at once; the rest starts the view again, at the same point */
void app_live_car(App *a, int car);  /* another car: the view starts again with it */
void app_live_follow(App *a);
/* The Card step's Drive from here: a time trial on the open whole track, the stage of the plan, from the picked stretch's first node (brought inside the race on a stage),
 * with the Drive dialog's car. 0 with the status saying why. */
int app_kit_drive_here(App *a);
/* The Node window's Drive from here: a time trial on the open from-scratch track as it is now, with the Drive window's car, from the node the window shows (kept
 * inside the raced part of a stage). 1 when the run started; 0 with the status saying why. */
int app_track_drive_here(App *a);
/* app_race_poll's hook: a Drive that ended well makes its project Tested (the hash of the zip it drove), one that failed forgets it */
void app_drive_finished(App *a);
/* 1 when the open project's last builds are the ones a Drive ended well on: the flag app_drive_refresh keeps, so it is free to ask every frame */
int app_drive_tested(const App *a);
/* works the flag out again (reads the zips and state.ini): when the dialog opens, a build ends, a drive ends */
void app_drive_refresh(App *a);
/* 1 when the last Drive was started from the open project */
int app_drive_run_here(const App *a);

#endif
