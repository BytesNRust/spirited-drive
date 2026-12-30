/* The editor's state and what it does to a project: the trace is edited in place, the road (nodes and limits) is recomputed from it when it
 * changes, and save / build / install run on the project folder. The window (main.c) and the drawing (draw.c) only read and call these. */
#ifndef TNFS_TRACK_EDITOR_APP_H
#define TNFS_TRACK_EDITOR_APP_H

#include "car_handling.h"
#include "app_create.h"
#include "app_job.h"
#include "car_build_job.h"
#include "car_edit.h"
#include "catalogue/catalogue_index.h"
#include "catalogue_submit.h"
#include "mask_edit.h"
#include "mask_tex.h"
#include "provenance.h"
#include "psd_stale.h"
#include "original_track.h"
#include "kit_art.h"
#include "kit_plan.h"
#include "kit_points.h"
#include "kit_scenery.h"
#include "kit_sky.h"
#include "track_masks.h"
#include "night_view.h"
#include "car_export.h"
#include "car_project.h"
#include "car_race.h"
#include "formats/wiper_points.h"
#include "formats/dash_spec.h"
#include "drive_state.h"
#include "app_ab.h"
#include "format2.h"
#include "light_ui.h"
#include "live_orbit.h"
#include "live_view.h"
#include "project.h"
#include "psd_job.h"
#include "selection.h"
#include "source_keys.h"
#include "race_sheet.h"
#include "session.h"
#include "track_undo.h"
#include "tweak.h"
#include "view.h"
#include "workspace.h"
#include "wizard.h"

#include <stdint.h>

enum { APP_PHOTOS_MADE = 16 };
enum {
    APP_PATH = 4096,
    APP_MSG = 320,
    APP_NEW_STEP = 40        /* units between a point and the one added after it */
};
/* what a creator is making (app_create.h): the inputs are its own, read by the thread */
typedef struct {
    AppJob job;
    int kind, car, async, busy, ok;   /* APP_CREATE_*; car: the thing made is one; async: the next one runs in a thread; busy: one is running */
    char cd[APP_PATH], port[APP_PATH], into[APP_PATH], source[APP_PATH], made[APP_PATH];
    char name[64], id[40], word[32];
    int index;                        /* Retouch: which of the game's cars or tracks */
    int (*finish)(struct App *a);     /* Retouch: what follows its files (app_tweak.c) */
    char why[APP_MSG];
} AppCreate;

/* Open from the window: the project is read into `next` off the window's thread (app_job.h), and takes `a`'s place once it has ended (app_open_poll) */
typedef struct {
    AppJob job;
    struct App *next;            /* NULL while none is being opened */
    int async;                   /* set by the window around an open it asked for; unset (a script, another step) opens here and now */
    int busy;
    int kind;                    /* AppKind asked for */
    int ok;                      /* what the job made of the folder */
    char dir[APP_PATH];
    /* the same job for the Library's Duplicate (app_duplicate_start): `copying` while it runs, then `copied` until the Library takes `copy` or `copy_why` */
    int copying, copied;
    char copy[APP_PATH];
    char copy_why[200];
    /* what is left to do on the project once it is in: run by app_open_poll with `said`, only when it opened */
    int (*then)(struct App *a, const char *said);
    char said[96];
} AppOpening;

enum { APP_ZIP_NONE = 0, APP_ZIP_BUILDING, APP_ZIP_ASKING, APP_ZIP_WRITING, APP_ZIP_PACKING, APP_ZIP_CHECKING, APP_ZIP_APPLYING, APP_ZIP_REFRESHING };
enum { APP_TWEAK_LIST = 0, APP_TWEAK_CONFIRMED, APP_TWEAK_REPLACE, APP_TWEAK_SKIP };   /* what zip_job does with APP_ZIP_APPLYING */

/* what the window has open: nothing (the start screen), a track project, a car project or the Track light window (a light folder, no project). Exactly one; the fields of the other kinds are not read. */
/* The cockpit photos of the open car (app_dash.h): cell night * 2 + wide */
enum { DASH_PHOTOS = 4 };
typedef struct {
    uint8_t *rgba;               /* w x h, NULL for none */
    int w, h;
    char why[200];               /* why there is no photo, "" when none was tried or it was taken */
} DashPhoto;
typedef struct {
    DashPhoto photo[DASH_PHOTOS];
    int active, cur, stop;       /* they are being taken; the cell in progress (-1 none); being stopped */
    int serial;                  /* changes when a photo does */
    int stale;                   /* the masks changed since the photos were taken */
    unsigned long long sig;      /* the masks as the photos had them */
    int ticks;                   /* frames since the dash masks were looked at */
    char dir[APP_PATH];          /* the project they are of */
} DashPhotos;

typedef enum { APP_KIND_NONE = 0, APP_KIND_TRACK, APP_KIND_CAR, APP_KIND_LIGHT, APP_KIND_KIT, APP_KIND_IMPORT } AppKind;
/* Studio is two rooms behind one hub: Cars, Tracks (the Track light window is in Tracks), and the main menu with nothing open */
typedef enum { APP_ROOM_HUB = 0, APP_ROOM_CARS, APP_ROOM_TRACKS } AppRoom;

/* what the window was asked to do that ends or changes the project: quit, start a new project, open one, open a recent one */
typedef enum {
    APP_ACT_NONE = 0,
    APP_ACT_QUIT,
    APP_ACT_NEW,       /* a folder for the new project is asked for (main.c's dialog) */
    APP_ACT_OPEN,      /* a folder holding a project is asked for */
    APP_ACT_RECENT,    /* the folder is in the path */
    APP_ACT_NEW_AT,    /* the folder the New dialog gave, in the path: asked through the same question, as the project may have changed meanwhile */
    APP_ACT_OPEN_AT,   /* the same for Open */
    APP_ACT_OPEN_CAR,  /* a car's folder is asked for (its kit's folder) */
    APP_ACT_OPEN_CAR_AT, /* the folder that dialog gave, in the path */
    APP_ACT_OPEN_LIGHT,  /* the Track light window on the light folder a->light_dir */
    APP_ACT_LIGHT_PICK,  /* a light folder is asked for (main.c's dialog), from the Track light window's Choose... */
    APP_ACT_LIGHT_AT,    /* the folder that dialog gave, in the path: the window is on it (app_light_set_folder) */
    APP_ACT_MAIN,        /* back to the main menu (the hub): the project is closed (app_close_project), after the question about unsaved changes */
    APP_ACT_WORKSPACE_PICK, /* a workspace folder is asked for (main.c's dialog); the folder that dialog gives is the workspace at once (app_workspace_set), with no question about unsaved changes */
    APP_ACT_EXPORT_TRACK,   /* the New project window on a track that takes an original's road is asked for, after the question about unsaved changes */
    APP_ACT_NEW_CAR,    /* the New project window on a car is asked for, after the question about unsaved changes */
    APP_ACT_NEW_EMPTY_CAR, /* the same for New on the empty car */
    APP_ACT_PHOTO_PICK, /* main.c's file dialog is on screen for a showcase photo (a->photo_dialog asks for it): the picture is copied into the car's folder when it comes back, so no question */
    APP_ACT_ENGINE_PICK, APP_ACT_ENGINE_OFF_PICK, APP_ACT_SHIFT_PICK, /* the same for the car's own sounds, in APP_SOUND_* order (a->engine_dialog asks: that + 1) */
    APP_ACT_WIDE_PICK,  /* the same for the wide dashboard picture (a->wide_dialog asks for it) */
    APP_ACT_OWN_SCREEN_PICK, APP_ACT_OWN_WHEEL_PICK,   /* the same for the own dashboard's two pictures (a->dash_own.dialog) */
    APP_ACT_REPO_PICK,  /* the game repo folder is asked for (main.c's dialog); what it gives goes through app_repo_data_choose at once, no question about unsaved changes */
    APP_ACT_BACKDROP_PICK, /* main.c's file dialog is on screen for the card photo's backdrop picture (a->backdrop_dialog asks for it): nothing in the project changes, so no question */
    APP_ACT_IMPORT_OBJ_PICK, /* main.c's picker is on screen for Import a model (a->import_dialog asks for it): the path goes into its field, nothing changes yet */
    APP_ACT_IMPORT_LOW_PICK,
    APP_ACT_IMPORT_TEXTURES_PICK,
    APP_ACT_KIT_OBJ_PICK,    /* and the OBJ of the Edges and scenery step's «Add the model» */
    APP_ACT_IMPORT_WHEEL_PICK, /* and the picture of «Wheels...» */
    APP_ACT_IMPORT_GLASS_PICK, /* and the glass picture of a High Stakes car (Import, NFS III cars) */
    APP_ACT_IMPORT_PNG_PICK, /* and the PNG of «Add texture…» and «Resize…» */
    APP_ACT_SHOT_PICK /* main.c's file dialog is on screen for a catalogue picture (a->catalogue.pick asks for it) */
} AppAction;

