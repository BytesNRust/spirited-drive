/* tnfs-track-editor: Spirited Drive Studio's window. A top view of a track project's centre line (phase 1a, notes/dep59-track-editor-design.md), or a
 * car project's card, textures and masks (dep59 car editor 1d, read only for now); with nothing open, a start screen.
 *
 *   tnfs-track-editor [PROJECT] [--game PATH] [--user DIR]
 *                     [--frames N] [--save] [--build] [--install] [--select N] [--orbit YAW,PITCH[,DIST]] [--render-scale 1..3] [--big] [--shine on|off|soft|full] [--soft on|off] [--model-shot OUT.png] [--wheels still|slow|fast] [--edit] [--steps STEP,...] [--set KEY=VALUE] [--ask quit|new|open|opencar] [--shot OUT.png]
 *
 * PROJECT is a folder such as <workspace>/tracks/<id>/ (created with its project.ini and trace.json when missing), or a car's kit folder such as
 * <workspace>/cars/<kit>/ (the workspace: one folder with cars/ and tracks/, --workspace or File > Workspace): a folder with a project.ini is a track, one with a car's mod.ini is a car. The build uses no CD data:
 * the road is made on the generic template and the stage's art is the FAM named by project.ini's art=. --game and --user are for the
 * install (the game's --install; without --user, into the game's own player folder). Without PROJECT the editor shows the start screen, whatever was open
 * last (it is under Recent there); without --game it takes the Spirited Drive app beside it (inside the DMG) or ./tnfs. The options after --frames run headless: N frames, then they are done, and --shot writes the last frame to a PNG; the
 * exit status is 1 when a --save, --build or --install failed. Run it with SDL_VIDEO_DRIVER=dummy and SDL_AUDIO_DRIVER=dummy for a headless
 * run. */
#include "app_kit_textures.h"
#include "app_kit_track_psd.h"
#include "app_dash_own.h"
#include "app_wide_dash.h"
#include "path_expand.h"
#include "app_dash_drive.h"
#include "app.h"
#include "app_original.h"
#include "app_drive_settings.h"
#include "main_internal.h"
#include "perf.h"
#include "status_bar.h"
#include "app_select.h"
#include "app_dash.h"
#include "import_popup.h"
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
#include "studio_log.h"
#include "tnfs_version.h"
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
    FRAME_MS = 16,
    STEPS_AFTER = 2,   /* a headless run goes this many frames past its last step: what a click asks for (reveal, go, a dialog) is done on the frame after it */
    LIGHT_WAIT_FRAMES = 20000,   /* a headless Track light run waits this many frames at most for its pictures (5 minutes) */
    TEST_DRIVE_WAIT_MS = 60000   /* --test-drive waits this long for the game's line on the track */
};

#ifndef STUDIO_LIGHT_DIR
#define STUDIO_LIGHT_DIR ""   /* a build with no source tree to tune: --light-dir names the folder */
#endif

/* the window's own events: closing it asks to quit (app_ask: always asked, and with unsaved changes the Save question); Escape never quits: it is Cancel on a question, and lets
 * the selected points go on a track */
