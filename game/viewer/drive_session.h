/* The race --drive runs, as track_viewer.c starts and ends it: the state and calls it shares with drive_draw.c (the
 * frame), drive_wide.c (the wide screen), drive_bumper_draw.c (the bumper view) and drive_run.c (the loop, the window
 * and the screenshots). */
#ifndef TNFS_DRIVE_SESSION_H
#define TNFS_DRIVE_SESSION_H

#include "viewer/track_load.h"
#include "viewer/track_viewer.h"
#include "game/race/frame_draw.h"
#include "game/sys/port_settings.h"
#include "viewer/drive_bumper.h"
#include "viewer/drive_keys.h"
#include "viewer/drive_menu.h"
#include "viewer/drive_pause.h"
#include "viewer/drive_palette.h"
#include "viewer/drive_skin.h"
#include "viewer/ported_view.h"


/* The drive's cars: each slot's CFM (drawn) and PDN (its body). */
typedef struct {
    uint8_t *file[RACE_CARS];   /* each slot's CFM as read: the loader works in it */
    CarLoad load[RACE_CARS];    /* 00457d40's results */
    int loaded[RACE_CARS];
    int dressed[RACE_CARS];   /* port (police_car): the police car here wears an added car, whose wheels turn */
    RacePalette tint;           /* the tint the loader applies (0050b774): neutral */
    uint8_t *carpal;            /* CARFAMS/CARPAL.FSH */
    CarPdn pdns[RACE_CARS];
    const char *data_root;
    int ended;
    int ticked;                 /* a tick since the last frame drawn */
    int livery[RACE_CARS];      /* port: 1 when the slot wears the console version alternate livery, 0 the exe's */
    int model[RACE_CARS];       /* port: the slot's race model (car_model_names), for its catalogue paint */
    uint8_t paint[RACE_CARS][3]; /* port: the slot's catalogue paint (car_paint.h), valid where paint_on */
    int paint_on[RACE_CARS];
    DriveSkinLook skin[RACE_CARS]; /* port (dep59 step 3): an added car's skin and the masks its paint follows ("" none: an original's) */
    int fixed_black[RACE_CARS]; /* port: the car's masks' fixed black texels (car_mask.h) are repainted with its catalogue black; set with the car colours (the mode's file extra_liveries) */
    uint8_t dash_rgb[3];        /* port: the player's console livery's main colour, for the dash art's body (drive_livery_dash), valid where dash_rgb_on */
    int dash_rgb_on;
    char psx_dir[PSX_DIR_MAX];  /* port: port.cfg's psx_dir for this race, "" none */
    /* port: what the rivals' colours are drawn from, kept for drive_load: a rival's car is known only when its file is (race_models.c decides it; the field's entries do not say) */
    struct { int on; uint32_t seed, traffic_seed; int player_slot, player_car, player_paint, racers;
             int shared, humans, host_car, host_paint; uint8_t paint[8]; } colours;   /* port (online): shared: the host's paint list rules (session_rules.h), the humans' slots and the rivals' exclusion by the host's car */
    /* port (traffic colours): a repainted traffic slot's file as read, its size and the comeback it is painted for; NULL for a slot never repainted */
    struct { uint8_t *file; size_t size; int comeback; char stem[16]; } traffic[RACE_CARS];
    char police_choice[33];   /* port (police_car): the mode's, "" in a replay or a link game */
    char police_track[132];   /* port (police_car): the track's cars, Restomod only and not in a replay or a link game */
    uint32_t police_seed;     /* the race's seed for "random" (police_look.h) */
} DriveCars;

/* port: the wide screen (port.cfg's format; TNFS_SCREEN=4:3 / 16:9 / 21:9 overrides it for the checks). The race
 * draws its 2D as ever into the 640 x 480 frame, where the 3D view is left LAYER_KEY; the 3D view alone is drawn
 * at the screen's width into `pixels`, and layer_compose puts the frame over it (layer_compose.h). */
