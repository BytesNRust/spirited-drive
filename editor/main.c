/* tnfs-track-editor: Spirited Drive Studio's window. A top view of a track project's centre line (phase 1a, notes/dep59-track-editor-design.md), or a
 * car project's card, textures and masks (dep59 car editor 1d, read only for now); with nothing open, a start screen.
 *
 *   tnfs-track-editor [PROJECT] [--game PATH] [--user DIR]
 *                     [--frames N] [--save] [--build] [--install] [--select N] [--orbit YAW,PITCH[,DIST]] [--render-scale 1..3] [--big] [--shine on|off] [--soft on|off] [--model-shot OUT.png] [--wheels still|slow|fast] [--edit] [--steps STEP,...] [--set KEY=VALUE] [--ask quit|new|open|opencar] [--shot OUT.png]
 *
 * PROJECT is a folder such as <workspace>/tracks/<id>/ (created with its project.ini and trace.json when missing), or a car's kit folder such as
 * <workspace>/cars/<kit>/ (the workspace: one folder with cars/ and tracks/, --workspace or File > Workspace): a folder with a project.ini is a track, one with a car's mod.ini is a car. The build uses no CD data:
 * the road is made on the generic template and the stage's art is the FAM named by project.ini's art=. --game and --user are for the
 * install (the game's --install; without --user, into the game's own player folder). Without PROJECT the editor shows the start screen, whatever was open
 * last (it is under Recent there); without --game it takes the Spirited Drive app beside it (inside the DMG) or ./tnfs. The options after --frames run headless: N frames, then they are done, and --shot writes the last frame to a PNG; the
 * exit status is 1 when a --save, --build or --install failed. Run it with SDL_VIDEO_DRIVER=dummy and SDL_AUDIO_DRIVER=dummy for a headless
 * run. */
#include "path_expand.h"
#include "app.h"
#include "perf.h"
#include "status_bar.h"
#include "app_select.h"
#include "app_dash.h"
#include "app_sheet.h"
#include "art.h"
#include "build.h"
#include "capture.h"
#include "car_race.h"
#include "game_find.h"
#include "game/sys/data_folder.h"
#include "light_photo.h"
#include "mask_changes.h"
#include "formats/png.h"
#include "idle.h"
#include "steps.h"
#include "ui.h"
#include "window_fit.h"
#include "sound_listen.h"

#include <SDL3/SDL.h>

void shine_draw_set_soft(int on);   // core/raster/shine_draw.h, not included: its View clashes with the editor's
void shine_draw_set_render_scale(int scale);

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef __APPLE__   /* Show in Finder runs `open -R` */
#include <sys/wait.h>
#include <spawn.h>

extern char **environ;
#endif

enum {
    WINDOW_W = WINDOW_LEAST_W,   /* a headless run's window (--frames, --shot): the size the tests' pictures are of */
    WINDOW_H = WINDOW_LEAST_H,
    WINDOW_MIN_W = 640, WINDOW_MIN_H = 400, WINDOW_MAX_W = 3840, WINDOW_MAX_H = 2160,   /* --window's range */
    FRAME_MS = 16,
    STEPS_AFTER = 2,   /* a headless run goes this many frames past its last step: what a click asks for (reveal, go, a dialog) is done on the frame after it */
    LIGHT_WAIT_FRAMES = 20000,   /* a headless Track light run waits this many frames at most for its pictures (5 minutes) */
    TEST_DRIVE_WAIT_MS = 60000   /* --test-drive waits this long for the game's line on the track */
};

#ifndef STUDIO_LIGHT_DIR
#define STUDIO_LIGHT_DIR ""   /* a build with no source tree to tune: --light-dir names the folder */
#endif