/* Deliver > Catalogue's window (catalogue_panel.cpp) */
typedef struct {
    int open;                                        /* the window is up */
    int licence;                                     /* mod_ini_licence's index, -1 while none is chosen */
    char description[MOD_INI_DESCRIPTION_MAX + 1];
    char shot[CATALOGUE_SHOTS][1024];                /* the pictures' paths, "" for none */
    int pick, picking;                               /* a Choose... asks main.c for a PNG (1..CATALOGUE_SHOTS; main.c takes it back to 0) and whose dialog is up */
    int pending, errors;                             /* a kit car's zip is being made: the window goes on when it is written; what Check found wrong */
    char note[400];                                  /* why the last try did not finish */
    char address[CATALOGUE_ADDRESS_MAX + 1];   /* the catalogue's, as asked at Send */
    int asking;                                /* Send is waiting for that address, off the window's thread: app_catalogue_poll goes on */
} CatalogueUi;

/* the answers to "unsaved changes" */
enum { APP_ANSWER_CANCEL = 0, APP_ANSWER_DISCARD = 1, APP_ANSWER_SAVE = 2 };

/* the Masks window's state for the open car: the textures of its CFM, the mask shown over its texture and how it is shown */

/* a mask file as it was last read or written: its modification time (ns) and size, both 0 while there is no file */
typedef struct {
    long long mtime_ns, size;
} MaskStamp;

/* what the open car's own files looked like when the editor last read them (app_card_watch): mod.ini, the car file, and a sum over the PNG files of
 * modelo/c1 and c3 */
typedef struct {
    MaskStamp card, cfm;
    unsigned long long pngs;
    double looked;                /* when app_card_watch last looked (its clock); 0: never */
    int card_changed;             /* mod.ini changed on disk while the card has unsaved edits: Reload or Keep mine, and Save waits */
    unsigned serial;              /* counts the times the car file changed on disk: the Model reads it again */
    char newer_obj[32];           /* the OBJs of art-source/mesh saved after the last build, "near.obj", "far.obj", "near.obj and far.obj"; "" when none */
} CarDisk;

typedef struct {
    MaskTexInfo tex[MASK_TEX_LIST];   /* the textures of the car file, both banks */
    int tex_count;
    char has_mask[MASK_TEX_LIST];     /* the car's masks folder holds the texture's mask */
    char from_psd[MASK_TEX_LIST];     /* a car kit's texture has its PSD in art-source/textures, which its mask is made from */
    int sel;                          /* the texture whose mask is shown (index into tex), -1 for none */
    MaskEdit me;                      /* its mask as the file has it (read only), when sel >= 0 */
    char note[256];                   /* the size note of the open mask, "" when it matches its texture */
    char tex_file[ME_PATH];           /* the open mask's texture as a PNG of the car's kit (texture_file.h), "" when it has none: Show texture file */
    char error[APP_MSG];         /* why a mask could not be opened, until the next try */
    int show, class_on[ME_CLASSES];   /* the overlay on or off, and each class of it */
    float opacity;                    /* 0..1 */
    float zoom;                       /* screen pixels a mask texel; 0: fit the window (the panel sets it) */
    unsigned generation;              /* counts every mask opened, closed or changed on disk: a picture made from the mask compares with it */
    int focus;                        /* the mask view has the keyboard: + - 0 zoom (set by the panel every frame) */
    MaskStamp disk[MASK_TEX_LIST];    /* each texture's mask file as Studio last saw it (app_mask_watch) */
    double disk_looked;               /* when app_mask_watch last looked at the files (its clock); 0: never */
} MaskUi;

struct MaskLook;   /* app_mask.c: the look at the mask files that goes on off the window's thread */

/* a row of the Edit tweak list: one of the game's cars or tracks, its tweak when it has one, and what that changes (app_tweak_list_refresh) */
typedef struct {
    char name[64], kind[12], id[64], summary[160], why[160];
    int has;       /* the tweak folder is in the workspace */
    int old;       /* no tweak, but the workspace holds the car's or track's project from before: opening it makes the tweak from that */
    int usable;    /* the game's files for it are there to make a tweak from */
} TweakRow;
enum { TWEAK_ROWS = EXPORT_CARS + OT_STEMS };

