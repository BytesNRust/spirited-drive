#include "steps.h"
#include "steps_at_once.h"
#include "ui_probe.h"
#include "app_dash.h"
#include "app_job.h"

#include "ui.h"

#include "app_sheet.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* the Viewport fits the trace to its size on its third frame: the mouse goes in after SETTLED_FRAMES; the game's log and its end are
 * waited for, not for ever (a frame is FRAME_MS = 16 ms: the log's 128 s and the end's 64 s, long enough for a game under a sanitizer on a busy runner; ctest's TIMEOUT is the outer bound) */
enum { UI_STILL_FRAMES = 3, UI_WAIT_FRAMES = 600, DRAG_MOVES = 4, SETTLED_FRAMES = 4, RACE_LOG_FRAMES = 8000, RACE_STOP_FRAMES = 4000, SHEET_FRAMES = 12000 };

int shine_draw_get_soft(void);   /* core/raster/shine_draw.h, not included: its View clashes with the editor's */
int shine_draw_get_render_scale(void);

static const char *const NAMES[] = { "edit", "undo", "redo", "save", "title", "print", "key", "click", "drag", "width", "race", "race-log", "race-stop", "bank", "drag-near", "problems", "build",
                                     "shift-click", "cmd-click", "box", "row", "shift-row", "cmd-row", "rotate", "print-sel", "print-profile", "status", "copy", "paste", "mirror-lr", "mirror-fb", "reverse", "curve", "straight", "preview", "curve-block", "curve-fold", "colour-by", "dblclick-road", "print-classes", "sheet", "print-sheet", "sheet-save", "height", "strip", "profile-drag", "print-height", "strip-dblclick", "print-view", "profile-fine", "profile-click", "insert-here", "slope", "slope-rise", "slope-preview", "shift-dblclick", "cmd-dblclick", "lanes", "road-picture", "extend", "extend-end", "print-road", "copy-profile", "paste-profile", "side", "print-mixed", "print-workspace", "open-ws", "dialog-dir", "no-workspace", "panel", "print-panels", "print-menu", "main-menu", "new-track", "new-track-open", "strip-split", "strip-grab", "print-strip", "strip-size", "night-light", "night-tint", "night-reset", "print-night", "lights-open", "key-lost", "card-photo", "card-view", "card-backdrop", "card-bd-bottom", "ui-fault", "scan", "add-originals", "open-original", "publish-ask", "publish", "print-original", "masks-print", "masks-changes", "mask-select", "mask-regen", "check-originals", "masks-poll", "repo-ask", "repo-copy", "print-repo", "print-confirm", "poll-wait", "check", "new-car-open", "new-car", "physics-from", "physics-open", "physics-print", "export-open", "export-track", "masks-only", "mask-psd", "print-publish", "light-drive", "drive-stop", "light-weather", "print-drive", "light-bright", "light-tone", "light-lamp", "light-remove", "ui-click", "ui-at", "ui-hover", "ui-span", "ui-rspan", "ui-mspan", "ui-vspan", "ui-lift", "ui-text", "ui-focus", "print-tunnels", "tunnel-lamps", "sun", "light-print", "light-node", "light-copy", "light-copy-answer", "light-note", "repo-choose", "camera", "car-buttons", "paint-rgb", "paint-print", "psd-wait", "reset-layout", "reset-views", "ui-rect", "ui-absent", "light-state", "light-rows", "tweak-make", "tweak-apply", "tweak-status", "tweak-check", "tweak-shown", "tweak-pack", "tweak-list", "tweak-open-row", "settings-open", "fit-report", "masks-reads", "patience", "same-ids", "psd-settle", "stall", "print-bar", "print-messages", "dash-view", "dash-photos", "print-dash", "cut", "select-all", "light-idle", "ui-tip", "print-edit", "print-project", "pan", "drive-ready", "layout-settled", "print-step", "drive-open", "drive-pick", "drive-start", "drive-print", "drive-night", "source", "sources", "print-check", "zip-ask", "zip-wait", "print-zip", "zip-write", "print-compare", "build-wait", "listen-wait", "plan-click", "plan-drag", "win-drag", "ui-wheel", "ui-wheel-shift", "ui-wheel-mac", "kit-plan", "kit-road", "kit-scenery", "drive-wait", "live-wait", "live-print", "print-label", "ab", "print-ab", "print-ab-diff", "print-font", "ui-dblclick", "library-reread", "quit-event", "job-release" };
static const int ARGS[] = { 0, 0, 0, 0, 0, 0, 0, 1, 3, 2, 0, 0, 0, 2, 3, 0, 0, 1, 1, 4, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 4, 2, 1, 0, 1, 1, 2, 0, 0, 0, 0, 2, 0, 2, 1, 1, 0, 2, 2, 0, 4, 4, 1, 2, 2, 2, 2, 2, 2, 0, 0, 0, 4, 0, 0, 2, 1, 0, 1, 0, 0, 0, 1, 0, 1, 2, 0, 1, 1, 3, 1, 0, 0, 0, 0, 2, 4, 3, 0, 2, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 0, 1, 0, 1, 1, 1, 1, 0, 1, 1, 2, 2, 2, 2, 2, 0, 0, 0, 2, 3, 0, 0, 4, 1, 0, 0, 1, 0, 4, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 2, 0, 0, 0, 0, 1, 0, 0, 0, 2, 1, 1, 0, 0, 4, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 4, 4, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
typedef char every_step_has_its_count[sizeof NAMES / sizeof NAMES[0] == sizeof ARGS / sizeof ARGS[0] ? 1 : -1];

static int known(const char *name)
{
    for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0]; ++i)
        if (strcmp(name, NAMES[i]) == 0) return (int)i;
    return -1;
}