typedef struct {
    const char *dir, *game, *user, *shot;
    const char *psd_root;     /* --psd-root DIR: the folder of our PSDs, one folder a car (Convert PSD) */
    const char *wheels;       /* --wheels still|slow|fast: the Model window's Wheels before the first frame (a headless picture shows Slow's first frame) */
    int frames, save, build, install, select;   /* select: a control point to select before the first frame, -1 for none */
    int test_drive;           /* --test-drive: Test drive as the Drive window runs it, until the game's log says whether it took the track; then the game is stopped */
    const char *set[8];      /* --set key=value, a car's field set before the first frame (a headless picture of a problem, a save of a change) */
    int set_count;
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

static int usage(void)
{
    fprintf(stderr, "usage: tnfs-track-editor [PROJECT] [--game PATH] [--user DIR] [--frames N] [--save] [--build] "
                    "[--install] [--select N] [--edit] [--set KEY=VALUE] [--ask quit|new|open|opencar] [--shot OUT.png]\n"
                    "       [--export-car FOLDER [--into PARENT]] [--cd DIR] [--port-data DIR] [--workspace DIR] [--pick FOLDER] [--convert-psd] [--psd-root DIR] [--race-photo [--photo-view] [--night] [--track STEM] [--race-png OUT.png] [--race-off reflections,car_colours,soft_shadow,texture_filter] [--race-scale 1|2] [--race-view follow|cockpit] [--gauge-light 0..5]]\n"
                    "       [--mask NAME] [--paint N] [--view day|night] [--lights head,side,brake,reverse,police] [--night-light PERCENT] [--night-tint R,G,B] [--preview-tex NAME] [--changes] [--card-backdrop FILE.png] [--add-photo FILE.png]...\n"
                    "       [--engine-wav FILE.wav] [--engine-off-wav FILE.wav] [--shift-wav FILE.wav]\n"
                    "       [--test-drive [--race-off ...] [--race-scale 1|2] [--race-weather clear|fog|rain|storm]] [--wheels still|slow|fast] [--window WxH] [--reset-layout] [--light-dir DIR] [--art-dir DIR] [--ask light [--light TRACK:TIME:NODE] [--light-view 0..5] [--light-hud 0|1] [--compare off|before|four]] [--steps STEP,...]\n");
    return 0;
}

/* --race-off's comma list onto a look: 0 when a word is not a switch, or the list is too long to read whole */
static int race_off_apply(const char *list, RaceLook *look)
{
    char words[128];
    const int n = snprintf(words, sizeof words, "%s", list);
    if (n < 0 || (size_t)n >= sizeof words) {
        fprintf(stderr, "--race-off: the list is longer than %zu bytes\n", sizeof words - 1);
        return 0;
    }
    int ok = 1;
    for (char *w = strtok(words, ","); w != NULL; w = strtok(NULL, ",")) {
        if (strcmp(w, "reflections") == 0) look->reflections = 0;
        else if (strcmp(w, "car_colours") == 0) look->car_colours = 0;
        else if (strcmp(w, "soft_shadow") == 0) look->soft_shadow = 0;
        else if (strcmp(w, "texture_filter") == 0) look->texture_filter = 0;
        else {
            fprintf(stderr, "--race-off '%s': reflections, car_colours, soft_shadow or texture_filter (commas, no spaces)\n", w);
            ok = 0;
        }
    }
    return ok;
}

static int parse_args(int argc, char **argv, Options *o)
{
    memset(o, 0, sizeof *o);
    o->select = -1;
    o->light_view = -1;
    o->light_hud = -1;
    o->window_w = 0, o->window_h = 0;
    for (int i = 1; i < argc; ++i) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--game") == 0 && has_value) o->game = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--user") == 0 && has_value) o->user = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--psd-root") == 0 && has_value) o->psd_root = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--shot") == 0 && has_value) o->shot = argv[++i];
        else if (strcmp(argv[i], "--window") == 0 && has_value) {
            char tail = '\0';
            if (sscanf(argv[++i], "%dx%d%c", &o->window_w, &o->window_h, &tail) != 2 || o->window_w < WINDOW_MIN_W || o->window_w > WINDOW_MAX_W ||
                o->window_h < WINDOW_MIN_H || o->window_h > WINDOW_MAX_H) {
                fprintf(stderr, "--window wants WxH, %d..%d by %d..%d: %s\n", WINDOW_MIN_W, WINDOW_MAX_W, WINDOW_MIN_H, WINDOW_MAX_H, argv[i]);
                return 0;
            }
        }
        else if (strcmp(argv[i], "--frames") == 0 && has_value) o->frames = atoi(argv[++i]);
        else if (strcmp(argv[i], "--select") == 0 && has_value) o->select = atoi(argv[++i]);
        else if (strcmp(argv[i], "--ask") == 0 && has_value) {
            const char *what = argv[++i];
            o->ask = strcmp(what, "quit") == 0 ? APP_ACT_QUIT : strcmp(what, "new") == 0 ? APP_ACT_NEW : strcmp(what, "open") == 0 ? APP_ACT_OPEN
                   : strcmp(what, "opencar") == 0 ? APP_ACT_OPEN_CAR : strcmp(what, "light") == 0 ? APP_ACT_OPEN_LIGHT : APP_ACT_NONE;
            if (o->ask == APP_ACT_NONE) return usage();
        } else if (strcmp(argv[i], "--export-car") == 0 && has_value) o->export_car = argv[++i];
        else if (strcmp(argv[i], "--into") == 0 && has_value) o->export_into = argv[++i];
        else if (strcmp(argv[i], "--pick") == 0 && has_value) o->pick = argv[++i];
        else if (strcmp(argv[i], "--convert-psd") == 0) o->convert_psd = 1;
        else if (strcmp(argv[i], "--race-photo") == 0) o->race_photo = 1;
        else if (strcmp(argv[i], "--photo-view") == 0) o->photo_view = 1;
        else if (strcmp(argv[i], "--night") == 0) o->night = 1;
        else if (strcmp(argv[i], "--orbit") == 0 && has_value) o->orbit = argv[++i];
        else if (strcmp(argv[i], "--big") == 0) o->big = 1;
        else if (strcmp(argv[i], "--render-scale") == 0 && has_value) o->render_scale = atoi(argv[++i]);
        else if (strcmp(argv[i], "--engine-wav") == 0 && has_value) o->sound_wav[APP_SOUND_ENGINE] = argv[++i];
        else if (strcmp(argv[i], "--engine-off-wav") == 0 && has_value) o->sound_wav[APP_SOUND_ENGINE_OFF] = argv[++i];
        else if (strcmp(argv[i], "--shift-wav") == 0 && has_value) o->sound_wav[APP_SOUND_SHIFT] = argv[++i];
        else if (strcmp(argv[i], "--add-photo") == 0 && has_value && o->add_photo_count < 8) o->add_photo[o->add_photo_count++] = argv[++i];
        else if (strcmp(argv[i], "--card-backdrop") == 0 && has_value) o->card_backdrop = argv[++i];
        else if (strcmp(argv[i], "--shine") == 0 && has_value) o->shine = argv[++i];
        else if (strcmp(argv[i], "--soft") == 0 && has_value) o->soft = argv[++i];
        else if (strcmp(argv[i], "--model-shot") == 0 && has_value) o->model_shot = argv[++i];
        else if (strcmp(argv[i], "--wheels") == 0 && has_value) o->wheels = argv[++i];
        else if (strcmp(argv[i], "--track") == 0 && has_value) o->track = argv[++i];
        else if (strcmp(argv[i], "--race-png") == 0 && has_value) o->race_png = argv[++i];
        else if (strcmp(argv[i], "--race-off") == 0 && has_value) o->race_off = argv[++i];
        else if (strcmp(argv[i], "--race-scale") == 0 && has_value) {
            const char *v = argv[++i];
            if (strcmp(v, "1") != 0 && strcmp(v, "2") != 0) return usage();   /* 1 (640x480) or 2 (1280x960), nothing else */
            o->race_scale = v[0] - '0';
        }
        else if (strcmp(argv[i], "--race-weather") == 0 && has_value) {
            const char *v = argv[++i];
            for (int w = 0; w < RACE_WEATHERS && o->race_weather == 0; ++w)
                if (strcasecmp(v, car_race_weather_name(w)) == 0) o->race_weather = w + 1;
            if (o->race_weather == 0) return usage();   /* clear, fog, rain or storm */
        }
        else if (strcmp(argv[i], "--light-dir") == 0 && has_value) o->light_dir = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--art-dir") == 0 && has_value) o->art_dir = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--light") == 0 && has_value) o->light_pick = argv[++i];
        else if (strcmp(argv[i], "--light-hud") == 0 && has_value) {
            const char *v = argv[++i];
            if ((v[0] != '0' && v[0] != '1') || v[1] != '\0') return usage();
            o->light_hud = v[0] - '0';
        }
        else if (strcmp(argv[i], "--light-view") == 0 && has_value) {
            const char *v = argv[++i];
            if (v[0] < '0' || v[0] > '0' + LIGHT_VIEWS - 1 || v[1] != '\0') return usage();
            o->light_view = v[0] - '0';
        }
        else if (strcmp(argv[i], "--race-view") == 0 && has_value) {
            const char *v = argv[++i];
            if (strcmp(v, "follow") != 0 && strcmp(v, "cockpit") != 0) return usage();
            o->race_cockpit = strcmp(v, "cockpit") == 0;
        }
        else if (strcmp(argv[i], "--gauge-light") == 0 && has_value) {
            const char *v = argv[++i];
            if (v[0] < '0' || v[0] > '5' || v[1] != '\0') return usage();   /* 0..5: the game's gauge_light */
            o->gauge_light = v[0] - '0' + 1;
        }
        else if (strcmp(argv[i], "--compare") == 0 && has_value) {
            o->light_compare = argv[++i];
            if (strcmp(o->light_compare, "off") != 0 && strcmp(o->light_compare, "before") != 0 && strcmp(o->light_compare, "four") != 0) return usage();
        }
        else if (strcmp(argv[i], "--cd") == 0 && has_value) o->cd = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--port-data") == 0 && has_value) o->port_data = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--workspace") == 0 && has_value) o->workspace = path_expand_arg(argv[++i]);
        else if (strcmp(argv[i], "--set") == 0 && has_value && o->set_count < 8) o->set[o->set_count++] = argv[++i];
        else if (strcmp(argv[i], "--changes") == 0) o->changes = 1;
        else if (strcmp(argv[i], "--paint") == 0 && has_value) o->preview_paint = atoi(argv[++i]);
        else if (strcmp(argv[i], "--view") == 0 && has_value) o->view = argv[++i];
        else if (strcmp(argv[i], "--preview-tex") == 0 && has_value) o->preview_tex = argv[++i];
        else if (strcmp(argv[i], "--lights") == 0 && has_value) o->lights = argv[++i];
        else if (strcmp(argv[i], "--night-light") == 0 && has_value) o->night_light = atoi(argv[++i]);
        else if (strcmp(argv[i], "--night-tint") == 0 && has_value) o->night_tint = argv[++i];
        else if (strcmp(argv[i], "--mask") == 0 && has_value) o->mask = argv[++i];
        else if (strcmp(argv[i], "--reset-layout") == 0) o->reset_layout = 1;
        else if (strcmp(argv[i], "--edit") == 0) o->edit = 1;
        else if (strcmp(argv[i], "--steps") == 0 && has_value) o->steps = argv[++i];
        else if (strcmp(argv[i], "--save") == 0) o->save = 1;
        else if (strcmp(argv[i], "--build") == 0) o->build = 1;
        else if (strcmp(argv[i], "--install") == 0) o->install = 1;
        else if (strcmp(argv[i], "--test-drive") == 0) o->test_drive = 1;
        else if (argv[i][0] != '-' && o->dir == NULL) o->dir = argv[i];
        else return usage();
    }
    RaceLook check = car_race_look_default();
    if ((o->race_off != NULL || o->race_scale != 0 || o->race_weather != 0) && !o->race_photo && !o->test_drive) return usage();   /* the Race look is a Race photo's or a test drive's */
    if ((o->race_cockpit || o->gauge_light != 0) && !o->race_photo) return usage();   /* the dash view is a photo's: a test drive has its own camera */
    if (o->race_off != NULL && !race_off_apply(o->race_off, &check)) return usage();
    if (o->wheels != NULL && strcmp(o->wheels, "still") != 0 && strcmp(o->wheels, "slow") != 0 && strcmp(o->wheels, "fast") != 0) return usage();   /* --wheels still|slow|fast */
    return 1;
}