typedef struct App {
    AppKind kind;                /* what is open: the track fields below are read for APP_KIND_TRACK, `car` for APP_KIND_CAR */
    CarProject car;              /* the car project, when kind is APP_KIND_CAR */
    ModInfo kit_info;            /* the card of the whole track, when kind is APP_KIND_KIT or APP_KIND_IMPORT */
    const char *kit_made_from;   /* the CD's track the open whole track was copied from (studio/origin.ini), NULL for none; read with the card */
    int aw6_dusk, aw6_edited;   /* dawn and dusk may be picked; the card or times were changed and not saved */
    int aw6_clamped;             /* when kind is APP_KIND_IMPORT: what the conversion changed (aw6_import.h) */
    unsigned aw6_ring_gap_m;
    char kit_error[APP_MSG];     /* why the last whole clone was not made */
    unsigned opened;             /* a number of its own for each car opened (the same car again included): what is kept from the files of the one before is not this one's */
    int preview_paint;           /* the card's paint the Preview shows: an index of the card's paints, -1 for the car as its file has it */
    char preview_focus[5];       /* a texture the Preview scrolls to (--preview-tex NAME, for a headless picture); "" none */
    NightSettings night;         /* the Preview's Day / Night and lamp switches (editor/night_view.h) */
    int lights_open;             /* --steps lights-open: 1 the Preview's Lights header is unfolded by the next frame (then 0), as a click on it */
    LightUi light;               /* the Track light window (light_ui.h), when kind is APP_KIND_LIGHT */
    int light_step;              /* an own track's Light step is the one on screen (ui.cpp): Undo and Redo are its light file's, not the road's */
    char light_dir[APP_PATH];    /* the light folder the Track light window tunes: its track_light/ and track/ (--light-dir, else the source tree's data/); "" for none */
    MaskUi mask;                 /* the masks window's state (editor/mask_edit.h), when kind is APP_KIND_CAR */
    struct MaskLook *mask_look;  /* NULL until the first look (app_mask_watch) */
    char repo_arg[APP_PATH];     /* --port-data DIR: the game repo's data/ for this run; wins over the kept setting */
    char repo_cfg[APP_PATH];     /* the kept setting ("repo data" in workspace.txt beside the recent list); "" for none */
    int developer;               /* developer mode (the kept setting "developer" in workspace.txt; on at first load when a repo path is already kept): the game repo's row and Deliver > Game repo are shown only then; see app_developer */
    char data_dir[APP_PATH];     /* the game's data/ as a source tree has it (--port-data, --light-dir, the tree the program was built from): where the original tracks are added from and published to; "" for none (a packaged app) */
    int data_dir_ok;             /* data_dir is a folder that exists (checked when it is set, not every frame) */
    char art_dir[APP_PATH];      /* our track mask PSDs, <TRACK>/<name>.psd (--art-dir, else art/tnfs-masks/tracks beside the source tree); "" for none */
    char original_dir[APP_PATH]; /* the original track's folder the Track light window is on (<workspace>/tracks/<STEM>); "" for the plain window of a light folder */
    struct {                     /* the pictures of a whole track (kit_art.h): the bank on screen, scanned when it is picked, and the picked picture */
        int scanned, stage, part, sel;
        KitArt art;
        uint8_t *rgba;           /* the picked picture, w x h; NULL for none */
        int w, h;
        unsigned serial;         /* one more for each new picture, so that the window makes its texture again */
        int new_w, new_h;        /* the size typed for Resize; the picked picture's on a pick */
        KitSizeNote *sizes;      /* the pictures sized differently in different banks (kit_art_size_notes), read when Problems asks and again after a change */
        int size_count, sizes_read;
        int all_banks;           /* Replace and Resize take the picture of every bank of the stage (kit_art_set_all), not only the one on show */
    } kart;
    struct {                     /* a whole track's sky (kit_sky.h): the stage on show, read when it is picked; first[] each stage's text as first read, for Put it back */
        int scanned, stage, ok;
        KitSky sky;
        int edit[KIT_SKY_FIELDS];
        char first[KIT_SKY_STAGES][KIT_SKY_TEXT_MAX];
        size_t first_size[KIT_SKY_STAGES];
    } ksky;
    KitPlan *kit_plan;           /* a whole track's plan view (kit_plan.h), made when the Card is first drawn; NULL until then */
    View kit_view;               /* its own view: the track editor's is `view` */
    int kit_view_moved;          /* dragged or zoomed: the window stops fitting it */
    KitRoadHistory *kit_road;    /* the road edits to take back, made with the first one (kit_road.h) */
    int kit_from, kit_to;        /* the picked stretch of the plan's road, nodes from and to */
    KitPoints *kit_points;       /* the road points of the plan's stage (kit_points.h), read with the plan; the Layout step shows them */
    int kit_point_sel;           /* the picked one, -1 none */
    int kit_drawing, kit_draw_count;   /* a stretch being drawn anew from the plan (kit_redraw_set): its nodes and the points clicked */
    int kit_draw_first, kit_draw_last, kit_draw_stage;
    double kit_draw[16][2];
    int kit_point;               /* the terrain point picked in the cross section (kit_road.h), 0 until one is */
    KitScenery *kit_scenery;     /* the objects of the plan's stage (kit_scenery.h), made with the Edges and scenery step; kit_scenery_stage 0 until read */
    int kit_scenery_stage, kit_sel, kit_place, kit_kind;   /* kit_sel the picked object (-1 none); a click places a new one of kit_kind */
    char kit_obj[APP_PATH];       /* the Edges and scenery step's model file */
    char open_file[4096];        /* a file main.c opens with the system's program for it and clears */
    TrackMasks tmasks;           /* the masks of the original track on screen (track_masks.h), scanned when it opens and after Regenerate; tmasks_loaded 0 until then */
    int tmasks_loaded;
    int tmasks_making;           /* the PNGs are being made from the PSDs, off the window's thread */
    int tmask_stage;             /* a whole track's: the stage on show, 0 for stage 1 */
    int tmask_masked_only;       /* the Masks table hides the textures that have no mask (its «With mask only» switch; 0 lists every texture) */
    int tmask_sel;               /* the row on show, -1 for none */
    uint8_t *tmask_rgba;         /* its picture, tmask_w x tmask_h: the track's texture with the mask over it (just the mask when the game's files are not found); NULL for none */
    int tmask_w, tmask_h;
    unsigned tmask_serial;       /* counts the pictures made, for the texture */
    double tmask_psd_seen;       /* the newest mask PSD time the scan saw; a PSD newer than this was saved again (app_track_masks_poll) */
    double tmask_check_at;       /* the clock of the last look at the PSDs */
    double tmask_now;            /* the window's clock in seconds, set each frame by the track editor (the light window has its own: light.now) */
    OriginalPublish tmask_changes;   /* the PNGs against the game repo's data/track_masks, read when the folder is scanned (never per frame) */
    int tmask_changes_have;      /* tmask_changes is valid (the repo's data/ is set) */
    char tmask_note[200];        /* why there is no picture, or what Regenerate did */
    int publish_dialog;          /* the Publish to the game window is up, with its preview in publish_text */
    int publish_car;             /* ...and it is for a car's masks (app_car_copy), not a track's files */
    OriginalPublish publish_plan;   /* what the preview lists: the light files and the masks of the original track against data/ */
    char publish_text[4096];
    CarDisk cdisk;               /* mod.ini, the car file and the textures as the editor last saw them (app_card_watch) */
    CarEdit edit;                /* its card as it is being edited (car_edit.h), when kind is APP_KIND_CAR; only mod.ini is ever written */
    char dir[APP_PATH];          /* the project folder: a track's, a car's kit; "" with nothing open */
    char game[APP_PATH];         /* the game program, run for install */
    char art_note[160];          /* what opening the project did to or noticed about its copy of the generic art (project_art_refresh); "" for nothing */
    int art_generic;             /* the project draws with Studio's current generic art (project_art_is_generic), as it was when opened */
    char game_tried[2048];       /* every place the game was looked for (game_find), for the message when it is not there */
    char game_memo[APP_PATH];    /* the file that remembers the game the user located ("" for none) */
    char user[APP_PATH];         /* the player folder the install goes to */
    ExportSource export_src;     /* where Export original car reads the game's files from (car_export_source) */
    char photos_made[APP_PHOTOS_MADE][25];   /* the showcase photo files Studio copied into the car's folder (app_photos.c): the ones Save removes when the card stops naming them */
    int photos_made_n;
    int photo_dialog;            /* the Car window's Add photo... asks main.c for a PNG file dialog; main.c takes it back to 0 */
    int engine_dialog;           /* the Sound step's Choose... asks main.c for a WAV file dialog (APP_SOUND_* + 1); main.c takes it back to 0 */
    int wide_dialog;             /* the car page's wide dashboard Choose picture... asks main.c for a PNG file dialog; main.c takes it back to 0 */
    int wide_own, wide_has, wide_ticks;   /* app_wide_dash_refresh: a dashboard of its own, a wide picture over it */
    char wide_dir[APP_PATH];
    struct {                     /* the wide picture's wiper points (app_wide_dash.h) */
        int open, count, clicks, drawing;   /* the window; whole blades; points of the next one clicked so far; the side drawing is beside the picture */
        WiperPoints p[WIPER_LINES];
        float next[4];           /* the pivot and the tip at rest of the blade being clicked */
        unsigned changes;        /* names the picture: a new value, read it again */
    } wipers;
    struct {                     /* the car's own dashboard (app_dash_own.h) */
        int open, ask, dialog, ticks, has[2];   /* the points window; Make waits for Replace; 1 + DASH_OWN_* asks main.c for a PNG file dialog */
        unsigned changes;        /* its pictures were written, or another car's: the window reads them again */
        char dir[APP_PATH];
        DashPoints p;
    } dash_own;
    int backdrop_dialog;         /* the Model window's Choose... asks main.c for a PNG file dialog (the card photo's backdrop); main.c takes it back to 0 */
    int settings_dialog;         /* File > Settings is up */
    int import_tracks;           /* My projects > Import... is up (import_popup.cpp) */
    int import_running;          /* ...and is importing the ticked rows, one a frame */
    int library_stale;           /* projects were made under My projects: scanned again */
    char import_obj[APP_PATH], import_low[APP_PATH], import_textures[APP_PATH];   /* the Model window's Import a model: its three paths ("" for none) */
    int import_keep_size;        /* ...and Keep size: the PDN keeps the body's size */
    CatalogueUi catalogue;       /* Deliver > Catalogue (app_catalogue.c) */
    char open_url[4096];         /* an address main.c opens in the browser and clears */
    int import_dialog;           /* its Choose... buttons ask main.c for a picker: 1 the OBJ, 2 the far OBJ, 3 the textures folder, 4 a texture's PNG, 5 the Edges and scenery step's OBJ, 6 a wheel's picture, 7 a car's glass picture; main.c takes it back to 0 */
    char glass_png[APP_PATH];    /* the glass picture for High Stakes imports (import_popup.cpp) */
    char wheel_png[APP_PATH];     /* the Model window's Wheels...: the picture of a wheel ("": the pictures stay) */
    int wheel_percent;           /* ...and the size, percent of the present one (0: 100) */
    char tex_name[8], tex_png[APP_PATH], tex_size[16];   /* the fields of «Add texture…» and «Resize…» (mask_panel.cpp) */
    int tex_far, tex_pick;       /* the far model's bank; the texture Resize changes (index into mask.tex) */
    int model_import_kind;       /* the change Undo would take back: 0 a model, 1 a texture, 2 the wheels */
    unsigned long model_import_seq;   /* the step number (edit_seq.h) of the import Undo would take back, 0 for none */
    char source[SOURCE_COUNT][APP_PATH];   /* Settings > Sources: the kept folders, indexed by editor/source_keys.h; "" none */
    char cd_auto[APP_PATH];      /* the CD folder found without the kept one: what Clear goes back to */
    int cd_given;                /* --cd DIR: wins over the kept TNFS source */
    int cd_found;                /* export_src.cd has the game's files (looked at when it is set, not every frame) */
    int cd_put_aside;            /* the first start's question about the CD's folder was answered Not now (kept in the settings file) */
    int tweak_list;              /* the Edit tweak list is on the main menu: 0 no, 1 the cars, 2 the tracks */
    TweakRow tweak_row[TWEAK_ROWS];   /* its rows, cars then tracks (app_tweak_list_refresh) */
    int tweak_stale;             /* a Save happened: the Tweak panel makes the tweak again, once */
    int tweak_rows, tweak_pick;  /* how many, and the one chosen (an index of tweak_row; -1 for none) */
    TweakStatus tweak_st;        /* the Tweak panel's list: the open tweak against the game repo (app_tweak_refresh) */
    int tweak_st_ok;             /* tweak_st is of the open tweak; else tweak_why says why not */
    char tweak_why[APP_MSG], tweak_report[APP_MSG];   /* why there is no status; Check's answer */
    int (*photo_zip)(void *a, int pack, char *zip, size_t cap);   /* set by app_tweak.c when a tweak of an original car is opened (its `a` is this App): the zip a photo installs (app_tweak_photo_zip); NULL in a build without tweaks */
    char tweak_id[64];           /* the open tweak's folder name in <workspace>/tweaks/ ("" when what is open has none) */
    unsigned tweak_seen;         /* the track masks' serial the tweak was last made at: they are generated after the track opens */
    int tweak_confirm_dialog;    /* the list of what Apply writes, with Apply and Cancel, is up */
    int tweak_own_dialog;        /* the Replace / Skip / Cancel question about the repo's own changes is up */
    int export_pick;             /* the car chosen in it (car_export_car's index), -1 for none */
    RaceJob race;                /* Test in race / Race photo of the open original car (car_race.h), running or last run */
    LiveView live;               /* the Live view of the open track (app_live.c) */
    unsigned live_chased;        /* frames told when the camera (to a node, or the orbit moved) or the road was last sent: the picture of it is a later one */
    int live_along;              /* of a whole or imported track: the node of its road the camera follows */
    char live_dir[APP_PATH];     /* the project it was started on */
    unsigned live_light_serial;  /* of a track Retouch: the light edit_serial last told */
    unsigned live_rows_key;      /* the light and time whose rows were last read, 0 none */
    int live_auto;               /* the Retouch's Live view was started by itself */
    unsigned long long live_road;   /* the trace it was last told, hashed */
    int live_repaint;            /* the next start is to the night or from it: the free camera and the time chosen stay */
    int live_stage;              /* of a whole track: the stage the view shows */
    unsigned live_starts;        /* games the Live view has started (a test reads it) */
    int live_art_dirty, live_keep;   /* the track's pictures changed; the picture outlasts a start */
    double live_restart_at;          /* when the view starts again for them, 0 none */
    int live_node;               /* the node its camera follows, -1 none told yet */
    int live_at_asked;           /* of a whole or imported track: the node the game was last asked where it is */
    unsigned live_frames;        /* the game's frames seen */
    unsigned live_asked, live_picked;   /* clicks on the picture sent to the game, answers taken */
    int live_free;               /* the Live view shows the orbit's camera, not the one behind the selected node */
    int live_orbit_node;         /* the point the orbit looks at: its pan is dropped when another is selected */
    int live_view, live_car_shown;   /* the Live view's camera (0 the race's own) and whether its car is drawn */
    int live_headlights_off;         /* the car's headlights turned off (with no car there are none either way) */
    int live_car;                /* its car: the game's car menu's number, as drive_pick */
    LiveConditions live_conditions;  /* the time, weather, mirror and rally chosen in its window */
    int live_light_time;             /* the Track light window's time last seen, from 1, 0 none: a change of it is the Live view's too */
    float live_rail_wheel;       /* the part of a notch Shift and the wheel have not used yet (app_live_rail) */
    float live_across, live_turn;    /* where its car stands: metres right of the road's middle, degrees from its heading */
    int32_t live_car_sent[3];        /* LIVE_CAR's node, lane and turn as the game was last told */
    int live_look_sent;          /* the three above as the game was last told (view * 4 + shown * 2 + off) */
    LiveOrbit live_orbit;
    int32_t live_cam[5];         /* the last sent */
    int live_picture;            /* the window shows a picture of the running game */
    TrackSceneryPicture live_art[TRACK_SCENERY_OWN_MAX];   /* the art's pictures, read at the start: none is read while editing */
    int live_art_count;
    int race_night;              /* the preset: 0 Day, 1 Night */
    int race_track;              /* the track chosen (car_race_track's index) */
    char race_mod[64];           /* "": the track is race_track's; else the id of an installed track chosen in the Track picker (race_mods_scan over the player's folder) */
    int photo_view_open;         /* the In-game photo's large window (photo_view_panel) is asked for */
    unsigned photos_changes;     /* bumped when a showcase photo's file is written or removed: the pictures read of them are read again */
    char photo_shown[MOD_INI_PHOTO_NAME_MAX + 1];   /* the showcase photo open large, "" for none */
    int drive_race;              /* the Retouch's Drive window: 0 a time trial, 1 head to head, 2 a single race */
    RaceLook retouch_look;       /* its look switches and resolution, the whole look at the player's render scale until changed (app_retouch_look) */
    int retouch_look_made;
    RaceLook race_look;          /* the Race window's look switches (T6): the session's, never written to the car's project; all on by default */
    PsdJob psd;                  /* Convert PSD: our PSDs of this car turned into its masks, in the background (psd_job.h, app_psd.c) */
    char psd_root[APP_PATH];     /* the folder of our PSDs, one folder a car ("" for none): --psd-root, TNFS_PSD_ROOT, else art/tnfs-masks in the workspace */
    CarBuildJob car_build;       /* the kit built in a thread: when the car file is not there at Open, and by Build (car_build_job.h) */
    int model_wheels;            /* the Model window's Wheels: 0 Still, 1 Slow (the slow pair swapped at the game's rate), 2 Fast (the blur); the window's, not the project's */
    int model_auto_rotate;       /* the Model window's Auto-rotate box (the window keeps drawing at the frame rate while it is on: app_animating) */
    int model_wheels_fixed;      /* a headless run: Slow shows its first frame, so a picture is the same every time */
    InstallJob install;          /* Install (U): the game's installer, run in the background (install_job.h) */
    AppAb ab;                    /* "A/B with the original": the pair of photos */
    DriveChoice drive;           /* the Drive dialog's choice (track and car) for the open project: <project>/studio/drive.ini, read by app_drive_open, written by a Test drive */
    int drive_dialog;            /* the Drive dialog is up */
    int race_front;              /* Drive of one of the game's own cars: the docked Drive panel comes forward and its run starts */
    DashDriveChoice dash_choice; /* the car page's dash view shortcuts (app_dash_drive.h): the choice of the project in dash_choice_dir */
    char dash_choice_dir[APP_PATH], dash_drive_dir[APP_PATH];   /* dash_drive_dir: the project whose build the shortcut waits for */
    int dash_drive_pending;
    RaceModTrack drive_tracks[RACE_MOD_TRACKS], drive_cars[RACE_MOD_TRACKS];   /* the player's installed tracks and cars, read when the dialog opens or a drive starts */
    int drive_track_n, drive_car_n;
    int zip_ask;                 /* Deliver > Zip of a kit: APP_ZIP_NONE, APP_ZIP_BUILDING (build/piece and the table are being made), APP_ZIP_ASKING (the table is up) APP_ZIP_WRITING (the zip is being made, in zip_job) APP_ZIP_PACKING (a tweak's zip), APP_ZIP_CHECKING (its Check), APP_ZIP_APPLYING (its Game repo..., tweak_job) or APP_ZIP_REFRESHING (the panel making it again), all in zip_job */
    int tweak_job;               /* APP_TWEAK_* */
    AppCreate create;
    AppOpening opening;
    AppJob build_job;            /* app_build_async: the build of an own, whole or imported track, off the window's thread */
    void (*build_again)(struct App *a);   /* what goes on once build_job has ended; NULL: no such build */
    int build_fresh;             /* set while build_again runs: what it asks to be built is */
    int build_ok, build_masks;   /* what build_job did, with build_why when not */
    char build_why[APP_MSG];
    char build_zip[APP_PATH];    /* the zip build_job made of an own track */
    int kit_checked;   /* a whole track: it was built since it was opened, by Check or by what needs the piece */
    char kit_check_why[APP_MSG];   /* why that build was refused; empty when it was not */
    int drive_from_stage;        /* Drive's choice of start while its build runs */
    unsigned drive_from_node;
    AppJob zip_job;
    int zip_tabling;             /* zip_job makes the table (and builds a whole track first), from zip_base */
    ProvenanceBase *zip_base;    /* the CD files the table is set against */
    int zip_bases;
    int zip_built, zip_masks_written, zip_swapped;   /* what that job did */
    int zip_ok;                  /* what zip_job did, with zip_why when not */
    char zip_why[APP_MSG];
    char zip_job_version[MOD_INI_VERSION_MAX + 1];   /* zip_version and zip_notes as they were at Write zip: zip_job's own */
    char zip_job_notes[FORMAT2_NOTES_MAX + 1];
    FileSet zip_files;           /* what build/piece holds: the table's rows point into it */
    char zip_version[MOD_INI_VERSION_MAX + 1];      /* asked in the dialog: the card's, or the next one once that version has a zip to share; Write zip saves it in the card */
    char zip_notes[FORMAT2_NOTES_MAX + 1];   /* asked there too: the release notes of the zip to share, one line; "" none */
    char zip_written[128];       /* the name of the zip Write zip made, "" until then; app_zip_ask clears it (the catalogue waits for it) */
    char zip_shared[128];        /* the name of the zip to share just written, said when the build that follows it ends; "" none */
    ProvenanceTable zip_table;
    int zip_compare;             /* the table being made is for Changes' Compare: kept below, no window and no zip */
    ProvenanceRow *compare;      /* the last Compare's files that are the author's or changed against the CD (their path points into compare_paths) */
    char (*compare_paths)[PROVENANCE_PATH];
    char (*compare_cd)[PROVENANCE_PATH];   /* the CD's files the last Compare found unchanged, compare_unchanged of them (the Files panel) */
    size_t compare_count;
    int compare_unchanged;       /* the CD's files as they are: only counted */
    int compare_have;            /* a Compare has run on the open project */
    char drive_state_dir[APP_PATH]; /* the project the running Drive was started from: its studio/state.ini gets Tested when the run ends well; "" for none */
    uint32_t drive_hash;         /* the hash of the own pieces' zips of that run (the track's and the car's), the builds that were driven */
    char drive_run_dir[APP_PATH]; /* the project the last Drive was started from, kept after it ends: the dialog shows that run's summary only under it */
    int drive_tested;            /* the open project's last builds are the ones a Drive ended well on: worked out when the dialog opens, a build ends or a drive ends (never per frame) */
    int drive_pick;              /* the car Test drive gives the player: the game's car menu's number (0..7 or 11, car_race_menu_car); the editor's settings keep it */
    DashPhotos dash;             /* the Preview's dash view: the cockpit photos by day and night, 16:9 and 21:9 (app_dash.h) */
    int preview_dash, preview_wide;   /* the Preview shows the dash view (1) or the textures; its 21:9 (1) or 16:9 photos */
    char dash_stale[320];        /* what is older than its PSD, a sentence ("" when nothing): the Masks window's warning */
    int dash_stale_ticks;        /* frames since it was last worked out; 0: not yet for this project */
    StaleReport stale;           /* each PSD of the car against its mask (psd_stale.h), when stale_ok: the Masks window's state column */
    int stale_ok;                /* stale was worked out for this project (a PSD folder was found) */
    unsigned psd_auto_sig;       /* the stale state (which PSDs, how, and when they were saved) Convert PSD was last started for by itself, when psd_auto_set: the same state is not tried again */
    int psd_auto_set;
    int psd_auto_fail;           /* a conversion failed: the next stale state seen is the one that is not tried again (blocked after failure) */
    RaceSheet sheet;             /* the Race window's Sheet: the cells and their photos (app_sheet.h) */
    int sheet_active, sheet_cur, sheet_stop, sheet_serial;   /* it runs; the cell being photographed (-1 none); it is being stopped; changes when a cell does */
    char sheet_saved[APP_PATH];  /* the PNG the last Save sheet wrote */
    int to_front;                /* a quit was asked for: the window is brought up, so the question is seen (main.c does it and clears this) */
    char reveal[APP_PATH];       /* a folder the window is asked to show in the Finder, or a file to show selected in its folder (main.c does it and clears this) */
    Project project;
    int scenery_sel;                   /* the chosen object beside the road, -1 none */
    int scenery_picture;               /* the picture a click places */
    int scenery_place;                 /* "Place by clicking" is ticked */
    int scenery_frame;                 /* the last frame the Scenery panel was drawn (a click on the plan places only then) */
    struct TrackTexSet *scenery_art;   /* the art's pictures, and whose they are */
    char scenery_art_path[APP_PATH];
    int scenery_model_count;   /* the project's own 3D models, read with the art */
    int scenery_art_serial;   /* one more when the art's pictures are written: their thumbnails are made again */
    struct { unsigned serial; char dir[APP_PATH]; int first, count; } road_pictures;   /* app_road_pictures' cache */
    int scenery_picture_count;
    Trace trace;
    View view;
    float canvas_x, canvas_y;    /* where the Viewport's canvas starts in the window (viewport.cpp, every frame): --steps clicks a point there */
    int selected;                /* index of the selected control point, -1 for none */
    Selection sel;               /* the selected control points (dep87, app_select.h): `selected` is always one of them when there are any */
    TracePoint *rotate_from;     /* the points as they were when the Rotate points field was taken (app_sel_rotate_live), else NULL */
    int rotate_from_count;
    struct {                     /* Add curve and Add straight's fields (app_points.h); all 0 until the Points panel first shows them */
        int right, count, straight_count;   /* a count of 0: the default (arc_block.h) */
        int preview;             /* the Viewport draws what Accept would make: 1 the curve, 2 the straight, 0 nothing (the fields hovered or edited) */
        int block_open;          /* the Add curve / straight block as last drawn: 1 open, 2 folded, 0 not drawn yet (curve_panel.cpp) */
        int block_chosen;        /* the user has clicked the block's header: it keeps what they chose, else it follows the room */
        int block_force;         /* --steps curve-fold: 1 unfold, 2 fold the block at the next frame, as a click on its header (then 0) */
        int preview_hold;        /* the same, held whatever the mouse does (--steps preview-curve, for a picture) */
        double degrees, radius_m, length_m;
    } curve;
    TracePoint *clip_points;     /* Copy's points and their keys on 0..clip_count-1 (app_points.h), NULL before a copy */
    int clip_count;
    TraceKey *clip_keys;
    int clip_key_count;
    int dirty;                   /* the trace changed since the road was computed */
    struct {                     /* the height profile as the Distance strip drew it this frame (strip_panel.cpp); drawn 0 while its tab is not on screen: --steps profile-drag */
        int drawn;
        float x, width, top, bottom;   /* the curve's left edge and width in the window, the rows of its highest and lowest height */
        double lo, hi, total;          /* the heights at those rows, the road's length in metres */
    } profile_drawn;
    struct {                     /* the slope tool's fields (app_slope.h); all 0 until app_slope_defaults */
        int ready, by_rise, keep_after;
        int preview, preview_hold;   /* the profile draws what Accept would make: 1 (the fields hovered or edited), held by --steps; 0 nothing */
        double grade_pct, rise_m, ease_in_m, ease_out_m;
    } slope;
    struct {                     /* the place on the profile last clicked (app_profile_place): between point seg and the next, at fraction frac; the Insert point here button's target */
        int set, seg;
        double frac;
    } profile_place;
    struct {                     /* the Distance strip's window as it was drawn (strip_panel.cpp): its top edge is the splitter under the Viewport; --steps strip-split, print-strip */
        int drawn;
        float x, y, w, h;
    } strip_win;
    int focus_strip;             /* set: the Distance strip's tab is brought to the front by the next frame (--steps strip) */
    int colour_by;               /* the Viewport's Colour by mode (TraceColourBy, 0 Limits); not saved with the project */
    uint8_t *node_class;         /* each node's class in colour_by, made by app_colour_classes; NULL until then and whenever the road is made again */
    int node_class_mode;

    /* the road, computed from the trace by app_recompute */
    TrackGenNode *nodes;         /* malloc'd when road_made */
    int node_count;
    TraceFlags *flags;           /* per node, the TRACE_FLAG_* bits, when road_made */
    int road_made;               /* 0 when the trace cannot become nodes (see road_text) */
    TraceProblem *problems;      /* malloc'd, `problem_count` of them: the nodes that break a limit, red first (track_trace_problems) */
    int problem_count;
    TraceSummaryLine summary[TRACE_SUMMARY_LINES];   /* a line per rule some node breaks, red first */
    int summary_count;
    int stage_short;             /* the road is too short for a stage (track_trace_stage_short): red in Problems, `stage_text` says why */
    char stage_text[2 * TRACE_SUMMARY_TEXT];
    double length;               /* the centre line's length, in units (TRACE_METRES gives metres) */
    double *node_dist;           /* metres from node 0 to each node, when road_made */
    double *point_dist;          /* metres along the curve to each control point (point_count values, when road_made) */
    int point_count;             /* the control points the road was computed from: trace.count has moved on when a point was added since */
    double *point_turn;          /* the signed turn, in degrees, at the node nearest each control point */
    double *point_width;         /* the road's width in metres at each control point as the keys make it (track_trace_point_widths): the inherited values show dimmed */
    double (*point_sides)[TRACE_SIDE_FIELDS][2];   /* each control point's side values as the keys make them (track_trace_point_sides), with the road: the Road key block's */
    double *point_bank;          /* the road's bank in degrees at each control point as the keys make it (track_trace_point_banks), the same way */
    int node;                    /* the node the Node window shows, -1 for none */
    TraceKey profile_clip;       /* Copy profile: every road value as it is at the point copied (profile_clip.has says which; 0 before the first copy) */
    int reach_from, reach_to;    /* the points a Road profile value under the mouse reaches (road_reach_hover), set each frame the mouse is over one; the Viewport draws them and clears it */
    int node_for;                /* the control point `node` was taken from (app_sync_selection) */
    char road_text[APP_MSG];     /* why the road is not made; "" when it is */
    char build_text[APP_MSG];    /* why Build would refuse the road made (build_road_check); "" when it takes it */

    Project saved_project;       /* project.ini's keys as they are on disk: Save writes the ones `project` has changed */
    TrackUndo track_undo;        /* a track's undo and redo, and the project as its files have it: app_modified compares with that */
    AppAction confirm;           /* an action waiting for the answer to "unsaved changes" */
    char confirm_path[APP_PATH];
    AppAction go;                /* an action to run now (main.c): the confirmation is answered, or there was nothing unsaved */
    char go_path[APP_PATH];
    int discard_accepted;        /* Save or Discard was answered for a folder picker (Open, New, Export...): the open the picker gives is not asked about again; spent by it, or by app_pick_cancelled */
    int fit_pending;             /* the view is fitted to the trace on the next frame (a project was just opened) */
    char generic[APP_PATH];      /* the editor's own GENERIC.FAM, for the projects it creates ("" when there is none) */
    Recent recent;               /* the project folders opened lately, newest first */
    char recent_file[APP_PATH];  /* where they are kept, "" when they are not */
    char workspace[APP_PATH];    /* the workspace folder (cars/ and tracks/ in it), "" for none */
    char workspace_default[APP_PATH];   /* the one used while none is chosen (workspace_default_dir), "" with no documents folder; on disk only from the first project */
    int workspace_put_aside;     /* the offer to choose one was put aside: the start screen does not show it again */
    char workspace_file[APP_PATH]; /* where the choice is kept, "" when it is not */
    Wizard wizard;               /* the New project window (wizard.h): a car or a track, what it starts as, its name */
    int new_circuit;             /* New project's Circuit was chosen: spent by app_new_project, or by app_pick_cancelled */
    char new_track_error[APP_MSG];   /* why Create was refused, one per creator */
    char new_car_error[APP_MSG];
    char export_track_error[APP_MSG];
    char clone_error[APP_MSG];
    int physics_dialog;          /* the Physics from question (what it overwrites) is up: Copy or Cancel */
    int physics_pick;            /* the car it names, 0..CAR_PHYSICS_WORDS-1 (editor/car_physics_from.h); meaningful once physics_chosen */
    struct CarHandling *handling; /* the Handling step's editor (car_handling.h), opened when first drawn; freed with the project and after Physics from */
    int handling_tried;          /* it was opened or refused (`handling_why`): not again every frame */
    char handling_why[APP_MSG];
    int handling_each_gear;      /* one shift point per gear instead of one for all */
    int handling_noticed;        /* the session's note about the replays was said */
    double handling_range[CH_COUNT][2];   /* the game's eight cars for each setting, where handling_ranged */
    char handling_ranged[CH_COUNT];
    int handling_curve_lo[CAR_HANDLING_CURVE], handling_curve_hi[CAR_HANDLING_CURVE];   /* the eight cars' torque, point by point: handling_curve_n of them */
    int handling_curve_n;
    int physics_chosen;          /* the row's car was picked: until then the row says «not set» and Copy... is off (nothing is the car's own value there) */
    WorkspaceList workspace_list;  /* the projects in it, scanned when it is set and when the window starts */

    char zip[APP_PATH];          /* the last package built, "" before one */
    char status[APP_MSG];        /* the last thing done, for the window's bottom line */
    char drive_window[24];       /* "X,Y": where the Test drive's game window opens, beside this window (ui_frame sets it every frame); "": the game's own place */
    char open_error[APP_MSG];    /* why the last Open, New or recent could not open its folder, until it is acknowledged (the window says it in a message); "" for none */
} App;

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