int steps_read(Steps *s, const char *text)
{
    memset(s, 0, sizeof *s);
    char list[1024];
    snprintf(list, sizeof list, "%s", text);
    for (char *item = strtok(list, ","); item != NULL; item = strtok(NULL, ",")) {
        char *end = NULL;
        const double n = strtod(item, &end);
        if (end != item && *end == '\0' && s->count > 0) {   /* a number: the step before it takes it */
            const int k = s->count - 1;
            if (s->args[k] < STEPS_ARGS) s->arg[k][s->args[k]++] = n;
            continue;
        }
        char word[16] = "";
        snprintf(word, sizeof word, "%.*s", (int)strcspn(item, ":"), item);
        const int which = known(word);
        if (which < 0 || s->count == STEPS_MAX) {
            fprintf(stderr, "--steps %s: edit, undo, redo, save, title, print, key:NAME, click:I, drag:I,DX,DY, drag-near:I,J,M, width:I,M, bank:I,DEG, height:I,M, strip, profile-drag:I,DY, print-height:I, problems, build, shift-click:I, cmd-click:I, box:X0,Z0,X1,Z1, row:I, shift-row:I, cmd-row:I, rotate:DEG, print-sel, print-profile, race, race-log or race-stop expected\n", item);
            return 0;
        }
        snprintf(s->name[s->count], sizeof s->name[0], "%s", item);   /* "key:N", "click:2": the first number is after the colon */
        const char *colon = strchr(item, ':');
        if (colon != NULL && which != 6 && strncmp(word, "ui-", 3) != 0 && strncmp(word, "tweak-", 6) != 0 && strcmp(word, "source") != 0 && strcmp(word, "key-lost") != 0) s->arg[s->count][s->args[s->count]++] = strtod(colon + 1, NULL);
        s->count++;
    }
    for (int k = 0; k < s->count; ++k) {
        char word[16];
        snprintf(word, sizeof word, "%.*s", (int)strcspn(s->name[k], ":"), s->name[k]);
        if (s->args[k] != ARGS[known(word)]) {
            fprintf(stderr, "--steps %s: %d number%s expected\n", s->name[k], ARGS[known(word)], ARGS[known(word)] == 1 ? "" : "s");
            return 0;
        }
    }
    return 1;
}

int steps_running(const Steps *s)
{
    return !s->failed && s->at < s->count;
}

int steps_hover_only(const Steps *s)
{
    return steps_running(s) && s->frames >= SETTLED_FRAMES && strncmp(s->name[s->at], "scan:", 5) == 0;
}

/* where point `i` is in the window: the Viewport's canvas and the view */
static int point_at(const App *a, int i, float *x, float *y)
{
    if (a->kind != APP_KIND_TRACK || i < 0 || i >= a->trace.count) return 0;
    double sx, sy;
    view_to_screen(&a->view, a->trace.points[i].x, a->trace.points[i].z, &sx, &sy);
    *x = a->canvas_x + (float)sx, *y = a->canvas_y + (float)sy;
    return 1;
}

/* where in the window point i's mark in the Distance strip's profile is, as the strip drew it last frame; 0 when it is not on screen */
static int mark_at(const App *a, int i, float *x, float *y)
{
    const double span = a->profile_drawn.hi - a->profile_drawn.lo;
    if (a->kind != APP_KIND_TRACK || !a->profile_drawn.drawn || i < 0 || i >= a->trace.count || a->trace.count < 2 || !(span > 0)) return 0;
    double *metres = malloc(sizeof *metres * (size_t)a->trace.count);
    if (metres == NULL) return 0;
    track_trace_point_distances(a->trace.points, a->trace.count, metres);
    *x = a->profile_drawn.x + (float)(metres[i] / a->profile_drawn.total) * a->profile_drawn.width;
    *y = a->profile_drawn.top + (float)((a->profile_drawn.hi - a->trace.points[i].h) / span) * (a->profile_drawn.bottom - a->profile_drawn.top);
    free(metres);
    return 1;
}

/* where in the window the place `metres` before point `j`, on the line from it to point `i`, is: the target of drag-near */
static int near_point(const App *a, int i, int j, double metres, Steps *s)
{
    if (a->kind != APP_KIND_TRACK || i < 0 || j < 0 || i >= a->trace.count || j >= a->trace.count || i == j) return 0;
    const double dx = a->trace.points[i].x - a->trace.points[j].x, dz = a->trace.points[i].z - a->trace.points[j].z, d = sqrt(dx * dx + dz * dz);
    if (d <= 0) return 0;
    double sx, sy;
    view_to_screen(&a->view, a->trace.points[j].x + dx * metres / d, a->trace.points[j].z + dz * metres / d, &sx, &sy);
    s->to_x = a->canvas_x + (float)sx, s->to_y = a->canvas_y + (float)sy;
    return 1;
}

static Uint8 pressed = SDL_BUTTON_LEFT;   /* the button mouse_clicks presses: ui-rspan and ui-mspan change it for their drag */

static void mouse_clicks(SDL_Window *win, Uint32 type, float x, float y, int clicks)
{
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        ev.motion.windowID = SDL_GetWindowID(win);
        ev.motion.x = x, ev.motion.y = y;
    } else {
        ev.button.windowID = SDL_GetWindowID(win);
        ev.button.button = pressed;
        ev.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        ev.button.clicks = (Uint8)clicks;
        ev.button.x = x, ev.button.y = y;
    }
    SDL_PushEvent(&ev);
}

static void mouse(SDL_Window *win, Uint32 type, float x, float y)
{
    mouse_clicks(win, type, x, y, 1);
}

static void wheel(SDL_Window *win, float x, float y, float across, float notches)
{
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_EVENT_MOUSE_WHEEL;
    ev.wheel.windowID = SDL_GetWindowID(win);
    ev.wheel.mouse_x = x, ev.wheel.mouse_y = y;
    ev.wheel.x = across, ev.wheel.y = notches;
    SDL_PushEvent(&ev);
}

/* a key's event from keyboard `which`; `mod` the modifiers held with it, as the keyboard sends them (the window takes them from the event, not the state) */
static int key_event_from(SDL_Window *win, SDL_KeyboardID which, SDL_Keycode code, int down, SDL_Keymod mod)
{
    if (code == SDLK_UNKNOWN) return 0;
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    ev.key.windowID = SDL_GetWindowID(win);
    ev.key.which = which;
    ev.key.key = code;
    ev.key.scancode = SDL_GetScancodeFromKey(code, NULL);
    ev.key.down = down;
    ev.key.mod = mod;
    SDL_PushEvent(&ev);
    return 1;
}

static int key_event(SDL_Window *win, SDL_Keycode code, int down, SDL_Keymod mod)
{
    return key_event_from(win, UI_SCRIPT_KEYBOARD, code, down, mod);
}

/* "Cmd" in a step is the system's command key: Cmd on macOS (which ImGui reads as Ctrl there), Ctrl on Linux and Windows */
#ifdef __APPLE__
#define SDLK_COMMAND SDLK_LGUI
#define SDL_KMOD_COMMAND SDL_KMOD_LGUI
#else
#define SDLK_COMMAND SDLK_LCTRL
#define SDL_KMOD_COMMAND SDL_KMOD_LCTRL
#endif