/* the finder's questions to the file system and the system */
static int sdl_is_file(const char *path, void *ctx)
{
    (void)ctx;
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

#if defined(__APPLE__)
/* the game's app wherever Launch Services knows it by its bundle identifier (renamed, moved, on another volume) */
static int mdfind_game(char *app, size_t cap, void *ctx)
{
    (void)ctx;
    FILE *p = popen("/usr/bin/mdfind \"kMDItemCFBundleIdentifier == '" GAME_FIND_BUNDLE_ID "'\" 2>/dev/null", "r");
    if (p == NULL) return 0;
    const int got = fgets(app, (int)cap, p) != NULL;
    pclose(p);
    if (!got) return 0;
    app[strcspn(app, "\r\n")] = '\0';
    return app[0] != '\0';
}
#endif

static int path_has_dir(const char *dir, const char *sub)
{
    char probe[APP_PATH + 32];
    struct stat st;
    return dir[0] != '\0' && snprintf(probe, sizeof probe, "%s/%s", dir, sub) < (int)sizeof probe && stat(probe, &st) == 0 && S_ISDIR(st.st_mode);
}

/* The game's program, when --game is not given: the one the user located, the app beside this one (the DMG's "Spirited Drive.app" next to
 * "Spirited Drive Studio.app", in the Applications folder or anywhere both were dragged), /Applications, ~/Applications, the app the system knows
 * by its bundle id, else ./tnfs as a build tree has it (game_find.h). `tried` gets every place; `memo` is the file the located game is kept in. */
/* The player's documents folder, with a trailing slash; NULL when the system has none. TNFS_STUDIO_DOCUMENTS is a test's own: the real one is never written by a test. */
static const char *documents_dir(void)
{
    static char own[GAME_FIND_PATH];
    const char *given = getenv("TNFS_STUDIO_DOCUMENTS");
    if (given != NULL && given[0] != '\0' && snprintf(own, sizeof own, "%s/", given) < (int)sizeof own) return own;
    return SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
}

static int default_game(char *out, size_t cap, char *tried, size_t tried_cap, char *memo, size_t memo_cap)
{
    const char *docs = documents_dir();
    memo[0] = '\0';
    char remembered[GAME_FIND_PATH] = "";
    if (docs != NULL && snprintf(memo, memo_cap, "%sSpirited Drive Studio/game.txt", docs) < (int)memo_cap) {
        FILE *f = fopen(memo, "rb");
        if (f != NULL) {
            if (fgets(remembered, sizeof remembered, f) != NULL) remembered[strcspn(remembered, "\r\n")] = '\0';
            fclose(f);
        }
    }
    const char *search = getenv("TNFS_STUDIO_GAME_SEARCH");   /* "off": a test that needs the game not to be found, whatever is installed on the machine */
    if (search != NULL && strcmp(search, "off") == 0) return out[0] = '\0', snprintf(tried, tried_cap, "(the search is off: TNFS_STUDIO_GAME_SEARCH)"), 0;
    GameFinder finder = { .base = SDL_GetBasePath(), .home = SDL_GetUserFolder(SDL_FOLDER_HOME), .remembered = remembered, .is_file = sdl_is_file };
#if defined(_WIN32)
    finder.local_appdata = getenv("LOCALAPPDATA");
    finder.program_files = getenv("ProgramFiles");
#elif defined(__linux__)
    finder.deb = 1;
#endif
#if defined(__APPLE__)
    finder.by_bundle_id = mdfind_game;
#endif
    return game_find(&finder, out, cap, tried, tried_cap);
}

/* the window's own events: closing it asks to quit (app_ask: always asked, and with unsaved changes the Save question); Escape never quits: it is Cancel on a question, and lets
 * the selected points go on a track */
static void window_event(App *a, const SDL_Event *ev)
{
    if (ev->type == SDL_EVENT_QUIT) {
        app_ask(a, APP_ACT_QUIT, "");
    } else if (ev->type == SDL_EVENT_WINDOW_FOCUS_GAINED && a->kind == APP_KIND_NONE) {
        app_workspace_refresh(a);   /* back from the Finder: what was copied into the workspace meanwhile is listed */
    } else if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.key == SDLK_ESCAPE && !ev->key.repeat) {
        if (a->confirm != APP_ACT_NONE) app_answer(a, APP_ANSWER_CANCEL);
        else if (ui_popup_open()) return;   /* with a menu open Escape closes the menu, nothing more */
        else if (a->kind == APP_KIND_TRACK && app_sel_count(a) > 0) app_sel_clear(a);   /* several points (or one) selected: Escape lets them go */
    }
}

/* The native folder dialog (SDL3's: the system's own) is asynchronous and its callback may come from another thread: it leaves the folder here,
 * and the main loop takes it. */
typedef struct {
    SDL_Mutex *lock;
    int open;                /* a dialog is on screen */
    int ready;               /* it was answered: `path` is the folder, "" when it was cancelled */
    AppAction kind;          /* APP_ACT_NEW, APP_ACT_OPEN, APP_ACT_OPEN_CAR, APP_ACT_LIGHT_PICK or APP_ACT_WORKSPACE_PICK (folders); APP_ACT_BACKDROP_PICK (a PNG file) */
    char path[APP_PATH];
} Dialog;

static Dialog g_dialog;

static void SDLCALL dialog_done(void *userdata, const char *const *list, int filter)
{
    Dialog *d = userdata;
    (void)filter;
    SDL_LockMutex(d->lock);
    snprintf(d->path, sizeof d->path, "%s", list != NULL && list[0] != NULL ? list[0] : "");
    d->ready = 1;
    d->open = 0;
    SDL_UnlockMutex(d->lock);
}

/* Shows the dialog for what `kind` asks, starting where the project that is open lives (its folder's parent). */
static void dialog_start(SDL_Window *win, App *a, AppAction kind)
{
    if (g_dialog.lock == NULL) g_dialog.lock = SDL_CreateMutex();
    if (g_dialog.lock == NULL || g_dialog.open) return;
    char where[APP_PATH];
    if (kind == APP_ACT_LIGHT_PICK) {   /* beside the light folder's own parent */
        snprintf(where, sizeof where, "%s", a->light_dir);
        char *slash = strrchr(where, '/');
        if (slash != NULL && slash != where) *slash = '\0';
    } else app_dialog_dir(a, kind, where, sizeof where);   /* the workspace's cars/ or tracks/, else the open project's parent, else "": the system's own place */
    g_dialog.open = 1;
    g_dialog.ready = 0;
    g_dialog.kind = kind;
    SDL_ShowOpenFolderDialog(dialog_done, &g_dialog, win, where[0] != '\0' ? where : NULL, false);
}

/* The file dialog for a PNG picture (the card photo's backdrop, or a showcase photo: `kind`), starting beside the picture already chosen, else where the open car lives */
static void file_dialog_start(SDL_Window *win, const App *a, const char *from, AppAction kind)
{
    if (g_dialog.lock == NULL) g_dialog.lock = SDL_CreateMutex();
    if (g_dialog.lock == NULL || g_dialog.open) return;
    static const SDL_DialogFileFilter PNG_FILES[] = { { "PNG pictures", "png" } }, WAV_FILES[] = { { "WAV sounds", "wav" } };
    char where[APP_PATH];
    snprintf(where, sizeof where, "%s", from[0] != '\0' ? from : a->dir);
    char *slash = strrchr(where, '/');
    if (from[0] != '\0' && slash != NULL && slash != where) *slash = '\0';
    g_dialog.open = 1;
    g_dialog.ready = 0;
    g_dialog.kind = kind;
    SDL_ShowOpenFileDialog(dialog_done, &g_dialog, win, app_act_picks_sound(kind) ? WAV_FILES : PNG_FILES, 1, where[0] != '\0' ? where : NULL, false);
}

/* The picker of Import a model: an OBJ file, or the textures folder (`kind` says which), starting beside the path already chosen */
static void import_dialog_start(SDL_Window *win, const char *from, AppAction kind)
{
    if (g_dialog.lock == NULL) g_dialog.lock = SDL_CreateMutex();
    if (g_dialog.lock == NULL || g_dialog.open) return;
    static const SDL_DialogFileFilter OBJ_FILES[] = { { "OBJ models", "obj" } }, PICTURES[] = { { "PNG pictures", "png" } };
    char where[APP_PATH];
    snprintf(where, sizeof where, "%s", from);
    char *slash = strrchr(where, '/');
    if (slash != NULL && slash != where) *slash = '\0';
    g_dialog.open = 1;
    g_dialog.ready = 0;
    g_dialog.kind = kind;
    if (kind == APP_ACT_IMPORT_TEXTURES_PICK) SDL_ShowOpenFolderDialog(dialog_done, &g_dialog, win, where[0] != '\0' ? where : NULL, false);
    else SDL_ShowOpenFileDialog(dialog_done, &g_dialog, win, kind == APP_ACT_IMPORT_PNG_PICK || kind == APP_ACT_IMPORT_WHEEL_PICK ? PICTURES : OBJ_FILES, 1, where[0] != '\0' ? where : NULL, false);
}