/* An app with nothing open: the start screen. `game`, `user` and `generic_art` as for app_open. */
void app_begin(App *a, const char *game, const char *user, const char *generic_art);

/* Opens what `dir` holds, for the folder the command line gave: a track project (it has a project.ini), else a car's kit (a mod.ini and a model/ in it),
 * else a new track project there (app_open). 1 with the app ready, 0 with status naming the fault. */
int app_open_any(App *a, const char *dir, const char *game, const char *user, const char *generic_art);

/* the zip Show folder reveals into `out`: an own track's package, a kit's or a whole track's zip to share of this session (their package holds the CD's files); 0 for none */
int app_zip_to_show(const App *a, char *out, size_t cap);
/* the package an earlier session built, <project>/build/<id>.zip, into a->zip, so Install for testing takes it without another build; "" when there is none */
void app_keep_built_zip(App *a, const char *id);

/* Opens the track project in `dir`, creating its files where they are missing (project_create: `generic_art` is the editor's GENERIC.FAM or NULL).
 * 1 with the app ready, 0 with status naming the fault. */
int app_open(App *a, const char *dir, const char *game, const char *user, const char *generic_art);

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

/* Where the game's files are, for Export original car; also remembered across the projects opened from this window. */
void app_set_export_source(App *a, const ExportSource *src);
/* Makes the kit of the exported car a->export_pick (car_export_kit: the current layout, the migration's own shape) in a folder named for its stem inside `parent` and opens it: the window stays as it was, with
 * open_error saying why, when it cannot. 1 when it is open. */