/* the modifier a step holds: "Shift+" or "Cmd+" before a key's name, or a shift- / cmd- step; *rest the key's name after it */
static void held(const char *name, SDL_Keycode *code, SDL_Keymod *mod, const char **rest)
{
    *code = SDLK_UNKNOWN, *mod = SDL_KMOD_NONE, *rest = name;
    if (strncmp(name, "Shift+", 6) == 0 || strncmp(name, "shift-", 6) == 0) *code = SDLK_LSHIFT, *mod = SDL_KMOD_LSHIFT, *rest = name + 6;
    else if (strncmp(name, "Cmd+", 4) == 0 || strncmp(name, "cmd-", 4) == 0) *code = SDLK_COMMAND, *mod = SDL_KMOD_COMMAND, *rest = name + 4;
}

/* key:NAME with its modifier: the modifier down, the key down and up with it held, the modifier up; a frame each */
static int key_frames(Steps *s, SDL_Window *win, const char *name, int p)
{
    SDL_Keycode mod_key;
    SDL_Keymod mod;
    const char *rest;
    held(name, &mod_key, &mod, &rest);
    const SDL_Keycode code = SDL_GetKeyFromName(rest);
    if (p == 0 && code == SDLK_UNKNOWN) return s->failed = 1, 0;
    if (p == 0 && mod_key != SDLK_UNKNOWN) key_event(win, mod_key, 1, mod);
    if (p == 1) key_event(win, code, 1, mod);
    if (p == 2) key_event(win, code, 0, mod);
    if (p == 3 && mod_key != SDLK_UNKNOWN) key_event(win, mod_key, 0, SDL_KMOD_NONE);
    return p < 4;
}

/* the game's log of the race running has a car of the race: that line printed; 0 while not yet */
static int race_logged(const App *a)
{
    char path[EXPORT_PATH + 32], line[512];
    snprintf(path, sizeof path, "%s/logs/spirited-drive.log", a->race.own[3]);
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    int found = 0;
    while (!found && fgets(line, sizeof line, f) != NULL) found = strncmp(line, "race car: slot 0 is ", 20) == 0;
    fclose(f);
    if (found) fprintf(stdout, "race log: %s", line);
    return found;
}

/* a frame of a step that waits on the game: 1 while it waits, 0 when done (s->failed when it cannot be) */
static int race_frames(Steps *s, App *a, const char *name, int p)
{
    if (strcmp(name, "race-log") == 0) {
        if (race_logged(a)) return 0;
        if (!car_race_busy(&a->race) || p >= RACE_LOG_FRAMES) {
            fprintf(stderr, "--steps race-log: %s\n", car_race_busy(&a->race) ? "no car of the race in the game's log yet" : "the game ended first");
            return s->failed = 1, 0;
        }
        return 1;
    }
    if (p == 0) car_race_stop(&a->race);   /* race-stop: as the Stop button; the window's poll ends the job */
    if (!car_race_busy(&a->race)) {
        fprintf(stdout, "race end: %s\n", a->race.summary);
        return 0;
    }
    if (p >= RACE_STOP_FRAMES) return fprintf(stderr, "--steps race-stop: the game did not end\n"), s->failed = 1, 0;
    return 1;
}

/* the next frame's events of an input step; 1 while it has more, 0 when it is done (its last event taken and a frame drawn since) */
/* a long step runs in a thread (an import, the zip, a new project): the steps after it take up once it ends. ui-hover:zip_preparing looks at the dialog that says so meanwhile */
static int step_waits(const Steps *s, App *a)
{
    const char *name = s->name[s->at];   /* the table is being made: the steps that look at that dialog, or press keys over it, go on */
    if (a->zip_ask == APP_ZIP_BUILDING || a->zip_ask >= APP_ZIP_PACKING) return s->phase == 0 && strncmp(name, "ui-hover:zip_preparing", 22) != 0 && strncmp(name, "key:", 4) != 0 && strncmp(name, "ui-absent:", 10) != 0;
    if (a->opening.busy) return s->phase == 0 && strncmp(name, "ui-hover:opening_project", 24) != 0;
    if (a->catalogue.asking && a->catalogue.open) return s->phase == 0 && strncmp(name, "ui-hover:catalogue_asking", 25) != 0 && strncmp(name, "ui-click:catalogue_cancel", 25) != 0 && strcmp(name, "job-release") != 0;
    if (a->create.busy) return s->phase == 0 && strncmp(name, "ui-hover:tweak_opening", 22) != 0;
    if (a->kind == APP_KIND_TRACK && a->build_again != NULL) return s->phase == 0 && strncmp(name, "ui-hover:build_waiting", 22) != 0;   /* an own track's build: what asked for it goes on after it */
    if (strncmp(name, "card-", 5) == 0 && s->phase == 0 && ui_car_reading(a)) return 1;   /* the car's files are read apart (preview_warm.h): the Model's steps take up once it is in */
    if (a->tmasks_making) return s->phase == 0 && strncmp(name, "ui-hover:masks_making", 21) != 0;
    return a->import_running || a->zip_ask == APP_ZIP_WRITING;
}