static void window_event(App *a, const SDL_Event *ev)
{
    if (ev->type == SDL_EVENT_QUIT) {
        app_ask(a, APP_ACT_QUIT, "");
        a->to_front = 1;   /* asked from the Dock or the task bar with the window behind or minimized, or again with the question up */
    } else if (ev->type == SDL_EVENT_WINDOW_FOCUS_GAINED && a->kind == APP_KIND_NONE) {
        app_workspace_refresh(a);   /* back from the Finder: what was copied into the workspace meanwhile is listed */
    } else if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.key == SDLK_ESCAPE && !ev->key.repeat) {
        if (a->confirm != APP_ACT_NONE) app_answer(a, APP_ANSWER_CANCEL);
        else if (ui_popup_open()) return;   /* with a menu open Escape closes the menu, nothing more */
        else if (a->kind == APP_KIND_TRACK && app_sel_count(a) > 0) app_sel_clear(a);   /* several points (or one) selected: Escape lets them go */
    }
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
    else if (act == APP_ACT_NEW_EMPTY_CAR) app_wizard_open(a, WIZARD_NEW, WIZARD_CAR, 0);
    else if (act == APP_ACT_NEW || act == APP_ACT_OPEN || act == APP_ACT_OPEN_CAR || act == APP_ACT_LIGHT_PICK || act == APP_ACT_WORKSPACE_PICK || act == APP_ACT_REPO_PICK) editor_dialog_start(win, a, act);
    else if (act == APP_ACT_RECENT || act == APP_ACT_OPEN_AT || act == APP_ACT_OPEN_CAR_AT || act == APP_ACT_NEW_AT) {   /* off the window's thread: it says it is opening */
        a->opening.async = 1;
        if (act == APP_ACT_RECENT) app_open_recent(a, path);
        else if (act == APP_ACT_OPEN_AT) app_open_project(a, path);
        else if (act == APP_ACT_NEW_AT) app_new_project(a, path);
        else app_open_car(a, path);
        a->opening.async = 0;
    }
    else if (act == APP_ACT_OPEN_LIGHT) app_open_light(a);
    else if (act == APP_ACT_LIGHT_AT) app_light_revert(a), app_light_set_folder(a, path);   /* asked about unsaved changes first: what is left is to be dropped */
    else if (act == APP_ACT_MAIN) app_close_project(a);
    return 0;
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
    if (made && a->build_again != NULL) made = app_build_wait(a) && app_install_busy(a);
    while (made && app_install_poll(a)) SDL_Delay(20);
    if (made && a->install.run.log != NULL) fputs(a->install.run.log, stdout);
    return made && a->install.ok;
}