int app_export_car(App *a, const char *parent);

/* The Masks window (masks are painted elsewhere; Studio shows them). app_mask_scan lists the textures of the open car's file and which have a mask in car_masks/<folder>/ (done when a car opens and after Convert PSD);
 * app_mask_open shows texture `index`'s mask over its texture, app_mask_close lets it go. app_mask_open_by_name takes "topv" or "frnt_lo" (the mask file's name without _mask.png). Each sets the status and mask.error when it refuses. */
void app_mask_scan(App *a);
int app_mask_open(App *a, int index);
int app_mask_open_by_name(App *a, const char *name);
void app_mask_close(App *a);
/* Undo and redo: a track's project (track_undo.h); a car's card edits (car_edit.h) */

/* The objects beside an own track's road (M9; app_scenery.c). A click on the plan at (x, z) metres takes the object within `reach_m` of it, or places one of
 * the chosen picture at that node and side; 0 when neither. The art's pictures are read once an art. */
int app_scenery_click(App *a, double x, double z, double reach_m);
int app_scenery_copy(App *a, int index);
int app_scenery_move(App *a, int index, double x, double z);   /* to the road point nearest (x, z), as far to the side; 0 and unmoved when too far */
void app_scenery_remove(App *a, int index);
const struct TrackTexSet *app_scenery_art(App *a);   /* NULL when the art does not read */
void app_track_pictures_changed(App *a);           /* an own track's art was written: what shows it reads it again */
int app_scenery_pictures(App *a);                    /* the art's picture count, 0 without art */
int app_scenery_models(App *a);                      /* the from-scratch track's own 3D models, the pictures from TRACK_SCENERY_BITMAPS_MAX up */
int app_scenery_has_picture(App *a, int picture);    /* whether an object may name it */
int app_scenery_add_model(App *a);                   /* a->kit_obj as a new model, then the picture to place; 0 with why in the status */
int app_scenery_remove_model(App *a, int picture);    /* an own 3D model taken out (a step to undo); 0 with why in the status while an object shows it */
int app_scenery_note(App *a, char *out, size_t cap); /* 1 with `out` when Build would refuse an object */
int app_scenery_road_note(const App *a, char *out, size_t cap); /* 1 with `out` when an object stands on the road: a warning, Build takes it */
int app_undo(App *a);
int app_redo(App *a);
int app_can_undo(const App *a);
int app_can_redo(const App *a);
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
/* A track's edit taken as one step to undo when it differs from the last (the window calls it when no field is typed in and no point dragged) */
void app_track_commit(App *a);
/* A track's step back (redo: forward); the road is made again from it, the selection kept when its point is still there. 1 when there was one. */
int app_track_undo(App *a, int redo);