static int by_frames(Steps *s, App *a, SDL_Window *win, const char *name, const double *arg)
{
    const int p = s->phase++;
    float x = 0, y = 0;
    if (strncmp(name, "race-", 5) == 0) return race_frames(s, a, name, p);
    if (strcmp(name, "job-release") == 0) return app_job_release(), 0;   /* a job held by TNFS_JOB_SLOW_MS=held goes on */
    if (strncmp(name, "patience:", 9) == 0) return s->ui_patience = (int)arg[0], 0;   /* patience:N: every ui- step after this one, to the end of the run, waits N frames (not UI_WAIT_FRAMES) for a widget that is not there: for a check that the click fails, once the window it would be on is up, so put it right before that click, at the end */
    if (strncmp(name, "camera:", 7) == 0) {   /* camera:2: the car read again, then two frames for the Model to answer */
        if (p == 0) app_car_reread(a);
        return p < 2;
    }
    if (strncmp(name, "psd-settle:", 11) == 0) {   /* psd-settle:N: ends when the window has looked at the car's PSDs and no Convert PSD runs (none was needed, or the one the look started has ended), at most N frames; "psd: settled: <the last Convert PSD's words>" or "psd: not settled after N frames". psd-wait waits for a conversion's words, so with nothing to convert it sits out its bound */
        const int done = p >= 2 && a->dash_stale_ticks > 0 && !app_psd_busy(a);
        if (!done && p + 1 < (int)arg[0]) return SDL_Delay(5), 1;
        if (done) fprintf(stdout, "psd: settled: %s\n", a->psd.text);
        else fprintf(stdout, "psd: not settled after %d frames\n", p + 1);
        return fflush(stdout), 0;
    }
    if (strncmp(name, "light-idle:", 11) == 0) {   /* light-idle:N: ends when the Track light window has no photo running and none due (a late photo moves the panel under a click), at most N frames; "light-idle: idle|busy after F frames" */
        const int idle = a->kind == APP_KIND_LIGHT && !app_light_busy(a) && !app_light_photo_due(a);
        if (p + 1 < (int)arg[0] && !idle) return SDL_Delay(5), 1;
        fprintf(stdout, "light-idle: %s after %d frames\n", idle ? "idle" : "busy", p), fflush(stdout);
        return 0;
    }
    if (strncmp(name, "drive-ready:", 12) == 0) {   /* drive-ready:N: ends when the test drive's game has said a line (it is up) and the drive's copy has the window's last edit, at most N frames; "drive-ready: ready after F frames: <its last line>", or "drive-ready: not ready after N frames" and the run fails */
        const LightDriveJob *d = &a->light.drive;
        char said[160];
        light_drive_last_line(d, said, sizeof said);
        const int ready = d->state == LIGHT_DRIVE_RUNNING && said[0] != '\0' && a->light.drive_serial == a->light.edit_serial;
        if (!ready && p + 1 < (int)arg[0]) return SDL_Delay(5), 1;
        if (ready) fprintf(stdout, "drive-ready: ready after %d frames: %s\n", p, said);
        else fprintf(stdout, "drive-ready: not ready after %d frames\n", p + 1), s->failed = 1;
        return fflush(stdout), 0;
    }
    if (strcmp(name, "live-wait") == 0) {   /* live-wait: ends when the Live view has a picture and nothing on its way, or failed; 60 s at most, then the run fails */
        const int done = a->live.state == LIVE_VIEW_FAILED || (p >= 2 && a->live_picture && !a->live.waiting && !live_view_light_pending(&a->live) && !app_live_rows_due(a) && !a->live.stale && !a->live_art_dirty && a->live_restart_at == 0 && a->build_again == NULL && a->live_asked == a->live_picked && a->live.client.frames > a->live_chased);
        if (!done && p < 12000) return SDL_Delay(5), 1;
        if (!done) fprintf(stdout, "live-wait: not done: %s\n", a->live.why), s->failed = 1;
        return fflush(stdout), 0;
    }
    if (strncmp(name, "drive-wait:", 10) == 0) {   /* drive-wait:N: ends when the Test drive's run (install and game) is over, at most N frames; "drive-wait: ended after F frames: <status>", or "drive-wait: not ended after N frames" and the run fails */
        const int done = p >= 1 && a->build_again == NULL && !a->dash_drive_pending && !car_race_busy(&a->race);   /* a track's Drive builds it first, and the dash view's a car of the workspace */
        if (!done && p + 1 < (int)arg[0]) return SDL_Delay(5), 1;
        if (done) fprintf(stdout, "drive-wait: ended after %d frames: %s\n", p, a->status);
        else fprintf(stdout, "drive-wait: not ended after %d frames\n", p + 1), s->failed = 1;
        return fflush(stdout), 0;
    }
    if (strncmp(name, "layout-settled:", 15) == 0) {   /* layout-settled:N: ends when Reset layout (Window menu, --reset-layout) has rebuilt the dock and written the layout file, at most N frames; "layout: settled after F frames", or "layout: not settled after N frames" and the run fails */
        const int settled = p >= 1 && !ui_layout_busy();
        if (!settled && p + 1 < (int)arg[0]) return SDL_Delay(5), 1;
        if (settled) fprintf(stdout, "layout: settled after %d frames\n", p);
        else fprintf(stdout, "layout: not settled after %d frames\n", p + 1), s->failed = 1;
        return fflush(stdout), 0;
    }
    if (strncmp(name, "psd-wait:", 9) == 0) {   /* psd-wait:N: ends when a Convert PSD has run and has its words, at most N frames and at most PSD_WAIT_SECONDS of the clock (a window at rest draws twice a second: N frames can be minutes); then "psd: busy|idle: <the last Convert PSD's words>" (the status line is the last thing said, so it is not enough) */
        static Uint64 from;
        enum { PSD_WAIT_SECONDS = 120 };
        if (p == 0) from = SDL_GetTicks();
        const int done = p >= 2 && a->psd.text[0] != '\0' && !app_psd_busy(a);
        const int late = (SDL_GetTicks() - from) / 1000 >= PSD_WAIT_SECONDS;
        if (p + 1 < (int)arg[0] && !done && !late) return SDL_Delay(5), 1;
        if (late && !done) fprintf(stdout, "psd: no end after %d seconds (frame %d)\n", PSD_WAIT_SECONDS, p);
        fprintf(stdout, "psd: %s: %s\n", app_psd_busy(a) ? "busy" : "idle", a->psd.text), fflush(stdout);
        return 0;
    }
    if (strncmp(name, "poll-wait:", 10) == 0) {   /* poll-wait:S: S seconds of frames; "poll: watching" at the start, "poll: STATUS" each time the photos are due again (a PSD saved meanwhile by the test) */
        if (p == 0) s->wait_from = a->kind == APP_KIND_LIGHT ? a->light.now : a->tmask_now, s->wait_serial = a->light.edit_serial, fprintf(stdout, "poll: watching\n"), fflush(stdout);
        if (a->light.edit_serial != s->wait_serial) s->wait_serial = a->light.edit_serial, fprintf(stdout, "poll: %s\n", a->status), fflush(stdout);
        return (a->kind == APP_KIND_LIGHT ? a->light.now : a->tmask_now) - s->wait_from < arg[0];
    }
    if (strcmp(name, "curve-block") == 0) {   /* the block as the panel drew it in the frame before */
        fprintf(stdout, "curve block: %s\n", a->curve.block_open == 1 ? "open" : a->curve.block_open == 2 ? "folded" : "not drawn");
        return 0;
    }
    if (strncmp(name, "scan:", 5) == 0) {   /* scan:DX,DY: the mouse over the window's left half, a point every DX by DY pixels, a frame each: the ids ImGui flags as shared (visible items only) show, and the run fails */
        int w = 0, h = 0;
        SDL_GetWindowSize(win, &w, &h);
        const int dx = arg[0] >= 4 ? (int)arg[0] : 4, dy = arg[1] >= 4 ? (int)arg[1] : 4, cols = w / 2 / dx + 1, rows = h / dy + 1;
        if (p >= cols * rows) return 0;
        mouse(win, SDL_EVENT_MOUSE_MOTION, (float)((p % cols) * dx), (float)((p / cols) * dy));
        return 1;
    }
    if (strncmp(name, "panel:", 6) == 0) {   /* panel:I: the Window menu's I-th item clicked: closed when open, open when closed */
        if (p == 0 && !ui_panel_toggle(a, (int)arg[0])) return s->failed = 1, 0;
        return p == 0;
    }
    if (strncmp(name, "curve-fold:", 11) == 0) {   /* a click on the header: set now, drawn by the next frame, which this step waits for */
        if (p == 0) a->curve.block_force = arg[0] != 0 ? 1 : 2;
        return p == 0;
    }
    if (strncmp(name, "dblclick-road:", 14) == 0 || strncmp(name, "shift-dblclick:", 15) == 0 || strncmp(name, "cmd-dblclick:", 13) == 0) {   /* dblclick-road:X,Z: a double click on the road where track place (X, Z) is, in metres; shift-dblclick, cmd-dblclick: with the modifier held */
        SDL_Keycode mod_key;
        SDL_Keymod mod;
        const char *rest;
        held(name, &mod_key, &mod, &rest);
        if (p == 0 && mod_key != SDLK_UNKNOWN) key_event(win, mod_key, 1, mod);
        if (p == 0) {
            double sx, sy;
            if (a->kind != APP_KIND_TRACK) return s->failed = 1, 0;
            view_to_screen(&a->view, arg[0], arg[1], &sx, &sy);
            s->from_x = a->canvas_x + (float)sx, s->from_y = a->canvas_y + (float)sy;
        }
        if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
        if (p == 1) mouse_clicks(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y, 1);
        if (p == 2) mouse_clicks(win, SDL_EVENT_MOUSE_BUTTON_UP, s->from_x, s->from_y, 1);
        if (p == 3) mouse_clicks(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y, 2);
        if (p == 4) mouse_clicks(win, SDL_EVENT_MOUSE_BUTTON_UP, s->from_x, s->from_y, 2);
        if (p == 5 && mod_key != SDLK_UNKNOWN) key_event(win, mod_key, 0, SDL_KMOD_NONE);
        return p < 6;
    }
    if (strncmp(name, "plan-click:", 11) == 0) {   /* plan-click:X,Z: a click on the plan where track place (X, Z) is, in metres */
        if (p == 0) {
            double sx, sy;
            if (a->kind != APP_KIND_TRACK) return s->failed = 1, 0;
            view_to_screen(&a->view, arg[0], arg[1], &sx, &sy);
            s->from_x = a->canvas_x + (float)sx, s->from_y = a->canvas_y + (float)sy;
            mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
        }
        if (p == 1) mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y);
        if (p == 2) mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, s->from_x, s->from_y);
        return p < 3;
    }
    if (strncmp(name, "plan-drag:", 10) == 0) {   /* plan-drag:X,Z,X2,Z2: the left button held from the plan's place (X, Z) to (X2, Z2), in metres */
        if (p == 0) {
            double sx, sy, tx, ty;
            if (a->kind != APP_KIND_TRACK) return s->failed = 1, 0;
            view_to_screen(&a->view, arg[0], arg[1], &sx, &sy);
            view_to_screen(&a->view, arg[2], arg[3], &tx, &ty);
            s->from_x = a->canvas_x + (float)sx, s->from_y = a->canvas_y + (float)sy;
            s->to_x = a->canvas_x + (float)tx, s->to_y = a->canvas_y + (float)ty;
            mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
        }
        if (p == 1) mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y);
        if (p > 1 && p <= 1 + DRAG_MOVES) {
            const float f = (float)(p - 1) / DRAG_MOVES;
            mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x + f * (s->to_x - s->from_x), s->from_y + f * (s->to_y - s->from_y));
        }
        if (p == 2 + DRAG_MOVES) mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, s->to_x, s->to_y);
        return p < 3 + DRAG_MOVES;
    }
    if (strncmp(name, "strip-split:", 12) == 0 || strncmp(name, "strip-size:", 11) == 0 || strncmp(name, "strip-grab:", 11) == 0) {   /* strip-grab:K,DY: the splitter taken K pixels above the strip's top, dragged DY */   /* strip-split:DY the splitter between the Viewport and the Distance strip (the strip's top edge) dragged DY pixels (down is a lower strip) */
        if (p == 0) {
            if (!a->strip_win.drawn) return s->failed = 1, 0;
            const int grab = name[6] == 'g';
            s->from_x = a->strip_win.x + a->strip_win.w / 2, s->from_y = a->strip_win.y - (grab ? (float)arg[0] : 1.0f), s->to_x = s->from_x, s->to_y = s->from_y + (grab ? (float)arg[1] : name[7] == 'i' ? a->strip_win.h - (float)arg[0] : (float)arg[0]);   /* strip-size:H: to H pixels high, whatever it was */
            mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
        } else if (p == 1) {
            mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y);
        } else if (p <= 1 + DRAG_MOVES) {
            const float f = (float)(p - 1) / DRAG_MOVES;
            mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y + f * (s->to_y - s->from_y));
        } else if (p == 2 + DRAG_MOVES) {
            mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, s->to_x, s->to_y);
        }
        return p < 3 + DRAG_MOVES;
    }
    if (strncmp(name, "win-drag:", 9) == 0) {   /* win-drag:X,Y,X2,Y2 the left button held from one place of the window to another (a dock's splitter) */
        if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, (float)arg[0], (float)arg[1]);
        else if (p == 1) mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, (float)arg[0], (float)arg[1]);
        else if (p <= 1 + DRAG_MOVES) {
            const float f = (float)(p - 1) / DRAG_MOVES;
            mouse(win, SDL_EVENT_MOUSE_MOTION, (float)arg[0] + f * (float)(arg[2] - arg[0]), (float)arg[1] + f * (float)(arg[3] - arg[1]));
        } else if (p == 2 + DRAG_MOVES) mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, (float)arg[2], (float)arg[3]);
        return p < 3 + DRAG_MOVES;
    }
    if (strncmp(name, "pan:", 4) == 0) {   /* pan:DX,DY the Viewport panned as a trackpad does it: Option held, the left button pressed on empty canvas, dragged DX, DY screen pixels in four moves, let go */
        if (a->kind != APP_KIND_TRACK) return s->failed = 1, 0;
        if (p == 0) {
            if (!point_at(a, a->trace.count / 2, &s->from_x, &s->from_y)) return s->failed = 1, 0;
            s->from_x += 120;   /* 120 pixels right of the middle point: canvas, and no point there in a test's project (a straight road) */
            s->to_x = s->from_x + (float)arg[0], s->to_y = s->from_y + (float)arg[1];
            key_event(win, SDLK_LALT, 1, SDL_KMOD_LALT);
            mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
        } else if (p == 1) {
            mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y);
        } else if (p <= 1 + DRAG_MOVES) {
            const float f = (float)(p - 1) / DRAG_MOVES;
            mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x + f * (s->to_x - s->from_x), s->from_y + f * (s->to_y - s->from_y));
        } else if (p == 2 + DRAG_MOVES) {
            mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, s->to_x, s->to_y);
        } else if (p == 3 + DRAG_MOVES) {
            key_event(win, SDLK_LALT, 0, SDL_KMOD_NONE);
        }
        return p < 4 + DRAG_MOVES;
    }
    if (strncmp(name, "profile-click:", 14) == 0) {   /* profile-click:I,DX: a click on the profile DX pixels right of point I's mark (DX past the mark's reach: a place between two points) */
        if (p == 0 && !mark_at(a, (int)arg[0], &s->from_x, &s->from_y)) return s->failed = 1, 0;
        if (p == 0) s->from_x += (float)arg[1];
        if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
        if (p == 1) mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y);
        if (p == 2) mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, s->from_x, s->from_y);
        return p < 3;
    }
    if (strncmp(name, "strip-dblclick:", 15) == 0) {   /* strip-dblclick:I: a double click on point I's mark in the strip's profile */
        if (p == 0 && !mark_at(a, (int)arg[0], &s->from_x, &s->from_y)) return s->failed = 1, 0;
        if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
        if (p == 1) mouse_clicks(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y, 1);
        if (p == 2) mouse_clicks(win, SDL_EVENT_MOUSE_BUTTON_UP, s->from_x, s->from_y, 1);
        if (p == 3) mouse_clicks(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y, 2);
        if (p == 4) mouse_clicks(win, SDL_EVENT_MOUSE_BUTTON_UP, s->from_x, s->from_y, 2);
        return p < 5;
    }
    if (strcmp(name, "dash-photos") == 0) {   /* dash-photos: the Preview's Take dash photos, then waited for */
        if (p == 0 && !a->dash.active && !app_dash_start(a)) return s->failed = 1, 0;   /* the button may have started them */
        if (p >= SHEET_FRAMES) return fprintf(stderr, "--steps dash-photos: they did not end\n"), s->failed = 1, 0;
        return a->dash.active;
    }
    if (strcmp(name, "ab") == 0) {   /* ab: "A/B with the original" (its button may have started it), waited for until the window has both photos */
        if (p == 0 && a->build_again != NULL) app_build_wait(a);   /* a track's button builds it first, off the window's thread; the photos are asked for when that ends */
        if (p == 0 && !a->ab.open && !app_ab_busy(a) && !app_ab_start(a)) return s->failed = 1, 0;
        if (p >= SHEET_FRAMES) return fprintf(stderr, "--steps ab: it did not end\n"), s->failed = 1, 0;
        if (app_ab_busy(a)) return 1;
        if (!a->ab.open) return fprintf(stderr, "--steps ab: %s\n", a->status), s->failed = 1, 0;
        return 0;
    }
    if (strcmp(name, "sheet") == 0) {   /* sheet: the car's sheet started, then waited for (a sheet is a few photos of a game run) */
        if (p == 0 && !app_sheet_start(a)) return s->failed = 1, 0;
        if (p >= SHEET_FRAMES) return fprintf(stderr, "--steps sheet: it did not end\n"), s->failed = 1, 0;
        return app_sheet_busy(a);
    }
    if (strncmp(name, "ui-focus:", 9) == 0) {   /* ui-focus:WINDOW the docked window brought to the front (its panel draws from the next frame; the step waits for it) */
        if (p == 0) ui_probe_focus(name + 9);
        return p < 2;
    }
    if (strncmp(name, "ui-text:", 8) == 0) {   /* ui-text:TEXT typed into the box that has the focus (a click on it first; Backspace keys clear what it holds), as the keyboard's text events */
        if (p == 0) {
            SDL_Event ev;
            memset(&ev, 0, sizeof ev);
            ev.type = SDL_EVENT_TEXT_INPUT;
            ev.text.windowID = SDL_GetWindowID(win);
            ev.text.text = name + 8;
            SDL_PushEvent(&ev);
        }
        return p < 2;
    }
    if (strncmp(name, "ui-tip:", 7) == 0) {   /* ui-tip:W the mouse moved over the widget W (a disabled one too) and left there a few frames: what it says is printed, `ui tip: W: TEXT` ("none" when it says nothing): a test of the reasons on disabled buttons */
        float wx, wy, ww, wh;
        if (!ui_probe_find(name + 7, &wx, &wy, &ww, &wh)) {
            if (p == 0 && s->ui_wait++ < (s->ui_patience > 0 ? s->ui_patience : UI_WAIT_FRAMES)) return s->phase = 0, 1;
            if (p == 0) fprintf(stderr, "--steps %s: no such widget drawn\n", name);
            return s->failed = 1, 0;
        }
        s->ui_wait = 0;
        if (p == 0) why_disabled_forget(), mouse(win, SDL_EVENT_MOUSE_MOTION, wx + ww * 0.5f, wy + wh * 0.5f);
        if (p == 3) fprintf(stdout, "ui tip: %s: %s\n", name + 7, why_disabled_seen());
        return p < 4;
    }
    if (strncmp(name, "ui-rect:", 8) == 0) {   /* ui-rect:W prints where the widget W is drawn, in window pixels: `ui rect: W x y w h` (a test of the layout: a picture that fits the panel) */
        float rx, ry, rw, rh;
        if (!ui_probe_find(name + 8, &rx, &ry, &rw, &rh)) {
            if (library_window_reading()) return s->phase = 0, 1;
            if (p == 0) fprintf(stderr, "--steps %s: no such widget drawn\n", name);
            return s->failed = 1, 0;
        }
        if (p == 0) fprintf(stdout, "ui rect: %s %.0f %.0f %.0f %.0f\n", name + 8, rx, ry, rw, rh);
        return p < 1;
    }
    if (strncmp(name, "ui-absent:", 10) == 0) {   /* ui-absent:W fails when the widget W is drawn: a test that a row is not there, in the same run as the ones that are */
        float rx, ry, rw, rh;
        const int found = ui_probe_find(name + 10, &rx, &ry, &rw, &rh);
        if (!found && library_window_reading()) return s->phase = 0, 1;   // not absent yet: it may be a row still being read
        if (found) {
            if (p == 0) fprintf(stderr, "--steps %s: the widget is drawn\n", name);
            return s->failed = 1, 0;
        }
        return p < 1;
    }
    if (strncmp(name, "ui-", 3) == 0) {   /* ui-click:W the widget W clicked in its middle; ui-at:W,F a click F (0..1) of its width along (a slider, a bar's cell); ui-hover:W,F the pointer there, no click; ui-span:W,F0,F1 pressed at F0, dragged, let go at F1 (ui-rspan, ui-mspan: the right, the middle button) */
        const char *colon = strchr(name, ':');
        float wx = 0, wy = 0, ww = 0, wh = 0;
        const int found = colon != NULL && ui_probe_find(colon + 1, &wx, &wy, &ww, &wh);
        if (p == 0) {   /* the mouse goes in once the widget has been where it is for UI_STILL_FRAMES frames: a panel that is still laying itself out (a slow machine, a picture that arrives) moves it under the click */
            s->ui_still = found && wx == s->ui_x && wy == s->ui_y && ww == s->ui_w && wh == s->ui_h ? s->ui_still + 1 : 0;
            s->ui_x = wx, s->ui_y = wy, s->ui_w = ww, s->ui_h = wh;
            if ((!found || s->ui_still < UI_STILL_FRAMES) && s->ui_wait++ < (s->ui_patience > 0 ? s->ui_patience : UI_WAIT_FRAMES)) return s->phase = 0, 1;
            s->ui_wait = s->ui_still = 0;
        }
        if (!found && p == 0) {
            fprintf(stderr, "--steps %s: no such widget drawn\n", name);
            return s->failed = 1, 0;
        }
        if (!found) wx = s->ui_x, wy = s->ui_y, ww = s->ui_w, wh = s->ui_h;   /* gone under the press (a menu that opens, an item that closes it): the click ends where it began */
        if (strncmp(name, "ui-wheel", 8) == 0) {   /* ui-wheel:W,N the mouse wheel N notches over the widget (up is positive); ui-wheel-shift with Shift held, ui-wheel-mac the same as a Mac sends it, sideways */
            const float x = wx + 0.5f * ww, y = wy + 0.5f * wh;
            const int mac = strncmp(name, "ui-wheel-mac", 12) == 0, shift = mac || strncmp(name, "ui-wheel-shift", 14) == 0;
            if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, x, y);
            else if (p == 1 && shift) key_event(win, SDLK_LSHIFT, 1, SDL_KMOD_LSHIFT);
            else if (p == 2) wheel(win, x, y, mac ? (float)-arg[0] : 0.0f, mac ? 0.0f : (float)arg[0]);
            else if (p == 4 && shift) key_event(win, SDLK_LSHIFT, 0, SDL_KMOD_NONE);
            return p < 5;
        }
        if (strncmp(name, "ui-hover", 8) == 0) {   /* ui-hover:W,F the mouse F (0..1) of the widget's width along, not pressed */
            if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, wx + (float)arg[0] * ww, wy + 0.5f * wh);
            return p < 3;
        }
        if (strncmp(name, "ui-dblclick", 11) == 0) {   /* ui-dblclick:W two clicks on the widget's middle, as the mouse sends them */
            const float x = wx + 0.5f * ww, y = wy + 0.5f * wh;
            if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, x, y);
            else if (p < 5) mouse_clicks(win, p % 2 == 1 ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP, x, y, p < 3 ? 1 : 2);
            return p < 5;
        }
        if (strncmp(name, "ui-vspan", 8) == 0) {   /* ui-vspan:W,F0,F1 pressed F0 of the widget's height down, dragged, let go at F1 (outside it: under 0 or over 1) */
            const float x = wx + 0.5f * ww, y0 = wy + (float)arg[0] * wh, y1 = wy + (float)arg[1] * wh;
            pressed = SDL_BUTTON_LEFT;
            if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, x, y0);
            else if (p == 1) mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y0);
            else if (p <= 1 + DRAG_MOVES) mouse(win, SDL_EVENT_MOUSE_MOTION, x, y0 + (float)(p - 1) / DRAG_MOVES * (y1 - y0));
            else if (p == 2 + DRAG_MOVES) mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, x, y1);
            return p < 3 + DRAG_MOVES;
        }
        if (strncmp(name, "ui-lift", 7) == 0) {   /* ui-lift:W,F0,F1 ui-vspan with the right button and Shift held */
            const float x = wx + 0.5f * ww, y0 = wy + (float)arg[0] * wh, y1 = wy + (float)arg[1] * wh;
            pressed = SDL_BUTTON_RIGHT;
            if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, x, y0);
            else if (p == 1) key_event(win, SDLK_LSHIFT, 1, SDL_KMOD_LSHIFT), mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y0);
            else if (p <= 1 + DRAG_MOVES) mouse(win, SDL_EVENT_MOUSE_MOTION, x, y0 + (float)(p - 1) / DRAG_MOVES * (y1 - y0));
            else if (p == 2 + DRAG_MOVES) mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, x, y1);
            else if (p == 3 + DRAG_MOVES) key_event(win, SDLK_LSHIFT, 0, SDL_KMOD_NONE), pressed = SDL_BUTTON_LEFT;
            return p < 4 + DRAG_MOVES;
        }
        const int right = strncmp(name, "ui-rspan", 8) == 0, middle = strncmp(name, "ui-mspan", 8) == 0;
        const int span = right || middle || strncmp(name, "ui-span", 7) == 0;
        pressed = right ? SDL_BUTTON_RIGHT : middle ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT;
        const double f0 = strncmp(name, "ui-click", 8) == 0 ? 0.5 : arg[0], f1 = span ? arg[1] : f0;
        const float y = wy + wh * 0.5f, x0 = wx + (float)f0 * ww, x1 = wx + (float)f1 * ww;
        if (p == 0) mouse(win, SDL_EVENT_MOUSE_MOTION, x0, y);
        else if (p == 1) mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, x0, y);
        else if (span && p <= 1 + DRAG_MOVES) mouse(win, SDL_EVENT_MOUSE_MOTION, x0 + (float)(p - 1) / DRAG_MOVES * (x1 - x0), y);
        else if (p == (span ? 2 + DRAG_MOVES : 2)) mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, x1, y);
        if (p >= (span ? 2 + DRAG_MOVES : 2)) pressed = SDL_BUTTON_LEFT;
        return p < (span ? 3 + DRAG_MOVES : 3);
    }
    if (strncmp(name, "key:", 4) == 0) return key_frames(s, win, name + 4, p);
    if (strncmp(name, "key-lost:", 9) == 0) {   /* a key that goes down and whose up never reaches the window */
        const SDL_Keycode code = SDL_GetKeyFromName(name + 9);
        if (code == SDLK_UNKNOWN) return s->failed = 1, 0;
        key_event_from(win, 0, code, 1, SDL_KMOD_NONE);   /* as a keyboard sends it: the window asks the real one whether it is still down */
        return 0;
    }
    if (strncmp(name, "click:", 6) == 0 || strstr(name, "-click:") != NULL) {   /* shift-click, cmd-click: the modifier held around it */
        SDL_Keycode mod_key;
        SDL_Keymod mod;
        const char *rest;
        held(name, &mod_key, &mod, &rest);
        if (p == 0 && !point_at(a, (int)arg[0], &s->from_x, &s->from_y)) return s->failed = 1, 0;
        x = s->from_x, y = s->from_y;
        if (p == 0 && mod_key != SDLK_UNKNOWN) key_event(win, mod_key, 1, mod);
        if (p == 1) mouse(win, SDL_EVENT_MOUSE_MOTION, x, y);
        if (p == 2) mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
        if (p == 3) mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
        if (p == 4 && mod_key != SDLK_UNKNOWN) key_event(win, mod_key, 0, SDL_KMOD_NONE);
        return p < 5;
    }
    if (strncmp(name, "box", 3) == 0 && p == 0) {   /* box:X0,Z0,X1,Z1: the corners from track places, then the drag's frames */
        if (a->kind != APP_KIND_TRACK) return s->failed = 1, 0;
        double sx, sy;
        view_to_screen(&a->view, arg[0], arg[1], &sx, &sy);
        s->from_x = a->canvas_x + (float)sx, s->from_y = a->canvas_y + (float)sy;
        view_to_screen(&a->view, arg[2], arg[3], &sx, &sy);
        s->to_x = a->canvas_x + (float)sx, s->to_y = a->canvas_y + (float)sy;
        mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
        return 1;
    }
    if (strcmp(name, "strip") == 0) {   /* the Distance strip's tab to the front: set now, drawn by the next frame, which this step waits for */
        if (p == 0) a->focus_strip = 1;
        return p < 2;
    }
    /* drag:I,DX,DY: to the point, down, DRAG_MOVES moves, up; drag-near:I,J,M the same to M metres before point J on the way from I */
    if (p == 0) {
        const int profile = strncmp(name, "profile-", 8) == 0;   /* profile-drag:I,DY: point I's mark in the strip's profile, dragged DY pixels (down is lower) */
        if (!(profile ? mark_at(a, (int)arg[0], &s->from_x, &s->from_y) : point_at(a, (int)arg[0], &s->from_x, &s->from_y))) return s->failed = 1, 0;
        if (profile) s->to_x = s->from_x, s->to_y = s->from_y + (float)arg[1];
        else if (strncmp(name, "drag-near", 9) == 0 && !near_point(a, (int)arg[0], (int)arg[1], arg[2], s)) return s->failed = 1, 0;
        if (!profile && strncmp(name, "drag-near", 9) != 0) s->to_x = s->from_x + (float)arg[1], s->to_y = s->from_y + (float)arg[2];
        mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x, s->from_y);
    } else if (p == 1) {
        mouse(win, SDL_EVENT_MOUSE_BUTTON_DOWN, s->from_x, s->from_y);
    } else if (p <= 1 + DRAG_MOVES) {
        if (p == 2 && strncmp(name, "profile-fine", 12) == 0) key_event(win, SDLK_LSHIFT, 1, SDL_KMOD_LSHIFT);   /* profile-fine:I,DY: the same with Shift held during the drag (a tenth as far) */
        const float f = (float)(p - 1) / DRAG_MOVES;
        mouse(win, SDL_EVENT_MOUSE_MOTION, s->from_x + f * (s->to_x - s->from_x), s->from_y + f * (s->to_y - s->from_y));
    } else if (p == 2 + DRAG_MOVES) {
        mouse(win, SDL_EVENT_MOUSE_BUTTON_UP, s->to_x, s->to_y);
        if (strncmp(name, "profile-fine", 12) == 0) key_event(win, SDLK_LSHIFT, 0, SDL_KMOD_NONE);
    }
    return p < 3 + DRAG_MOVES;
}

void steps_frame(Steps *s, App *a, SDL_Window *win)
{
    s->frames++;
    if (library_window_reading()) s->ui_wait = 0;   // a widget that is not there yet may be a row of the workspace still being read
    while (steps_running(s)) {
        if (step_waits(s, a)) return;
        const char *name = s->name[s->at];
        const double *arg = s->arg[s->at];
        const int done = steps_at_once(a, name, arg);
        if (done == 0) {
            fprintf(stderr, "--steps: %s did nothing (%s)\n", name, a->status);
            s->failed = 1;
            return;
        }
        if (done == 1) {
            s->at++;
            continue;
        }
        if (s->frames < SETTLED_FRAMES) return;
        if (by_frames(s, a, win, name, arg)) return;   /* its events go in with the next frame */
        if (s->failed) {
            if (strncmp(name, "race-", 5) != 0) fprintf(stderr, "--steps: %s cannot be done (no such key or point)\n", name);
            return;
        }
        s->at++, s->phase = 0;
        return;   /* the frame after the step's last event drew what it did: the next step starts with the next frame */
    }
}