/* what to do with an action that is ready to go (confirmed, or nothing was unsaved); 1 to quit */
static int run_go(SDL_Window *win, App *a)
{
    const AppAction act = a->go;
    char path[APP_PATH];
    snprintf(path, sizeof path, "%s", a->go_path);
    a->go = APP_ACT_NONE;
    if (act == APP_ACT_QUIT) return 1;
    if (act == APP_ACT_NEW && a->workspace[0] != '\0') app_wizard_open(a, WIZARD_NEW, WIZARD_TRACK, 0);   /* a workspace: only a name is asked for */
    else if (act == APP_ACT_EXPORT_TRACK) app_wizard_open(a, WIZARD_CLONE, WIZARD_TRACK, 0);
    else if (act == APP_ACT_NEW_CAR) app_wizard_open(a, WIZARD_CLONE, WIZARD_CAR, 0);
    else if (act == APP_ACT_NEW || act == APP_ACT_OPEN || act == APP_ACT_OPEN_CAR || act == APP_ACT_LIGHT_PICK || act == APP_ACT_WORKSPACE_PICK || act == APP_ACT_REPO_PICK) dialog_start(win, a, act);
    else if (act == APP_ACT_RECENT) app_open_recent(a, path);
    else if (act == APP_ACT_OPEN_AT) app_open_project(a, path);
    else if (act == APP_ACT_OPEN_CAR_AT) app_open_car(a, path);
    else if (act == APP_ACT_OPEN_LIGHT) app_open_light(a);
    else if (act == APP_ACT_LIGHT_AT) app_light_revert(a), app_light_set_folder(a, path);   /* asked about unsaved changes first: what is left is to be dropped */
    else if (act == APP_ACT_NEW_AT) app_new_project(a, path);
    else if (act == APP_ACT_MAIN) app_close_project(a);
    return 0;
}