/* what belongs to the window, not to what is open, moves to `to` from `from` when one kind replaces another: the recent list, the game lookup, where the game's files are, the settings */
void app_carry_window(App *to, const App *from);

void app_free(App *a);
/* Why Build would refuse the road as it is now, in Build's words, when no red row of Problems says it already: the road not made, or the
 * generator's refusal of nodes that break no red limit. Problems shows it in red before Build. NULL when Build takes the road, or a red node
 * (which Build names first) stops it. After app_recompute. */
const char *app_road_refusal(const App *a);
/* how many rows a track's Problems panel has now (the bar's Check says it, the Library records it); `red` those Build refuses or that make no stage */
int track_problem_total(App *a, int *red);

/* The window's title: "Spirited Drive Studio", then " \xe2\x80\x94 <project's id>" with a project open and " *" when it has unsaved changes (app_modified). */
void app_title(const App *a, char *out, size_t cap);

/* 1 when the open project has unsaved changes: a track's trace is not what trace.json holds, a car's card is not what mod.ini holds (a point moved, added or removed, or the width changed since the last save or open). */
int app_modified(const App *a);

/* Asks for an action. With nothing unsaved it is a->go at once; else a->confirm waits for app_answer, and a->go stays NONE. An action asked for
 * while another waits is dropped. `path` is the folder of APP_ACT_RECENT, or "" . */
