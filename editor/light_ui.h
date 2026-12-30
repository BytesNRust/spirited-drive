/* The Track light mode's state inside the App (dep98 step 2, part C): the open light file (light_session.h), the track, time of day and node of the photo, and the
 * photo job (light_photo.h). The functions that work on it are app_light_* (app.h, app_light.c). */
#ifndef TNFS_EDITOR_LIGHT_UI_H
#define TNFS_EDITOR_LIGHT_UI_H

#include "kit_reshape.h"
#include "light_compare.h"
#include "light_drive.h"
#include "light_photo.h"
#include "light_pools.h"
#include "light_track_session.h"
#include "light_track_copy.h"

enum {
    LIGHT_UI_TRACKS = 16,        /* the combo's entries: the 15 CD tracks that have light files and TR5, whose light is made in code */
    LIGHT_UI_TIMES = 4,          /* dawn, day, dusk, night */
    LIGHT_UI_MSG = 320
};
#define LIGHT_UI_SETTLE 0.5   /* seconds from the last change to the photo that follows it */
#define LIGHT_UI_DRIVE_WRITE 0.1   /* seconds between two writes of the working copy into a running drive's folder */

/* the track combo's entries, in the game's order: "AL1".."TR7"; NULL past LIGHT_UI_TRACKS. TR5 opens with nothing to edit. */
const char *light_ui_track(int index);
/* a time's letter 'A'..'N' and its name "Dawn".."Night" for index 0..3 */
char light_ui_time_letter(int time);
const char *light_ui_time_name(int time);

typedef struct {
    int open;                    /* the mode's session is on (kind APP_KIND_LIGHT) */
    LightTrackSession session;   /* the working copy of the track's one light file (all four times); session.has_file 0 for a track with none */
    int track;                   /* light_ui_track's index */
    int time;                    /* 0..3 */
    int node;                    /* the photo's node, within the road of the file */
    KitNumbering road;           /* a whole track's stage: its cuts, repeats and redrawn stretches, which number the game's road otherwise (game_node) */
    int hud;                     /* 1: the game's HUD stays in the photo (light_photo_hud_pref) */
    int view;                    /* the photo's camera, 0..LIGHT_VIEWS-1 (light_photo.h): kept as light_photo_view_pref */
    unsigned edit_serial;        /* counts every change of what the photo shows: an edit, a Revert, a track or time or node */
    unsigned photo_serial;       /* the edit_serial the last photo was started for */
    double now;                  /* the clock of the last app_light_poll (seconds): a change is stamped with it */
    double edit_at;              /* the clock of the last change: a photo follows when the clock is LIGHT_UI_SETTLE past it */
    LightPhotoJob photo;         /* the photo's job, running or last run */
    LightPhotoJob ab;            /* "A/B with the original" (app_ab.c): the working light's photo, then the game's own */
    LightDriveJob drive;         /* the test drive's job (light_drive.h): the game in a window of its own, running or last run */
    int engine, engine_read;     /* the light engine switch: 1 old, 2 new, 0 not shown (no light_engine= in the player's port.cfg, read at the first open) */
    int weather;                 /* the test drive's weather, 0..LIGHT_DRIVE_WEATHERS-1: kept as light_drive_weather_pref */
    unsigned drive_serial;       /* the edit_serial the running drive's copy was written for */
    double drive_wrote;          /* the clock of that write: a slider dragged for a second is ten writes, not sixty */
    char error[LIGHT_UI_MSG];    /* why the last Save, select or photo was refused, until the next try; "" for none */
    LightTrackCopyPlan copy_plan; /* Copy to...: a plan with a clash, waiting in the window for Replace / Skip / Cancel (copy_pending) */
    int copy_pending;
    unsigned file_edits;         /* counts the edits of the file (app_light_touch): a copied line stays marked until the next one */
    unsigned copy_mark_edits;    /* the file_edits the mark is for; the mark is the lines of copy_mark_kind at the times of copy_mark_times with the key copy_mark_key (the line's from, to, strip mask / node) */
    int copy_mark_kind;
    unsigned copy_mark_times, copy_mark_key[3];
    char copy_note[72];          /* the line beside Save: what the last Copy to... did ("Copied to Dusk", ...) and, for its (?), copy_detail hour by hour */
    char copy_detail[320];
    unsigned tunnel_mark;        /* the Tunnels row marked: the node + 1 a click on the light band found in a tunnel (0 none) */
    int tunnel_goto;             /* that click has yet to open the Tunnels tab and bring the row into view */
    int tunnel_show;             /* the Tunnels table's value: 0 Light %, 1 Lamps %, 2 Reach, 3 Colour, 4 Walls % (kept while Studio runs) */
    int rows_next;               /* the Rows grid: how many nodes "Copy to the next" writes (0 = the default, until it is shown) */
    int rows_at;                 /* the Rows list: the photo's node + 1 it has put in view (0 = not shown yet: it is brought to the middle) */
    unsigned gesture;            /* the widget making the change at hand (ImGui's active one), 0 for a one-off: app_light_touch keeps its changes as one Undo */
    int resort;                  /* a line of the lists was edited: they are put in order when no field is being edited (light_track_sort), not while it is typed in */
    LightCompare compare;        /* part D: the Before picture or the four times of day beside the photo (light_compare.h) */
    unsigned own_tried;          /* an own track's light that did not open: the road's node count + 1 then (1 for a whole track's), so it is not read again every frame */
    int stage, stages;           /* a whole track's: the stage whose light.txt is open (0 for stage 1) and how many there are, read when it is opened */
    LightPools pools;            /* where the road has lamp textures: read with the session and when the masks change (app_light_pools) */
} LightUi;

#endif
