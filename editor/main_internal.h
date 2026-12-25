/* What the parts of the editor's main program (main.c and the main_*.c split from it) share. */
#ifndef TNFS_TRACK_EDITOR_MAIN_INTERNAL_H
#define TNFS_TRACK_EDITOR_MAIN_INTERNAL_H

#include "app.h"

#include <SDL3/SDL.h>

enum {
    WINDOW_MIN_W = 640, WINDOW_MIN_H = 400, WINDOW_MAX_W = 3840, WINDOW_MAX_H = 2160   /* --window's range */
};

typedef struct {
    const char *dir, *game, *user, *shot;
    const char *psd_root;     /* --psd-root DIR: the folder of our PSDs, one folder a car (Convert PSD) */
    const char *wheels;       /* --wheels still|slow|fast: the Model window's Wheels before the first frame (a headless picture shows Slow's first frame) */
    int frames, save, build, install, select;   /* select: a control point to select before the first frame, -1 for none */
    int test_drive;           /* --test-drive: Test drive as the Drive window runs it, until the game's log says whether it took the track; then the game is stopped */
    const char *set[8];      /* --set key=value, a car's field set before the first frame (a headless picture of a problem, a save of a change) */
    int set_count;
    const char *own_picture[2]; /* --own-dash FILE.png, --own-wheel FILE.png: the open car's own dashboard pictures */
    const char *wide_dash;      /* --wide-dash FILE.png: the open car's wide dashboard picture, as Choose picture... applies it */
    const char *add_photo[8];   /* --add-photo FILE.png (up to 8): a showcase photo added to the open car before the first frame, as Add photo... does */
    int add_photo_count;
    const char *sound_wav[APP_SOUNDS];   /* --engine-wav, --engine-off-wav, --shift-wav FILE.wav: the car's own sounds, as Choose... does */
    const char *light_pick;  /* --light TRACK:TIME:NODE (CY1:N:70): the Track light window's first track, time of day (A, B, C or N) and photo node, for a headless picture or flow */
    const char *light_compare;   /* --compare off|before|four: what the Track light window shows beside the photo (part D) */
    int light_hud;           /* --light-hud 0|1: the Track light photo with (1) or without (0) the game's HUD, -1 for none given */
    int light_view;          /* --light-view 0..5: the Track light window's photo camera (light_photo_view_name), -1 for none given */
    const char *art_dir;     /* --art-dir DIR: our track mask PSDs (<TRACK>/<name>.psd) that Add original tracks copies */
    const char *light_dir;   /* --light-dir DIR: the folder whose track_light/ the Track light window tunes (default: the source tree's data/) */
    const char *pick;        /* --pick FOLDER: the car chosen in the Export window before the first frame */
    const char *workspace;   /* --workspace DIR: the workspace folder (cars/ and tracks/ in it) for this run, kept like one chosen in the menu */
    const char *export_car, *export_into, *cd, *port_data;   /* --export-car STEM --into DIR, --cd DIR, --port-data DIR: a kit of one of the game's cars made with no window */
    int convert_psd;          /* --convert-psd: Convert PSD before the first frame, waited for (a headless run); its exit status says how it ended */
    int photo_view;           /* --photo-view (with --race-photo): the photo's large window open for the --shot */
    int race_photo, night;    /* --race-photo: take the race photo before the first frame (a headless run waits for it); --night: the Night preset */
    const char *track, *race_png;   /* --track STEM, --race-png FILE: the track and where the photo is also written */
    const char *race_off;   /* --race-off reflections,car_colours,soft_shadow,texture_filter: the Race look's switches off, for a headless photo */
    int race_scale;         /* --race-scale 1|2: its render scale (0: the default) */
    int race_weather;       /* --race-weather clear|fog|rain|storm: the look's weather, + 1 (0: not given) */
    int race_cockpit;       /* --race-view cockpit: a photo from the dash (follow, the default, is 0) */
    int gauge_light;        /* --gauge-light 0..5 (a cockpit photo's night dash), 0 for none given; stored as the value + 1 */
    const char *card_backdrop;   /* --card-backdrop FILE: the card photo's backdrop is that PNG */
    int big;                 /* --big: the Model window floating large (Enlarge) */
    int render_scale;        /* --render-scale N: the Model window's render scale, 1..3 (0: the player's option) */
    const char *orbit;       /* --orbit YAW,PITCH[,DIST]: the Model window's camera, in degrees (a headless picture of a view) */
    const char *model_shot;  /* --model-shot OUT.png: the Model's picture as drawn (its buffer, not the screen's copy), written at the end of a headless run */
    const char *soft;        /* --soft on|off: the Model window's soft shine edges (the player's shine_soft by default) */
    const char *shine;       /* --shine on|off: the Model window's body shine (on by default) */
    const char *mask;        /* --mask NAME: the mask (topv, frnt_lo) opened in the mask view before the first frame */
    const char *view, *lights, *night_tint, *preview_tex;   int night_light;   /* --view day|night, --lights head,side,brake,reverse,police, --night-light PERCENT, --night-tint R,G,B (0..1): the Preview's Day / Night and its lamps, for a headless picture */
    int changes;             /* --changes: the project's masks compared with the game's, the list printed (what Copy the changed list copies) */
    int preview_paint;       /* --paint N: the card's N-th paint (from 1) shown in Preview, for a headless picture; 0 the car as its file has it */
    int edit;                /* a point added before the first frame: unsaved changes, for a headless picture of the confirmation */
    const char *steps;       /* --steps ...: a user's edits played through the window in order (steps.h), for a flow test */
    AppAction ask;           /* an action asked for before the first frame (quit, new, open) */
    int reset_layout;        /* --reset-layout: Window > Reset layout before the first frame (a headless check that it gives the first-run dock back) */
    int window_w, window_h;  /* --window WxH: the window's size (a headless picture of a layout at another size); 0 x 0 for the default: WINDOW_W x WINDOW_H
                              * headless, what the display leaves on a normal run (window_fit) */
} Options;

/* main_args.c: the command line; 0 when it is not understood (the usage is printed) */
int editor_parse_args(int argc, char **argv, Options *o);
/* --race-off's comma list onto a look: 0 when a word is not a switch, or the list is too long to read whole */
int editor_race_off_apply(const char *list, RaceLook *look);

/* main_game.c */
const char *editor_documents_dir(void);
int editor_default_game(char *out, size_t cap, char *tried, size_t tried_cap, char *memo, size_t memo_cap);
int editor_path_has_dir(const char *dir, const char *sub);

/* main_dialog.c: the native dialogs (asynchronous: the main loop takes the answer with editor_take_dialog) and Show in Finder */
void editor_dialog_start(SDL_Window *win, App *a, AppAction kind);
void editor_file_dialog_start(SDL_Window *win, const App *a, const char *from, AppAction kind);
void editor_import_dialog_start(SDL_Window *win, const char *from, AppAction kind);
void editor_take_dialog(App *a);
void editor_reveal(App *a);

#endif