void app_ask(App *a, AppAction act, const char *path);

/* The answer to the waiting confirmation: APP_ANSWER_SAVE saves and goes on (if the save fails it stays waiting, with the status saying why),
 * APP_ANSWER_DISCARD goes on without saving, APP_ANSWER_CANCEL drops the action. */
void app_answer(App *a, int answer);
/* the folder picker was closed without a folder: the answer given before it is dropped (the next open asks again) */
void app_pick_cancelled(App *a);

/* Closes the project and opens the one in `dir` (APP_ACT_RECENT, and the folder the Open and New dialogs gave): 1 when it is open. On a failure the
 * project stays as it was, with the status saying why. app_open_project wants a project.ini in the folder; app_new_project wants none (it makes one). */
int app_open_project(App *a, const char *dir);
int app_new_project(App *a, const char *dir);
/* Opens the car in `dir` (a kit's folder: car_project_detect); on a failure the status says what was looked at and what is missing, and the open
 * project stays as it was. */
int app_open_car(App *a, const char *dir);
/* every frame: 1 while an open (opening.async) is being read; once it has ended the project is in `a`, or open_error says why not */
int app_open_poll(App *a);
/* Copies the project at `dir` (project_duplicate) off the window's thread; nothing while something is being opened or copied */
void app_duplicate_start(App *a, const char *dir);
/* what the window says in its middle while a project is being opened or duplicated; NULL for nothing */
const char *app_open_wait(const App *a);
/* Opens a recent folder as the kind it was kept as. */
int app_open_recent(App *a, const char *dir);

/* Keeps the recent projects in `file` (loaded now, with the project that is open put first, saved at every change); "" or NULL keeps none. */
void app_keep_recent(App *a, const char *file);
/* the room what is open belongs to */
AppRoom app_room(const App *a);
/* Closes the project and shows the main menu (nothing open); the window's own things stay (recent list, workspace, game lookup). The caller asked about unsaved changes first (app_ask APP_ACT_MAIN). 1 when it did. */
int app_close_project(App *a);
/* The workspace (workspace.h): the file keeps the choice between runs; with none chosen, or a chosen folder that is gone, it is `default_dir` ("" or NULL: none). */
void app_workspace_keep(App *a, const char *file, const char *default_dir);
/* Before a project is written into the workspace: the default one is made on disk. 1 when it can be written to; 0 with `why` set. */
int app_workspace_ready(App *a, char *why, size_t cap);
/* `dir` becomes the workspace: its cars/ and tracks/ are made when missing, what they hold is listed, the choice is kept. 1 when it did; 0 with the status saying why. */
int app_workspace_set(App *a, const char *dir);
/* Back to the default workspace (File > Workspace > Use the default folder); with no default, no workspace, and the offer to choose one is put aside */
void app_workspace_clear(App *a);
/* the start screen's offer to choose a workspace is put aside */
void app_workspace_put_aside(App *a);
/* 1 when the start screen offers to choose a workspace: none is set and the offer was not put aside */
int app_workspace_offer(const App *a);
/* the folder of the I-th car (kind 0) or track (kind 1) the workspace lists into `out`; 0 when there is none */
int app_workspace_item(const App *a, int kind, int i, char *out, size_t cap);
/* New track with a workspace: the track `name` is made as <workspace>/tracks/<id> (`id` NULL or "" takes the one the name makes) and opened. 0, with the reason in the status and
 * new_track_error and nothing written, when there is no workspace, the name or id is not usable, or that folder exists. */