/* the folder the dialog gave, when it did: the project is opened (or made) in it; a cancelled dialog changes nothing */
/* a->reveal in the Finder: a folder opened, a file shown selected in its folder (`open -R`, no shell; elsewhere its folder opened) */
static void reveal(App *a)
{
    char path[APP_PATH], url[APP_PATH * 3];
    snprintf(path, sizeof path, "%s", a->reveal);
    struct stat st;
    const int file = stat(path, &st) == 0 && S_ISREG(st.st_mode);
#ifdef __APPLE__
    if (file) {
        char *argv[] = {(char *)"open", (char *)"-R", path, NULL};
        pid_t pid;
        int status = 0;
        const int rc = posix_spawnp(&pid, "open", NULL, NULL, argv, environ);
        if (rc != 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
            snprintf(a->status, sizeof a->status, "cannot show %s in the Finder", path);
        return;
    }
#endif
    if (file) {
        char *slash = strrchr(path, '/');
        if (slash != NULL) *slash = '\0';
    }
    if (car_export_file_url(path, url, sizeof url) && !SDL_OpenURL(url)) snprintf(a->status, sizeof a->status, "cannot open %s: %s", path, SDL_GetError());
}

static void take_dialog(App *a)
{
    if (g_dialog.lock == NULL) return;
    char path[APP_PATH] = "";
    AppAction kind = APP_ACT_NONE;
    int answered = 0;
    SDL_LockMutex(g_dialog.lock);
    if (g_dialog.ready) {
        answered = 1;
        g_dialog.ready = 0;
        kind = g_dialog.kind;
        snprintf(path, sizeof path, "%s", g_dialog.path);
    }
    SDL_UnlockMutex(g_dialog.lock);
    if (path[0] == '\0') {
        if (answered) app_pick_cancelled(a);   /* a cancelled picker: the answer given before it is dropped */
        return;
    }
    if (kind == APP_ACT_PHOTO_PICK) {   /* a showcase photo: copied into the car's folder, named on the card (an undo step); no question */
        app_add_photo(a, path);
        return;
    }
    if (app_act_picks_sound(kind)) {   /* a sound of the car's own: copied into its folder */
        app_engine_add(a, path, (int)(kind - APP_ACT_ENGINE_PICK));
        return;
    }
    if (kind == APP_ACT_SHOT_PICK) {   /* a catalogue picture's path */
        if (a->catalogue.picking > 0) snprintf(a->catalogue.shot[a->catalogue.picking - 1], sizeof a->catalogue.shot[0], "%s", path);
        return;
    }
    if (kind == APP_ACT_BACKDROP_PICK) {   /* a picture for the card photo: nothing in the project changes, no question */
        ui_card_backdrop_file(path);
        return;
    }
    if (kind == APP_ACT_IMPORT_OBJ_PICK || kind == APP_ACT_IMPORT_LOW_PICK || kind == APP_ACT_IMPORT_TEXTURES_PICK ||
        kind == APP_ACT_IMPORT_PNG_PICK || kind == APP_ACT_IMPORT_WHEEL_PICK) {   /* a path for the fields of Import a model and the texture windows */
        char *to = kind == APP_ACT_IMPORT_OBJ_PICK ? a->import_obj : kind == APP_ACT_IMPORT_LOW_PICK ? a->import_low : kind == APP_ACT_IMPORT_PNG_PICK ? a->tex_png : kind == APP_ACT_IMPORT_WHEEL_PICK ? a->wheel_png : a->import_textures;
        snprintf(to, sizeof a->import_obj, "%s", path);
        return;
    }
    if (kind == APP_ACT_KIT_OBJ_PICK) {   /* the path for the Scenery step's field */
        snprintf(a->kit_obj, sizeof a->kit_obj, "%s", path);
        return;
    }
    if (kind == APP_ACT_REPO_PICK) {   /* a setting, no project: no question */
        app_repo_data_choose(a, path);
        return;
    }
    if (kind == APP_ACT_WORKSPACE_PICK) {   /* it changes no project: no question about unsaved changes */
        app_workspace_set(a, path);
        return;
    }
    app_ask(a, kind == APP_ACT_NEW ? APP_ACT_NEW_AT : kind == APP_ACT_OPEN_CAR ? APP_ACT_OPEN_CAR_AT
                : kind == APP_ACT_LIGHT_PICK ? APP_ACT_LIGHT_AT : APP_ACT_OPEN_AT, path);   /* through the same question: what is on screen may have changed while the dialog was up */
}

/* the car of Export original car whose masks folder is `folder` (any case) chosen; 0 when there is none */
static int pick_car(App *a, const char *folder)
{
    for (int i = 0; car_export_car(i) != NULL; ++i)
        if (strcasecmp(car_export_car(i)->folder, folder) == 0) return a->export_pick = i, 1;
    return 0;
}

/* the window's title as the app has it (the project and its unsaved mark), set when it changes */
static void set_title(SDL_Window *win, const App *a)
{
    char title[APP_PATH + 64];
    app_title(a, title, sizeof title);
    if (strcmp(title, SDL_GetWindowTitle(win)) != 0) SDL_SetWindowTitle(win, title);
}

/* --install: the window's Install, waited for; the installer's own output ("installed <id> <version>") goes to stdout as the game prints it. 1 when it installed. */
static int install_waited(App *a)
{
    int made = app_install(a);
    while (made && app_install_poll(a)) SDL_Delay(20);
    if (made && a->install.run.log != NULL) fputs(a->install.run.log, stdout);
    return made && a->install.ok;
}

/* --test-drive: the Drive window's button, waited for until the game's log has the track's line (printed), then the game is stopped. 1 when it took the track. */
static int test_drive(App *a, const Options *o)
{
    if (o->race_off != NULL) (void)race_off_apply(o->race_off, &a->race_look);   /* checked whole in parse_args */
    if (o->race_scale != 0) a->race_look.scale = o->race_scale;
        if (o->race_weather != 0) a->race_look.weather = o->race_weather - 1;
    int made = app_test_drive(a);
    for (int i = 0; made && car_race_installing(&a->race) && i < TEST_DRIVE_WAIT_MS / 20 && app_race_poll(a); ++i) SDL_Delay(20);   /* the install first, */
    for (int i = 0; made && i < TEST_DRIVE_WAIT_MS / 20 && a->race.piece_track == 0 && app_race_poll(a); ++i) SDL_Delay(20);   /* then the game's line */
    if (made) {
        if (a->race.piece_line[0] != '\0') fprintf(stdout, "%s\n", a->race.piece_line);
        app_race_stop(a);
        while (app_race_poll(a)) SDL_Delay(20);
        made = a->race.piece_track > 0;
    }
    fprintf(made ? stdout : stderr, "%s\n", a->status);
    return made;
}

/* the actions asked for on the command line, once, before the first frame; 1 when all of them went */
static int run_requested(App *a, const Options *o)
{
    int ok = 1;
    if (o->frames > 0) while (app_car_build_poll(a)) SDL_Delay(5);   /* a headless run waits for the kit to be built: its pictures show the car */
    if (o->save) ok &= app_save(a);
    if (o->build) {
        ok &= app_build(a);
        if (ok && app_car_building(a)) {   /* a car kit builds in a thread: wait for it, then say how it ended */
            while (app_car_build_poll(a)) SDL_Delay(5);
            ok &= a->car_build.ok;
        }
    }
    if (o->install) ok &= install_waited(a);
    if (o->save || o->build || o->install) fprintf(stdout, "%s\n", a->status);
    if (o->test_drive) ok &= test_drive(a, o);
    if (o->export_car != NULL) {   /* --export-car: the kit is made in --into and opened */
        const int made = pick_car(a, o->export_car) && o->export_into != NULL && app_export_car(a, o->export_into);
        if (!made && a->status[0] == '\0') snprintf(a->status, sizeof a->status, "--export-car %s needs a car of the list and --into PARENT", o->export_car);
        fprintf(made ? stdout : stderr, "%s\n", a->status);
        ok &= made;
        if (made && o->frames > 0) while (app_car_build_poll(a)) SDL_Delay(5);   /* the exported kit is built as it opens */
    }
    if (o->changes) {   /* the masks against the game's, headless */
        const ExportCar *car = car_race_original_of(&a->car);
        char project[APP_PATH], game[APP_PATH], why[256], text[4096];
        MaskChanges *changes = malloc(sizeof *changes);
        int done = a->kind == APP_KIND_CAR && car != NULL && changes != NULL;
        if (done) {
            car_project_masks_dir(&a->car, project, sizeof project);
            snprintf(game, sizeof game, "%s/car_masks/%s", a->export_src.data, car->folder);
            done = (car->model == EXPORT_WARRIOR_MODEL ? mask_changes_compare_first : mask_changes_compare)(project, game, changes, why, sizeof why);
        } else {
            snprintf(why, sizeof why, "--changes needs an open car of the game");
        }
        if (done) mask_changes_text(changes, car->folder, text, sizeof text);
        fprintf(done ? stdout : stderr, "%s", done ? text : why);
        if (!done) fputc('\n', stderr);
        free(changes);
        ok &= done;
    }
    if (o->preview_paint > 0) a->preview_paint = o->preview_paint - 1;
    if (o->view != NULL) {
        if (strcmp(o->view, "night") == 0) a->night.night = 1;
        else if (strcmp(o->view, "day") != 0) fprintf(stderr, "--view %s: day or night\n", o->view);
    }
    if (o->lights != NULL) {   /* the lamps named are on, the others off */
        a->night.lights = a->night.brake = a->night.reverse = a->night.police = 0;
        char list[160];
        snprintf(list, sizeof list, "%s", o->lights);
        for (char *w = strtok(list, ","); w != NULL; w = strtok(NULL, ",")) {
            if (strcmp(w, "head") == 0 || strcmp(w, "side") == 0) a->night.lights = 1;
            else if (strcmp(w, "brake") == 0) a->night.brake = 1;
            else if (strcmp(w, "reverse") == 0) a->night.reverse = 1;
            else if (strcmp(w, "police") == 0) a->night.police = 1;
            else if (strcmp(w, "none") != 0) fprintf(stderr, "--lights %s: head, side, brake, reverse, police or none\n", w);
        }
    }
    if (o->preview_tex != NULL) snprintf(a->preview_focus, sizeof a->preview_focus, "%.4s", o->preview_tex);
    if (o->night_light > 0) a->night.light = o->night_light < NIGHT_LIGHT_MIN ? NIGHT_LIGHT_MIN : o->night_light > NIGHT_LIGHT_MAX ? NIGHT_LIGHT_MAX : o->night_light;
    if (o->night_tint != NULL) {
        float t[3];
        if (sscanf(o->night_tint, "%f,%f,%f", &t[0], &t[1], &t[2]) != 3 || t[0] < 0 || t[1] < 0 || t[2] < 0 || t[0] > 1 || t[1] > 1 || t[2] > 1)
            fprintf(stderr, "--night-tint %s: R,G,B, each 0 to 1 expected\n", o->night_tint);
        else
            for (int i = 0; i < 3; ++i) a->night.tint[i] = t[i];
    }
    if (o->mask != NULL) {   /* the mask view, headless: the mask is opened */
        int done = app_mask_open_by_name(a, o->mask);
        if (!done && a->mask.error[0] != '\0') snprintf(a->status, sizeof a->status, "%s", a->mask.error);
        fprintf(done ? stdout : stderr, "%s\n", a->status);
        ok &= done;
    }
    if (o->convert_psd) {   /* Convert PSD as the Masks button runs it, waited for */
        int done = app_psd_start(a);
        while (done && app_psd_poll(a)) SDL_Delay(20);
        done = done && a->psd.ok;
        fprintf(done ? stdout : stderr, "%s\n", a->status);
        ok &= done;
    }
    if (o->race_photo) {   /* Race photo, headless: the game is run and waited for, the picture is in the Race window */
        if (o->track != NULL && car_race_track_find(o->track) >= 0) a->race_track = car_race_track_find(o->track);
        a->race_night = o->night;
        if (o->race_off != NULL) (void)race_off_apply(o->race_off, &a->race_look);   /* checked whole in parse_args */
        if (o->race_scale != 0) a->race_look.scale = o->race_scale;
        if (o->race_weather != 0) a->race_look.weather = o->race_weather - 1;
        a->race_look.cockpit = o->race_cockpit;
        if (o->gauge_light != 0) a->race_look.gauge_set = 1, a->race_look.gauge_light = o->gauge_light - 1;
        int made = app_race(a, 1);
        while (made && app_race_poll(a)) SDL_Delay(20);
        a->photo_view_open = o->photo_view;
        made = made && a->race.ok;
        if (made && o->race_png != NULL) {
            uint8_t *png = NULL;
            size_t len = 0;
            FILE *f = NULL;
            made = png_write_rgba_fast(a->race.photo, (uint32_t)a->race.photo_w, (uint32_t)a->race.photo_h, &png, &len) == PNG_OK && (f = fopen(o->race_png, "wb")) != NULL &&
                   fwrite(png, 1, len, f) == len;
            if (f != NULL) fclose(f);
            free(png);
            if (!made) snprintf(a->status, sizeof a->status, "cannot write %s", o->race_png);
        }
        fprintf(made ? stdout : stderr, "%s\n", a->status);
        ok &= made;
    }
    return ok;
}

/* The pause between two frames. A headless run takes the precise one: macOS stretches a plain 16 ms sleep to 50-90 ms on CI's runners, which was most of a Studio test's time. The
 * frames stay FRAME_MS apart, so what the steps count in frames lasts as long by the clock. A user's window keeps the plain sleep (the precise one spins at its end). */
static void frame_pause(int headless)
{
    if (headless) SDL_DelayPrecise((Uint64)FRAME_MS * SDL_NS_PER_MS);
    else SDL_Delay(FRAME_MS);
}

static int run(App *a, const Options *o)
{
    if (o->shot != NULL) SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    int window_w = o->window_w, window_h = o->window_h;
    if (window_w == 0) {   /* the default: a headless run keeps its pictures' size, a normal run takes what the main display leaves (menu bar and Dock out) */
        SDL_Rect usable = { 0, 0, 0, 0 };
        if (o->frames > 0 || o->shot != NULL || !SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) window_w = WINDOW_W, window_h = WINDOW_H;
        else window_fit(usable.w, usable.h, &window_w, &window_h);
    }
    SDL_Window *win = SDL_CreateWindow("Spirited Drive Studio", window_w, window_h, SDL_WINDOW_RESIZABLE);
    SDL_Renderer *ren = win != NULL ? SDL_CreateRenderer(win, NULL) : NULL;
    if (ren == NULL) {
        fprintf(stderr, "SDL window: %s\n", SDL_GetError());
        if (win != NULL) SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    char ui_why[APP_MSG];
    char ini[APP_PATH] = "";
    if (o->user == NULL && o->frames == 0) {   /* a normal run without --user keeps its layout in the editor's own folder */
        const char *pref = SDL_GetPrefPath(NULL, "spirited-drive-studio");
        if (pref != NULL) snprintf(ini, sizeof ini, "%strack-editor.ini", pref);
    } else if (o->user != NULL) {   /* the window's layout is kept in the player folder, made when it is not there yet */
        const int n = snprintf(ini, sizeof ini, "%s/track-editor.ini", o->user);
        if (n < 0 || (size_t)n >= sizeof ini || !SDL_CreateDirectory(o->user)) {
            fprintf(stderr, "cannot keep the layout in %s: %s\n", o->user, SDL_GetError());
            ini[0] = '\0';
        }
    }
    if (!ui_open(win, ren, ini[0] != '\0' ? ini : NULL, ui_why, sizeof ui_why)) {
        fprintf(stderr, "%s\n", ui_why);
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    if (o->steps != NULL) ui_double_click_by_frames();
    ui_window_default(window_w, window_h);
    if (o->reset_layout) ui_reset_layout();
    if (o->card_backdrop != NULL) ui_card_backdrop_file(o->card_backdrop);
    if (o->orbit != NULL) {
        double yaw = 0, pitch = 0;
        int dist = 0;
        if (sscanf(o->orbit, "%lf,%lf,%d", &yaw, &pitch, &dist) < 2) {
            fprintf(stderr, "--orbit %s: YAW,PITCH[,DIST] expected\n", o->orbit);
            ui_close();
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 0;   /* a run that did not go */
        }
        ui_model_orbit(yaw, pitch, dist);
    }
    if (o->render_scale > 0) ui_model_render_scale(o->render_scale);
    if (o->big) ui_model_big(1);
    if (o->shine != NULL) {
        if (strcmp(o->shine, "on") != 0 && strcmp(o->shine, "off") != 0) {
            fprintf(stderr, "--shine %s: on or off expected\n", o->shine);
            ui_close();
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 0;   /* a run that did not go */
        }
        ui_model_shine(strcmp(o->shine, "on") == 0);
    }
    if (o->soft != NULL) {
        if (strcmp(o->soft, "on") != 0 && strcmp(o->soft, "off") != 0) {
            fprintf(stderr, "--soft %s: on or off expected\n", o->soft);
            ui_close();
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 0;   /* a run that did not go */
        }
        ui_model_soft(strcmp(o->soft, "on") == 0);
    }
    if (o->wheels != NULL) {   /* the Model's Wheels, as chosen in its window */
        a->model_wheels = strcmp(o->wheels, "fast") == 0 ? 2 : strcmp(o->wheels, "slow") == 0 ? 1 : 0;
        a->model_wheels_fixed = o->frames > 0;   /* Slow: its first frame, the same picture every run */
    }
    if (a->kind == APP_KIND_TRACK && o->select >= 0 && o->select < a->trace.count) a->selected = o->select;   /* for a headless picture of the Node window */
    for (int i = 0; i < o->set_count; ++i) {   /* a car's fields, as typed */
        if (a->kind != APP_KIND_CAR || !car_edit_set_by_text(&a->edit, o->set[i])) {
            fprintf(stderr, "--set %s: not a field of the open car's card\n", o->set[i]);
            ui_close();
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 0;   /* a run that did not go */
        }
    }
    for (int k = 0; k < APP_SOUNDS; ++k) {   /* the car's own sounds, as Choose... does it: under load first */
        static const char *const OPTION[APP_SOUNDS] = { "--engine-wav", "--engine-off-wav", "--shift-wav" };
        if (o->sound_wav[k] == NULL || app_engine_add(a, o->sound_wav[k], k)) continue;
        fprintf(stderr, "%s %s: %s\n", OPTION[k], o->sound_wav[k], a->status);
        ui_close();
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 0;   /* a run that did not go */
    }
    for (int i = 0; i < o->add_photo_count; ++i) {   /* showcase photos, as Add photo... does it */
        if (!app_add_photo(a, o->add_photo[i])) {
            fprintf(stderr, "--add-photo %s: %s\n", o->add_photo[i], a->status);
            ui_close();
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 0;   /* a run that did not go */
        }
    }
    if (o->edit) app_add_point(a);   /* and of the confirmation: something unsaved ... */
    if (o->pick != NULL && !pick_car(a, o->pick)) {
        fprintf(stderr, "--pick %s: not one of the game's cars\n", o->pick);
        ui_close();
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 0;
    }
    if (o->ask == APP_ACT_OPEN_LIGHT) {   /* the window itself, for a headless picture of it (a headless run drops a->go) */
        if (app_open_light(a) && o->light_pick != NULL) {
            char track[8] = "", time = '\0';
            long node = 0;
            int t = -1;
            if (sscanf(o->light_pick, "%7[A-Z0-9]:%c:%ld", track, &time, &node) == 3)
                for (int i = 0; i < LIGHT_UI_TIMES; ++i)
                    if (light_ui_time_letter(i) == time) t = i;
            int track_index = -1;
            for (int i = 0; light_ui_track(i) != NULL; ++i)
                if (strcmp(light_ui_track(i), track) == 0) track_index = i;
            if (t < 0 || track_index < 0 || !app_light_select(a, track_index, t)) fprintf(stderr, "--light %s: TRACK:TIME:NODE such as CY1:N:70, the track one that has a light file\n", o->light_pick);
            else app_light_set_node(a, node);
        }
        if (a->kind == APP_KIND_LIGHT && o->light_view >= 0) app_light_set_view(a, o->light_view);
        if (a->kind == APP_KIND_LIGHT && o->light_hud >= 0) app_light_set_hud(a, o->light_hud);
        if (a->kind == APP_KIND_LIGHT && o->light_compare != NULL)
            app_light_set_compare(a, strcmp(o->light_compare, "four") == 0 ? LIGHT_COMPARE_FOUR : strcmp(o->light_compare, "before") == 0 ? LIGHT_COMPARE_BEFORE : LIGHT_COMPARE_OFF);
    }
    else if (o->ask != APP_ACT_NONE) app_ask(a, o->ask, "");   /* ... and the action asked for */
    const char *test_prefs = getenv("TNFS_STUDIO_PREFS");   /* a test's own settings folder (workspace.txt, recent.txt): the real one is never read or written by a test */
    if ((o->user == NULL && o->frames == 0) || (test_prefs != NULL && test_prefs[0] != '\0')) {   /* a normal run keeps the recent projects in the editor's own folder */
        char own_prefs[APP_PATH];
        const char *pref = test_prefs != NULL && test_prefs[0] != '\0' && snprintf(own_prefs, sizeof own_prefs, "%s/", test_prefs) < (int)sizeof own_prefs ? own_prefs : SDL_GetPrefPath(NULL, "spirited-drive-studio");
        char file[APP_PATH];
        if (pref != NULL && snprintf(file, sizeof file, "%srecent.txt", pref) < (int)sizeof file) app_keep_recent(a, file);
        char def[APP_PATH] = "";   /* a test's run with settings of its own has a default workspace only in a documents folder of its own */
        const char *given = getenv("TNFS_STUDIO_DOCUMENTS");
        if (test_prefs == NULL || test_prefs[0] == '\0' || (given != NULL && given[0] != '\0')) (void)workspace_default_dir(documents_dir(), def, sizeof def);
        if (pref != NULL && snprintf(file, sizeof file, "%sworkspace.txt", pref) < (int)sizeof file) app_workspace_keep(a, file, def);
        app_repo_data_apply(a);   /* the repo kept in workspace.txt feeds the data folder: it is read just above, after main() applied the arguments (it used to be applied before, with nothing read yet) */
    }
    if (o->workspace != NULL && !app_workspace_set(a, o->workspace)) fprintf(stderr, "--workspace %s: %s\n", o->workspace, a->status);
    const int headless = o->frames > 0;
    /* a headless run nobody sees: no display (the dummy video driver) and no picture taken; its frames are laid out, and drawn only when work goes on by the clock (headless_drawn) */
    const char *video = SDL_GetCurrentVideoDriver();
    const int unseen = headless && o->shot == NULL && o->model_shot == NULL && video != NULL && strcmp(video, "dummy") == 0;
    /* a headless run's pictures must not depend on how fast the machine was: its turns count as no time for the status bar's stalls, unless TNFS_STATUS_STALLS asks (the bar's own test) */
    const int stalls = !headless || getenv("TNFS_STATUS_STALLS") != NULL;
    ui_settings_to(a);
    int ok = run_requested(a, o), frame = 0, quit = 0;
    static Steps steps;   /* --steps: after what the command line asked for, on what it opened (the mask --mask opened, the card --set changed) */
    if (o->steps != NULL && !steps_read(&steps, o->steps)) ok = 0, steps.failed = 1;
    Idle idle = { 0, 0, 0 };
    int after_steps = 0;   /* frames drawn since the last step was done */
    while (!quit) {
        int events = 0;
        for (SDL_Event ev; SDL_PollEvent(&ev);) {
            ui_event(&ev);
            window_event(a, &ev);
            events = 1;
        }
        const Uint64 turn_from = SDL_GetTicksNS();   /* what this turn takes, its pause not counted: a long one is the window not answering (status_bar_turn) */
        take_dialog(a);
        if (a->backdrop_dialog) {   /* the Model window's Choose... (a headless run has the typed path and --card-backdrop) */
            a->backdrop_dialog = 0;
            if (!headless) file_dialog_start(win, a, ui_card_backdrop_path(), APP_ACT_BACKDROP_PICK);
        }
        if (a->import_dialog) {   /* Import a model's Choose... (a headless run types the paths) */
            const int pick = a->import_dialog;
            a->import_dialog = 0;
            const char *from = pick == 1 ? a->import_obj : pick == 2 ? a->import_low : pick == 5 ? a->kit_obj : pick == 6 ? a->wheel_png : a->import_textures;
            if (!headless) import_dialog_start(win, from, pick == 1 ? APP_ACT_IMPORT_OBJ_PICK : pick == 2 ? APP_ACT_IMPORT_LOW_PICK : pick == 4 ? APP_ACT_IMPORT_PNG_PICK : pick == 5 ? APP_ACT_KIT_OBJ_PICK : pick == 6 ? APP_ACT_IMPORT_WHEEL_PICK : APP_ACT_IMPORT_TEXTURES_PICK);
        }
        if (a->photo_dialog) {   /* the Car window's Add photo... (a headless run has --add-photo) */
            a->photo_dialog = 0;
            if (!headless) file_dialog_start(win, a, "", APP_ACT_PHOTO_PICK);
        }
        if (a->engine_dialog) {   /* the Sound step's Choose... (a headless run has --engine-wav) */
            const AppAction pick = (AppAction)(APP_ACT_ENGINE_PICK + a->engine_dialog - 1);
            a->engine_dialog = 0;
            if (!headless) file_dialog_start(win, a, "", pick);
        }
        if (a->catalogue.pick) {   /* a catalogue picture's Choose... (a headless run types the path) */
            const int slot = a->catalogue.pick;
            a->catalogue.pick = 0;
            a->catalogue.picking = slot;
            if (!headless) file_dialog_start(win, a, a->catalogue.shot[slot - 1], APP_ACT_SHOT_PICK);
        }
        if (a->open_url[0] != '\0') {   /* the catalogue's form */
            if (headless) fprintf(stdout, "open-url: %s\n", a->open_url);
            else if (!SDL_OpenURL(a->open_url)) snprintf(a->status, sizeof a->status, "cannot open the browser: %s", SDL_GetError());
            a->open_url[0] = '\0';
        }
        if (a->open_file[0] != '\0') {   /* a picture, in the program the system has for it */
            char url[APP_PATH * 3 + 8];
            if (headless) fprintf(stdout, "open file: %s\n", a->open_file);
            else if (!car_export_file_url(a->open_file, url, sizeof url) || !SDL_OpenURL(url)) snprintf(a->status, sizeof a->status, "cannot open %s: %s", a->open_file, SDL_GetError());
            a->open_file[0] = '\0';
        }
        if (a->reveal[0] != '\0') {   /* a folder or file to show in the Finder (the Masks window's and the Mask panel's buttons) */
            if (!headless) reveal(a);
            else fprintf(stdout, "reveal: %s\n", a->reveal);   /* what the button asked for, for the tests */
            a->reveal[0] = '\0';
        }
        if (a->go != APP_ACT_NONE) {
            if (headless && a->go != APP_ACT_MAIN) a->go = APP_ACT_NONE;   /* a headless run ends by its frames: no dialog, no quit of its own (back to the Library is neither) */
            else if (run_go(win, a)) quit = 1;
        }
        uint64_t t = perf_begin();
        app_car_build_poll(a);
        sound_listen_poll(a);
        app_install_poll(a);
        app_psd_poll(a);
        perf_end(PERF_POLL, t), t = perf_begin();
        status_bar_work_begin("Checking the dash art");
        app_dash_poll(a);
        status_bar_work_end();
        perf_end(PERF_DASH, t), t = perf_begin();
        app_race_poll(a);
        perf_end(PERF_POLL, t), t = perf_begin();
        status_bar_work_begin("Looking for changed files");
        app_card_watch(a, SDL_GetTicks() / 1000.0);   /* mod.ini, the car file and the textures */
        /* before the light window's poll can start a picture: they show the PNGs made from the folder's PSDs. The frame's panels (which load the masks too) come after it: a track whose
         * opening frame was slow got its first photo with the PNGs as they were */
        if (a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0') app_track_masks_load(a);
        const int light_busy = app_light_poll(a,SDL_GetTicks() / 1000.0);   /* the Track light photo: its output, and the next one when a change has settled */
        app_mask_watch(a, SDL_GetTicks() / 1000.0);   /* masks changed on disk by another program: about once a second */
        status_bar_work_end();
        perf_end(PERF_WATCH, t), t = perf_begin();
        app_sheet_poll(a);
        perf_end(PERF_POLL, t), t = perf_begin();
        status_bar_work_begin("Recomputing the road");
        app_recompute(a);
        status_bar_work_end();
        perf_end(PERF_RECOMPUTE, t), t = perf_begin();
        const double clock = SDL_GetTicks() / 1000.0;
        const int live_busy = app_live_poll(a, clock);   /* the Live view: the road as it is now sent to the game, its frames noticed */
        const int busy = live_busy || light_busy || app_race_busy(a) || app_sheet_busy(a) || a->dash.active || app_car_building(a) || app_install_busy(a) || app_psd_busy(a) || app_light_drive_running(a) ||
                         a->confirm != APP_ACT_NONE || app_animating(a);
        if (!headless && !idle_draw(&idle, clock, events, busy)) {   // at rest: nothing is drawn or presented (the polls above went on); wait for an event
            SDL_Event ev;
            status_bar_turn(a, stalls ? (double)(SDL_GetTicksNS() - turn_from) / 1e9 : 0.0);   /* at rest too: the watches above read files, which can be slow */
            if (SDL_WaitEventTimeout(&ev, IDLE_WAIT_MS)) SDL_PushEvent(&ev);
            continue;
        }
        /* a headless run with --steps draws one frame in HEADLESS_DRAW_EVERY: each is still laid out and checked (idle.h). A run that takes a picture draws them all, and so does every frame
         * with work going on by the clock (a game, a build, a Convert PSD, a photo waiting for its change to settle): what the steps count in frames there was always as long as drawing made them */
        const int every = o->shot != NULL || o->model_shot != NULL || busy || app_light_photo_due(a);
        const int drawn = !headless || headless_drawn(every, o->steps != NULL, unseen, (unsigned)frame);
        ui_set_drawing(drawn);
        if (drawn) {
            SDL_SetRenderDrawColor(ren, 18, 20, 24, 255);
            SDL_RenderClear(ren);
        }
        ui_frame(ren, a);
        perf_end(PERF_UI, t);
        if (o->steps != NULL) steps_frame(&steps, a, win);
        set_title(win, a);
        status_bar_turn(a, stalls ? (double)(SDL_GetTicksNS() - turn_from) / 1e9 : 0.0);
        ++frame;
        /* a headless run waits for its steps, and for the Track light pictures in the making (bounded: a game that never ends cannot hold it); one that takes a picture also for the photo still to be started */
        const int light_waits = light_busy || (o->shot != NULL && app_light_photo_due(a));
        if (o->steps != NULL && !steps_running(&steps)) after_steps++;
        if (headless && frame >= o->frames && !steps_running(&steps) && (o->steps == NULL || steps.failed || after_steps > STEPS_AFTER) &&
            !(light_waits && frame < o->frames + LIGHT_WAIT_FRAMES)) {
            if (o->model_shot != NULL && !ui_model_save_picture(o->model_shot)) {
                fprintf(stderr, "--model-shot: the Model has no picture to write\n");
                ok = 0;
            }
            if (o->shot != NULL) {
                char why[APP_MSG];
                if (!capture_save_png(ren, o->shot, why, sizeof why)) {
                    fprintf(stderr, "%s\n", why);
                    ok = 0;
                } else {
                    fprintf(stdout, "wrote %s\n", o->shot);
                }
            }
            if (!unseen) SDL_RenderPresent(ren);   /* a run nobody sees has no frame to show: its last one would be drawn for nothing */
            break;
        }
        t = perf_begin();
        if (drawn) SDL_RenderPresent(ren);
        perf_end(PERF_PRESENT, t), t = perf_begin();
        if (headless ? headless_paused(drawn, steps_hover_only(&steps)) : drawn) frame_pause(headless);
        perf_end(PERF_PAUSE, t);
        perf_frame();
    }
    if (headless && ui_error_count() > 0) {   /* a panel that breaks ImGui's rules draws a banner nobody reads in a test */
        fprintf(stderr, "ImGui reported %d error%s, the first: %s\n", ui_error_count(), ui_error_count() == 1 ? "" : "s", ui_error_first());
        ok = 0;
    }
    ui_close();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return ok && !steps.failed;
}

int main(int argc, char **argv)
{
    Options o;
    if (!parse_args(argc, argv, &o)) return 2;
#ifdef _WIN32
    if (getenv("HOME") == NULL && getenv("USERPROFILE") != NULL) setenv("HOME", getenv("USERPROFILE"), 1);   /* "~" in a typed path */
#endif
    char game[APP_PATH], tried[GAME_FIND_TRIED] = "", memo[APP_PATH] = "";
    if (o.game == NULL) {
        default_game(game, sizeof game, tried, sizeof tried, memo, sizeof memo);
        o.game = game;
    }
    DataFolder data;   /* the game's player folder, as the game finds it (a test run, with --frames, holds none, and reads one only when no --cd names the game's files) */
    memset(&data, 0, sizeof data);
    data.state = DATA_FOLDER_NONE;
    if (o.frames == 0 || o.user != NULL || o.cd == NULL) data_folder_find(o.user, &data);
    const char *const data_dir = data.state == DATA_FOLDER_DEFAULT || data.state == DATA_FOLDER_MOVED || data.state == DATA_FOLDER_GIVEN ? data.dir : "";
    DataFolderLock *data_lock = NULL;   /* held while Studio runs: the data folder is not moved under it */
    if (data_dir[0] != '\0' && (o.frames == 0 || o.user != NULL)) {
        data_lock = data_folder_lock(data_dir);
        if (data_lock == NULL) {
            fprintf(stderr, "the data folder is being moved: %s\n", data_dir);
            if (o.frames == 0) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Spirited Drive Studio", "The data folder is being moved.\n\nStart again when that has finished.", NULL);
            return 0;
        }
    }
    App *app = calloc(1, sizeof *app);
    if (app == NULL) return 1;
    int status = 1;
    char generic[APP_PATH];
    const char *generic_art = art_generic_find(generic, sizeof generic) ? generic : NULL;
    int opened = 1;
    if (o.dir != NULL) opened = app_open_any(app, o.dir, o.game, o.user != NULL ? o.user : "", generic_art);
    else app_begin(app, o.game, o.user != NULL ? o.user : "", generic_art);   /* nothing given: the start screen */
    {   // the interactive test drives show the game as the player set it up: the --user folder, or the game's own player folder on a normal start (read only; a test run, with --frames, keeps the fixed values)
        char player[APP_PATH];
        car_race_player_dir(o.user, o.frames == 0 ? data_dir : NULL, player, sizeof player);
        car_race_set_player(player);
        shine_draw_set_soft(car_race_player_shine_soft());   // the Preview's body shine has the soft edges the player chose
        shine_draw_set_render_scale(car_race_player_render_scale());   // from the player's render scale 2 up
    }
    app_psd_setup(app, SDL_GetBasePath(), o.psd_root);
    if (opened) {
        ExportSource sources;
        car_export_source(o.game, o.user != NULL ? o.user : "", o.cd == NULL && o.user == NULL && data_dir[0] != '\0' ? data_dir : NULL, o.cd, o.port_data, &sources);   /* pref: where the game's own copy of the game's files is */
        app->cd_given = o.cd != NULL;
        app_set_export_source(app, &sources);
        app_set_game_lookup(app, tried, memo);
        {   // the game's data/ for the original tracks: named, or the source tree's it was built from, or the one beside the program
            char data[APP_PATH];
            snprintf(data, sizeof data, "%s", o.port_data != NULL ? o.port_data : o.light_dir != NULL ? o.light_dir : STUDIO_LIGHT_DIR);
            if (data[0] == '\0') app_light_default_dir(o.game, data, sizeof data);
            app_set_game_data(app, data, o.art_dir);
            if (!app->data_dir_ok || !path_has_dir(data, "track_light")) {   // an installed app has no source tree (STUDIO_LIGHT_DIR is where it was built): the game's own data/, found as Export original car finds it, read only; the repo is for Apply
                char probe[APP_PATH + 16];
                struct stat st;
                if (snprintf(probe, sizeof probe, "%s/track_light", sources.data) < (int)sizeof probe && stat(probe, &st) == 0 && S_ISDIR(st.st_mode)) app_set_game_data(app, sources.data, o.art_dir);
            }
            app_set_repo_arg(app, o.port_data);   // the copy to the game repo shows only with the repo's data/ given: --port-data, or the kept setting
        }
        app_set_light_dir(app, o.light_dir != NULL ? o.light_dir : STUDIO_LIGHT_DIR);   /* the folder the Track light window tunes: named, or the source tree's data/ it was built from */
        app_repo_data_apply(app);   // the repo kept in workspace.txt feeds the data folder too (an installed app has no source tree)
        {   // a folder named on the command line that is not there: the status line says which (the buttons that need it are grey and say so too)
            const struct { const char *option, *path; } given[] = { { "--port-data", o.port_data }, { "--light-dir", o.light_dir }, { "--art-dir", o.art_dir }, { "--cd", o.cd }, { "--psd-root", o.psd_root } };
            for (size_t k = 0; k < sizeof given / sizeof *given; ++k) {
                struct stat st;
                if (given[k].path != NULL && given[k].path[0] != '\0' && (stat(given[k].path, &st) != 0 || !S_ISDIR(st.st_mode))) {
                    snprintf(app->status, sizeof app->status, "%s %s: folder not found", given[k].option, given[k].path);
                    fprintf(stderr, "%s\n", app->status);
                    break;
                }
            }
        }
        if (!app->data_dir_ok && app->status[0] == '\0') {   // no game data folder found at all (an installed app that cannot see the game): say which one was looked for, and where to give it
            snprintf(app->status, sizeof app->status, "game data folder not found: %s (choose it in File > Settings...)", sources.data);
            fprintf(stderr, "%s\n", app->status);
        }
        status = run(app, &o) ? 0 : 1;
    } else {
        fprintf(stderr, "%s\n", app->status);
    }
    app_free(app);
    free(app);
    data_folder_unlock(data_lock);
    return status;
}