/* --test-drive: the Drive window's button, waited for until the game's log has the track's line (printed), then the game is stopped. 1 when it took the track. */
static int test_drive(App *a, const Options *o)
{
    if (o->race_off != NULL) (void)editor_race_off_apply(o->race_off, &a->race_look);   /* checked whole in parse_args */
    if (o->race_scale != 0) a->race_look.scale = o->race_scale;
        if (o->race_weather != 0) a->race_look.weather = o->race_weather - 1;
    int made = app_test_drive(a);
    if (made && a->build_again != NULL) made = app_build_wait(a) && car_race_busy(&a->race);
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
        a->night.lights = a->night.brake = a->night.reverse = a->night.police = a->night.raised = 0;
        char list[160];
        snprintf(list, sizeof list, "%s", o->lights);
        for (char *w = strtok(list, ","); w != NULL; w = strtok(NULL, ",")) {
            if (strcmp(w, "head") == 0 || strcmp(w, "side") == 0) a->night.lights = 1;
            else if (strcmp(w, "brake") == 0) a->night.brake = 1;
            else if (strcmp(w, "reverse") == 0) a->night.reverse = 1;
            else if (strcmp(w, "police") == 0) a->night.police = 1;
            else if (strcmp(w, "up") == 0) a->night.raised = 1;
            else if (strcmp(w, "none") != 0) fprintf(stderr, "--lights %s: head, side, brake, reverse, police, up or none\n", w);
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
        if (o->race_off != NULL) (void)editor_race_off_apply(o->race_off, &a->race_look);   /* checked whole in parse_args */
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
        studio_log_message(SDL_GetError());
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
        studio_log_message(SDL_GetError());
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
            studio_log_message(SDL_GetError());
            ini[0] = '\0';
        }
    }
    if (!ui_open(win, ren, ini[0] != '\0' ? ini : NULL, ui_why, sizeof ui_why)) {
        fprintf(stderr, "%s\n", ui_why);
        studio_log_message(ui_why);
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    if (o->steps != NULL) ui_double_click_by_frames();
    ui_window_default(window_w, window_h);
    if (o->model_shot != NULL) ui_keep_layout();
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
        const int level = strcmp(o->shine, "off") == 0 ? 0 : strcmp(o->shine, "soft") == 0 ? 1 : strcmp(o->shine, "full") == 0 || strcmp(o->shine, "on") == 0 ? 2 : -1;
        if (level < 0) {
            fprintf(stderr, "--shine %s: on or off, soft or full expected\n", o->shine);
            ui_close();
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 0;   /* a run that did not go */
        }
        ui_model_shine(level);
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
    if (o->wide_dash != NULL && !app_wide_dash_apply(a, o->wide_dash)) {
        fprintf(stderr, "--wide-dash %s: %s\n", o->wide_dash, a->status);
        ui_close();
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 0;   /* a run that did not go */
    }
    for (int i = 0; i < 2; ++i) {   /* the own dashboard's pictures, as its Choose... does it */
        if (o->own_picture[i] == NULL || app_dash_own_picture(a, i, o->own_picture[i])) continue;
        fprintf(stderr, "--own-%s %s: %s\n", i == 0 ? "dash" : "wheel", o->own_picture[i], a->status);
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
        if (pref != NULL && snprintf(file, sizeof file, "%sgame-settings", pref) < (int)sizeof file) car_race_set_studio(file);   /* the drives and the Live view start the game with Studio's own settings, not the player's */
        char def[APP_PATH] = "";   /* a test's run with settings of its own has a default workspace only in a documents folder of its own */
        const char *given = getenv("TNFS_STUDIO_DOCUMENTS");
        if (test_prefs == NULL || test_prefs[0] == '\0' || (given != NULL && given[0] != '\0')) (void)workspace_default_dir(editor_documents_dir(), def, sizeof def);
        if (pref != NULL && snprintf(file, sizeof file, "%sworkspace.txt", pref) < (int)sizeof file) app_workspace_keep(a, file, def);
        app_repo_data_apply(a);   /* the repo kept in workspace.txt feeds the data folder: it is read just above, after main() applied the arguments (it used to be applied before, with nothing read yet) */
    }
    if (o->workspace != NULL && !app_workspace_set(a, o->workspace)) fprintf(stderr, "--workspace %s: %s\n", o->workspace, a->status);
    struct stat st;
    studio_log_place("game", a->game, stat(a->game, &st) == 0);
    studio_log_place("CD files", a->export_src.cd, stat(a->export_src.cd, &st) == 0);
    studio_log_place("game data", a->data_dir, a->data_dir_ok);
    studio_log_place("workspace", a->workspace, stat(a->workspace, &st) == 0);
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
            if (!(ev.type == SDL_EVENT_KEY_DOWN && ev.key.key != SDLK_ESCAPE && (app_zip_busy(a) || a->opening.busy))) ui_event(&ev);   /* the zip's thread has the project, or another is on its way: no shortcut reaches it */
            window_event(a, &ev);
            events = 1;
        }
        const Uint64 turn_from = SDL_GetTicksNS();   /* what this turn takes, its pause not counted: a long one is the window not answering (status_bar_turn) */
        editor_take_dialog(a);
        if (a->backdrop_dialog) {   /* the Model window's Choose... (a headless run has the typed path and --card-backdrop) */
            a->backdrop_dialog = 0;
            if (!headless) editor_file_dialog_start(win, a, ui_card_backdrop_path(), APP_ACT_BACKDROP_PICK);
        }
        if (a->import_dialog) {   /* Import a model's Choose... (a headless run types the paths) */
            const int pick = a->import_dialog;
            a->import_dialog = 0;
            const char *from = pick == 1 ? a->import_obj : pick == 2 ? a->import_low : pick == 5 ? a->kit_obj : pick == 6 ? a->wheel_png : pick == 7 ? a->glass_png : a->import_textures;
            if (!headless) editor_import_dialog_start(win, from, pick == 1 ? APP_ACT_IMPORT_OBJ_PICK : pick == 2 ? APP_ACT_IMPORT_LOW_PICK : pick == 4 ? APP_ACT_IMPORT_PNG_PICK : pick == 5 ? APP_ACT_KIT_OBJ_PICK : pick == 6 ? APP_ACT_IMPORT_WHEEL_PICK : pick == 7 ? APP_ACT_IMPORT_GLASS_PICK : APP_ACT_IMPORT_TEXTURES_PICK);
        }
        if (a->photo_dialog) {   /* the Car window's Add photo... (a headless run has --add-photo) */
            a->photo_dialog = 0;
            if (!headless) editor_file_dialog_start(win, a, "", APP_ACT_PHOTO_PICK);
        }
        if (a->wide_dialog) {   /* the car page's Choose picture... (a headless run has --wide-dash) */
            a->wide_dialog = 0;
            if (!headless) editor_file_dialog_start(win, a, "", APP_ACT_WIDE_PICK);
        }
        if (a->dash_own.dialog) {   /* the own dashboard's Choose... (a headless run has --own-dash, --own-wheel) */
            const AppAction pick = (AppAction)(APP_ACT_OWN_SCREEN_PICK + a->dash_own.dialog - 1);
            a->dash_own.dialog = 0;
            if (!headless) editor_file_dialog_start(win, a, "", pick);
        }
        if (a->engine_dialog) {   /* the Sound step's Choose... (a headless run has --engine-wav) */
            const AppAction pick = (AppAction)(APP_ACT_ENGINE_PICK + a->engine_dialog - 1);
            a->engine_dialog = 0;
            if (!headless) editor_file_dialog_start(win, a, "", pick);
        }
        if (a->catalogue.pick) {   /* a catalogue picture's Choose... (a headless run types the path) */
            const int slot = a->catalogue.pick;
            a->catalogue.pick = 0;
            a->catalogue.picking = slot;
            if (!headless) editor_file_dialog_start(win, a, a->catalogue.shot[slot - 1], APP_ACT_SHOT_PICK);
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
            if (!headless) editor_reveal(a);
            else fprintf(stdout, "reveal: %s\n", a->reveal);   /* what the button asked for, for the tests */
            a->reveal[0] = '\0';
        }
        if (a->to_front) {
            a->to_front = 0;
            if (headless) fprintf(stdout, "front: asked\n");
            else {
                if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) SDL_RestoreWindow(win);
                SDL_RaiseWindow(win);
                SDL_FlashWindow(win, SDL_FLASH_BRIEFLY);   /* where the system does not let a window take the front by itself */
            }
        }
        if (a->go != APP_ACT_NONE) {
            if (headless && a->go != APP_ACT_MAIN && a->go != APP_ACT_RECENT && a->go != APP_ACT_OPEN_AT && a->go != APP_ACT_OPEN_CAR_AT && a->go != APP_ACT_NEW_EMPTY_CAR) a->go = APP_ACT_NONE;   /* a headless run ends by its frames: no dialog, no quit of its own (back to the Library, an open by path and File > New car's window are neither) */
            else if (run_go(win, a)) quit = 1;
        }
        uint64_t t = perf_begin();
        app_car_build_poll(a);
        app_dash_drive_poll(a);
        app_drive_settings_poll();   /* the settings game: its output is taken, its end noticed */
        app_zip_poll(a);
        app_build_poll(a);
        app_create_poll(a);
        app_open_poll(a);
        sound_listen_poll(a);
        app_install_poll(a);
        app_psd_poll(a);
        const int kit_busy = app_kit_textures_poll(a, SDL_GetTicks() / 1000.0);   /* a texture PSD saved in another program: the banks follow */
        app_kit_track_psd_poll(a, SDL_GetTicks() / 1000.0);
        perf_end(PERF_POLL, t), t = perf_begin();
        status_bar_work_begin("Checking the dash art");
        app_dash_poll(a);
        status_bar_work_end();
        perf_end(PERF_DASH, t), t = perf_begin();
        app_race_poll(a);
        app_track_masks_making_poll(a);
        perf_end(PERF_POLL, t), t = perf_begin();
        status_bar_work_begin("Looking for changed files");
        app_card_watch(a, SDL_GetTicks() / 1000.0);   /* mod.ini, the car file and the textures */
        /* before the light window's poll can start a picture: they show the PNGs made from the folder's PSDs. The frame's panels (which load the masks too) come after it: a track whose
         * opening frame was slow got its first photo with the PNGs as they were */
        if (a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0') app_track_masks_load(a);
        const int light_busy = a->tmasks_making ? 1 : app_light_poll(a,SDL_GetTicks() / 1000.0);   /* the Track light photo: its output, and the next one when a change has settled */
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
        const int busy = live_busy || light_busy || app_race_busy(a) || app_sheet_busy(a) || a->dash.active || app_car_building(a) || app_install_busy(a) || app_psd_busy(a) || kit_busy || app_light_drive_running(a) ||
                         a->confirm != APP_ACT_NONE || app_animating(a) || library_window_reading() || import_popup_reading() || a->import_running || app_zip_busy(a) || a->create.busy || a->opening.busy || a->catalogue.asking;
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
        if (headless && frame >= o->frames && !steps_running(&steps) && !a->opening.busy && !a->create.busy && (o->steps == NULL || steps.failed || after_steps > STEPS_AFTER) &&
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
    app_track_masks_wait(a);   /* masks still being made: they are written whole */
    app_kit_textures_stop(a);
    app_kit_track_psd_stop(a);
    ui_close();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return ok && !steps.failed;
}

/* Studio's log, in its settings folder (studio_log.h). A test's run with a settings folder of its own keeps it there; any other headless run writes none in the player's folder */
static void open_log(const Options *o)
{
    const char *test_prefs = getenv("TNFS_STUDIO_PREFS");
    const int own = test_prefs != NULL && test_prefs[0] != '\0';
    if (!own && (o->frames > 0 || o->shot != NULL || o->model_shot != NULL)) return;
    char *const pref = own ? NULL : SDL_GetPrefPath(NULL, "spirited-drive-studio");
    const char *const dir = own ? test_prefs : pref;
    if (dir == NULL) return;
    char system[200];
    snprintf(system, sizeof system, "%s, SDL %d.%d.%d, %d logical cpus, %d MB of memory", SDL_GetPlatform(), SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
             SDL_VERSIONNUM_MICRO(SDL_GetVersion()), SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM());
    (void)studio_log_open(dir, TNFS_VERSION, STUDIO_GIT_HASH, system);
    SDL_free(pref);
}

int main(int argc, char **argv)
{
    Options o;
    if (!editor_parse_args(argc, argv, &o)) return 2;
#ifdef _WIN32
    if (getenv("HOME") == NULL && getenv("USERPROFILE") != NULL) setenv("HOME", getenv("USERPROFILE"), 1);   /* "~" in a typed path */
#endif
    char game[APP_PATH], tried[GAME_FIND_TRIED] = "", memo[APP_PATH] = "";
    if (o.game == NULL) {
        editor_default_game(game, sizeof game, tried, sizeof tried, memo, sizeof memo);
        o.game = game;
    }
    open_log(&o);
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
    {   // the Preview and the Track light drive follow the player's own settings: the --user folder, or the game's own player folder on a normal start (read only; a test run, with --frames, keeps the fixed values)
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
            if (!app->data_dir_ok || !editor_path_has_dir(data, "track_light")) {   // an installed app has no source tree (STUDIO_LIGHT_DIR is where it was built): the game's own data/, found as Export original car finds it, read only; the repo is for Apply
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