typedef struct {
    int width;                          /* 640: none of this */
    uint8_t *pixels;                    /* width x 480 (x scale each way) */
    ViewLayout rows[VIEW_LAYOUTS];      /* 004b7080's high rows at the width (screen_layouts) */
    int fov_adjust;
    int ready;                          /* the frame composed since the last present */
    int scale;                          /* port (render scale): 1, 2 or 3; `pixels` is width * scale x 480 * scale */
    uint8_t *layer;                     /* with scale > 1: the 2D over the 3D, width x 480, LAYER_KEY where the 3D shows */
} DriveWide;

enum { HIGH_SCREEN = 1 };  /* 00512018 for 640 x 480 */

/* The race's words; the ones the other files read are defined where the comment above each says. */
extern RaceSim drive_sim;
extern DriveInput drive_input;
extern TrackViewerLink drive_link;
extern int drive_link_on;
extern DriveKeys drive_keys;
extern DriveReplay drive_replay;
extern DrivePause drive_pause;
extern DriveMenu drive_menu;
extern DriveCars drive_cars;
extern DriveHud drive_hud;
extern DriveBumper drive_bumper;
extern DriveMirror bumper_mirror;
extern TrackViewerMenus drive_menus;
extern int drive_menus_on;
extern TrackViewerResults drive_results;
extern DriveCount drive_count;   /* port (usage statistics v2): the race's frames and camera, counted by the window's draw */
extern int32_t link_wait_ticks;
extern RaceViews drive_views;
extern FrameDraw drive_frame;
extern DriveWide drive_wide;

/* track_viewer.c: the race's end (once): 0045af80 on the race, the results kept for the menus and printed. */
void drive_end(void);

/* drive_wide_pointer.c: on a wide screen the pointer of the replay's controls, `shape` with its place on the 640 picture
 * (x may be on the sides: negative, or 640 and over), kept until drive_wide_pointer_draw has put it on this frame */
void drive_wide_pointer(const uint8_t *shape, int x, int y);
/* the pointer's pixels in `classes` (the 2D layer's size, drive_wide.width x 480) made the HUD's: no time of day tints it */
void drive_wide_pointer_class(uint8_t *classes);
/* on the finished frame (drive_wide.pixels, at the render scale), over everything; the pointer kept is let go */
void drive_wide_pointer_draw(void);

/* drive_wide.c */
ScreenFormat drive_screen_format(void);
/* port (render scale): the wide path runs when the screen is wider than 640 or the 3D is drawn at more than 1x */
int drive_wide_active(void);
/* port (#417): where the last frame's map box is, in the layer's 640x480 coordinates (the screen's width) */
ScreenPoint drive_wide_map_at(void);
/* port (dev, env only): TNFS_NO_HUD=1 (drive_wide.c): outside the car the picture has no HUD, mirror or radar */
int drive_wide_no_hud(void);
/* port (live view): the same without the variable, for the rest of the run: `--live` shows the track, not a race's instruments. The whole frame is drawn, and the render
 * scale comes down until the frame fits most_w x most_h. Before drive_wide_size */