int app_new_track_named(App *a, const char *name, const char *id);
/* The New project window up on `type` (WIZARD_CAR, WIZARD_TRACK) with `base` chosen (wizard.h), the creators' old errors cleared and Edit tweak's list put away. */
void app_wizard_open(App *a, int mode, int type, int base);
/* Clone from My projects: the workspace's project `from` of `type` (WIZARD_CAR, WIZARD_TRACK) copied under `name` and `id` (made from the name when "") and opened; 0 with clone_error saying why not. */
int app_clone_named(App *a, int type, const char *from, const char *name, const char *id);
/* New car (dep102; app_new_car.c): a kit <workspace>/cars/<id> made from the car `template_word` (one of the eight you drive, viper, 911 ...) by car_new_kit, opened and listed. 1, or 0 with the
 * reason in new_car_error and the status and nothing written, when there is no workspace, the name or id is not usable, that folder exists, or the game's files are not found. A null `id` is made from the name. */
int app_new_car_named(App *a, const char *name, const char *id, const char *template_word);
/* Export original track (app_export_track.c): the CD track `stem` (TR1..TR7: the tracks the editor can build) becomes the track project <workspace>/tracks/<id>, its road (bends, hills, width, banking) taken from
 * the game's TRI, the art Studio's own; opened and listed. 1, or 0 with the reason in export_track_error and the status and nothing written, when there is no workspace, the name or id is not usable, that folder
 * exists, the game's files are not found or the track is too long. A null `id` is made from the name. */
int app_export_original_track(App *a, const char *stem, const char *name, const char *id);
/* A whole clone of the CD track `from` (AL, CL or CY) as a track kit in the workspace, then opens it. 0 with kit_error filled. */
int app_new_track_kit(App *a, const char *from, const char *name, const char *id);
/* the kit at `dir` as the project of `a`, which has nothing open */
int app_kit_into(App *a, const char *dir);
int app_kit_circuit(const App *a);   /* 1 when the open whole track is a circuit (its card's kind): its second road is the rally's */

/* One key of the open whole track's mod.ini set (an empty value leaves it out), when the game takes the card with it: written at once, a->kit_info follows.
 * 0 with why and the card as it was. */
int app_kit_version_set(App *a, const char *version);   /* the card's version= line, for a Zip with a new version; 0 with the status */
int app_kit_card_set(App *a, const char *key, const char *value, char *why, size_t why_cap);

/* An imported track (aw6_import.h): opened to look at, built, driven and installed; its road is not edited. */
int app_import_into(App *a, const char *dir);
int app_import_build(App *a);
int app_import_save(App *a);   /* the card and times as the panel shows them, into project.ini */
/* builds the open kit's package: app_kit_make, then app_kit_built. They are apart for Deliver > Zip, which makes it off the window's thread:
 * app_kit_make touches only the files of `dir` (the stages' masks, then the build; 0 with `why`; how many masks it wrote), app_kit_built what the window shows of it (0 when the card cannot be read).
 * app_import_built is the latter for an import */
int app_kit_build(App *a);
/* a whole track's Check: the piece built in a thread (app_build_async). app_kit_checked keeps what a build said (`why` empty when it was made) for the bar, Problems and the Library. */
void app_kit_check(App *a);
void app_kit_checked(App *a, const char *why);
int app_kit_make(const char *dir, int *masks_written, char *why, size_t why_cap);
int app_kit_built(App *a);
void app_import_built(App *a);
/* Physics from (dep102; app_physics.c): the physics of `word`'s car (car_physics_words) copied into the open car kit's specs/specs.tsv and specs/pdn.tsv, as car_physics_from does. Refused
 * in the status, and nothing written, when the open car is not a kit in the current layout, is one of the game's own, or the files are not there. 1 when copied (the status says how many rows). Build makes the car with them. */
int app_physics_from(App *a, const char *word);
/* the workspace lists read again (after a project was made in it) */
void app_workspace_refresh(App *a);
/* The start screen's Recent list: entry `index` taken out, or every entry of `kind` (RECENT_CAR / RECENT_TRACK); the list file is written again. */
void app_recent_remove(App *a, int index);
void app_recent_clear(App *a, int kind);
/* the folder dialog for a workspace, from the menu or the start screen: it does not ask about unsaved changes (it changes no project) */
void app_workspace_pick(App *a);
/* File > Settings...: the folder dialog for the repo's data/ (main.c), and what it gives: the folder (or the repo whose data/ holds them) when it has car_masks/ and track_light/,
 * kept by app_repo_data_set; else the status says what is missing and nothing changes. 1 when it was kept. */
void app_repo_data_pick(App *a);
/* the chosen game repo (--port-data or File > Settings...) is also the game data the original tracks are added from and the folder the Track light opens on, when Studio has none of its own */
void app_repo_data_apply(App *a);
int app_repo_data_choose(App *a, const char *dir);
/* the open project is one Copy to game repo is for (an original car or track) but the repo folder is not set: the File menu shows the item off, saying so */
int app_repo_copy_unset(const App *a);
/* where the folder dialog `kind` (APP_ACT_NEW, _OPEN, _OPEN_CAR, _EXPORT_PICK, _WORKSPACE_PICK) starts: the workspace's cars/ or tracks/, else the open project's parent, else "" */
void app_dialog_dir(const App *a, AppAction kind, char *out, size_t cap);

/* Computes the road when the trace changed (a no-op otherwise). */
void app_recompute(App *a);
/* the node nearest control point `i`, by its distance along the road (0 with no road) */
int app_nearest_node(const App *a, int i);

/* The Node window shows a node: the one picked in Problems (app_select_node), else the one nearest the selected control point. app_sync_selection
 * follows a change of the selected point; app_select_node makes `node` the shown node and selects the control point nearest it. */
void app_sync_selection(App *a);
void app_select_node(App *a, int node);

/* The node count the road has, or would have: 4 per segment and one more, from its length. */
int app_node_count(const App *a);

/* Says in the status line, when the game's program is not where `game` points (not there), what to do about it: copy both
 * apps to Applications, or give --game. 1 when the game is there. app_install says it too, instead of a failed exec. */
int app_check_game(App *a);
/* the places the game was looked for and the file that remembers a located game (main.c, game_find); kept for the not-found message */
void app_set_game_lookup(App *a, const char *tried, const char *memo);
/* the user located the game: `picked` is its app or its program (game_find_program_of); 1 when it is a file, it is then the game and is remembered; 0 says why in the status */
int app_set_game(App *a, const char *picked);
/* Settings > Sources: keeps the folder of source `which` ("" forgets it). The TNFS CD's is then where Studio reads the game's files from (unless --cd says), when it has them. */
void app_source_set(App *a, int which, const char *dir);
/* Not now on the first start's question about the CD: not asked again. */
void app_cd_put_aside(App *a);
/* 1 while an unsaved road, off-road ground or "races as" would start the track's records anew on an installed copy: those keys are in the piece's print */
int app_records_change(const App *a);
/* 1 when the game's program is there */
int app_game_found(const App *a);

int app_save(App *a);

#include "app_road.h"

#endif