void drive_wide_picture_only(int most_w, int most_h);
/* port (live view): the race's light loaded again at `time` (LIGHT_TIME_*), for the next frame (track_viewer.c) */
void drive_relight(int time);
/* where the 2D layer is composed: `pixels` at scale 1, else `layer` (width x 480) */
uint8_t *drive_wide_canvas(void);
/* with scale > 1, the layer's pixels put over the 3D as scale x scale blocks (nearest); the end of a frame */
void drive_wide_finish(void);
int drive_output_height(void);
/* the platform could not give the larger framebuffer: the scale stays 1 from now on */
void drive_wide_scale_off(void);
/* port (render scale): the mirror drawn at the scale: its zoom (drive_mirror_zoom), 0 at scale 1 or when it stays on the dash */
int32_t drive_wide_mirror_zoom(const DriveMirror *m);
int32_t drive_wide_bumper_zoom(void);
/* the larger picture `m` made put over the screen at x, y (w x h of the 2D layer's pixels) by drive_wide_finish */
void drive_wide_hires_place(const DriveMirror *m, int x, int y, int w, int h);
/* port (render scale): a mirror on the dash (DriveMirror.on_dash) drawn at the scale over the dash it stands in; `x`, `y` is its box on the 640 frame (where 0044c060 put it) */
void drive_wide_dash_hires_place(const DriveMirror *m, int x, int y);
void drive_wide_size(int width);
const uint8_t *drive_output(const uint8_t *pixels, int *width);
void drive_wide_set_viewport(const RaceState *race);
PortedViewport drive_wide_viewport(const RaceState *race);
void drive_wide_key_box(const RaceState *race, uint8_t *surface);
void drive_wide_compose(const RaceState *race, const uint8_t *frame);
/* port (BYTES-815): without a wide frame the cockpit is drawn straight over the 640 view: its own art is what lies over the sun for the flare */
void drive_wide_sun_cover_plain(const RaceState *race);
/* port (wipers): the dash view's wiper blades (wiper.h) in the 3D buffer's pixels, up to WIPER_BLADES, how many: 0 unless wipers are on and the view is the dash (either path) */
struct WiperBlade;
int drive_wide_wiper_scene(const RaceState *race, struct WiperBlade *out);
/* port (wipers): the 640x480 path's frame (`screen`) with the dash art's blade pixels taken from the 3D (`view`), both 640x480; nothing on the wide path or without blades */
void drive_wide_wipers_reveal(uint8_t *screen, const uint8_t *view);
/* port (gauge_light): the track's palette (768 bytes), read for the brightness of the dials' pixels; call before drive_wide_compose */
void drive_wide_set_palette(const uint8_t *palette);
/* port (gauge_light = 5): the colours the dash on screen paints for its lit parts (dash_color.h), as the class LIGHT_CLASS_LIT_COLOUR + k means them: up to `max` of them into `rgb`, how many. 0 when
 * the key is not 5, the gauges are not lit, or the dash paints none. */
int drive_wide_lit_colours(uint8_t (*rgb)[3], int max);
void drive_wide_centre(const uint8_t *frame);
void drive_wide_map_grab(uint8_t *back);

/* drive_draw.c */
void drive_frame_setup(RaceState *race);
void render_drive(const Track *t, uint8_t *pixels);
PortedCamera chase_camera(const RaceChase *chase, uint32_t ring_nodes);
int32_t drive_draw_rand(void *ctx, int32_t n);

/* drive_bumper_draw.c: the bumper view's mirror's pass (0 without a picture) and, after the frame's composed, its
 * mirror and radar */
int drive_bumper_mirror_render(const DriveMirrorWorld *mirror, int32_t mirror_count);
void drive_bumper_draw(const RaceState *race, uint8_t *pixels, int mirror);

/* drive_run.c: the window's race, TNFS_RUN's headless one and the plain screenshot's */
int drive_window(const Track *t, uint8_t *pixels);
/* port (TNFS_FRAME_STATS=1): the setup's phase timing: begin where the race's setup starts, a phase after each part; a slow one is a log line */
void drive_setup_begin(void);
void drive_setup_phase(const char *name);
int drive_run_screenshot(const Track *t, uint8_t *pixels, uint32_t ticks, const char *screenshot);
/* the headless frames' width: TNFS_WIDE_WIDTH (dev) when set, else the screen format's */
int drive_headless_width(void);
int drive_screenshot(const Track *t, uint8_t *pixels, uint32_t ticks, const char *screenshot);
void drive_link_stand_in(int16_t player);
/* port: the frames' refresh rate, set again when the pause menu's Graphics screen closes (track_viewer.c) */
void drive_run_refresh_set(int32_t hz);

#endif
