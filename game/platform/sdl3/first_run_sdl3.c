/* port: see platform/first_run.h. */
#include "game/platform/first_run.h"

#include "game/platform/platform.h"
#include "game/sys/data_check.h"
#include "game/sys/data_copy.h"
#include "game/sys/dialog_text.h"
#include "game/sys/first_profile.h"
#include "game/sys/first_run_flow.h"
#include "game/sys/game_name.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/sys/port_stats.h"
#include "game/sys/port_usage.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <string.h>
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <signal.h>
#include <unistd.h>
#endif

bool first_run_user_copy(char *out, size_t out_size)
{
    char dir[1024];
    if (!platform_user_dir(dir, sizeof dir)) return false;   /* --user DIR, $TNFS_PREF_DIR or the OS's: the same one as the settings and the log */
    snprintf(out, out_size, "%sgamedata", dir);
    return true;
}

/* Windows' message box puts the first button on the right; the labels are listed left to right (the profile window's Stock, Restored, Restomod): there the order is asked for.
 * macOS keeps what it does today. */
static SDL_MessageBoxFlags box_flags(void)
{
#ifdef _WIN32
    return SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
#else
    return SDL_MESSAGEBOX_INFORMATION;
#endif
}

/* port: SIGTERM and SIGHUP (kill, logout, a system shutdown) while a box or a file chooser is open end the game at once: SDL's handler turns them into a quit event
 * that nobody reads there, and nothing is being written. Between the two calls only; SDL's handlers come back after. */
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
typedef struct {
    struct sigaction term, hup;
} Signals;

static void leave_now(int sig) { (void)sig, _exit(0); }

static void leave_on_signal(Signals *old)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = leave_now;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTERM, &sa, &old->term);
    sigaction(SIGHUP, &sa, &old->hup);
}

static void signals_back(const Signals *old)
{
    sigaction(SIGTERM, &old->term, NULL);
    sigaction(SIGHUP, &old->hup, NULL);
}
#else
typedef int Signals;
static void leave_on_signal(Signals *old) { (void)old; }
static void signals_back(const Signals *old) { (void)old; }
#endif

/* development builds only: TNFS_FIRST_RUN_BOX stands in for the message box itself, so a headless test walks the wizard's own code: "quit" a box shown and closed
 * (the last button, Quit), "done-yes" / "done-no" a game installed without choosing or copying anything, then Yes / No to the usage data question,
 * "none" a box that cannot be shown,
 * "pick-none" the first button pressed and the chooser after it cancelled, "wait" a box that stays open, "pick-wait" the first button pressed and a chooser that never
 * answers; NULL: the real box */
static const char *box_stand_in(void)
{
#ifdef TNFS_SOURCE_DIR
    return SDL_getenv("TNFS_FIRST_RUN_BOX");
#else
    return NULL;
#endif
}

/* SDL's message box on Wayland is zenity's alone (KDE and others come without it): with the video driver down SDL can be asked for the X11 one, which draws its own box
 * (XWayland) with nothing installed. 1 shown and answered; 0 and the log says why. */
static bool show_box_read(const SDL_MessageBoxData *box, int *pressed)
{
    const char *const stand_in = box_stand_in();
    if (stand_in != NULL) {
        const bool shown = strcmp(stand_in, "none") != 0;
        const char *const seen = strcmp(box->title, FIRST_RUN_USAGE_TITLE) == 0 ? "usage box seen" : "start box seen";
        port_log("first run: %s (%s)\n", shown ? seen : "no message box", box->title);
        if (strncmp(stand_in, "done-", 5) == 0 || strncmp(stand_in, "pick-", 5) == 0) *pressed = 0;   /* a finished install goes past the start box */
        while (strcmp(stand_in, "wait") == 0) SDL_Delay(30);
        return shown;
    }
    if (SDL_ShowMessageBox(box, pressed)) return true;
    port_log("first run: no message box (%s): %s\n", box->title, SDL_GetError());
    const char *const driver = SDL_GetCurrentVideoDriver();
    if (driver == NULL || strcmp(driver, "wayland") != 0) return false;
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "x11", SDL_HINT_OVERRIDE);   /* over SDL_VIDEO_DRIVER too, for this box only */
    const bool shown = SDL_ShowMessageBox(box, pressed);
    if (!shown) port_log("first run: no message box without the video driver either: %s\n", SDL_GetError());
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) port_log("first run: the video driver did not come back: %s\n", SDL_GetError());
    return shown;
}

static bool show_box(const SDL_MessageBoxData *box, int *pressed)
{
    Signals old;
    leave_on_signal(&old);
    const bool shown = show_box_read(box, pressed);
    signals_back(&old);
    return shown;
}

/* a message box with up to three buttons: the index of the one pressed (the last when it is closed, or when no box could be shown: `shown` says which), left to right
 * in the order given */
static int ask_seen(const char *title, const char *text, const char *const labels[], int count, bool *shown)
{
    SDL_MessageBoxButtonData buttons[3];
    for (int i = 0; i < count; i++) {
        buttons[i] = (SDL_MessageBoxButtonData){ i == 0 ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : (i == count - 1 ? SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT : 0), i, labels[i] };
    }
    char wrapped[2400];
    dialog_wrap(text, DIALOG_LINE_MAX, wrapped, sizeof wrapped);
    const SDL_MessageBoxData box = { box_flags(), NULL, title, wrapped, count, buttons, NULL };
    int pressed = count - 1;
    *shown = show_box(&box, &pressed);
    return *shown ? pressed : count - 1;
}

static int ask(const char *title, const char *text, const char *const labels[], int count)
{
    bool shown = false;
    return ask_seen(title, text, labels, count, &shown);
}

/* the run's counting (game/sys/first_run_flow.h) */
static FirstRunFlow flow;

/* the usage data question: Yes and No of the same weight, no button for Return; closed: No. 1 or 0 the answer, -1 when it could not be shown */
static int ask_for_usage(const char *lead)
{
    static const SDL_MessageBoxButtonData BUTTONS[2] = { { 0, 0, FIRST_RUN_BUTTON_YES }, { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 1, FIRST_RUN_BUTTON_NO } };
    char wrapped[1200];
    char text[1600];
    snprintf(text, sizeof text, "%s%s", lead, FIRST_RUN_USAGE_TEXT);
    dialog_wrap(text, DIALOG_LINE_MAX, wrapped, sizeof wrapped);
    const SDL_MessageBoxData box = { box_flags(), NULL, FIRST_RUN_USAGE_TITLE, wrapped, 2, BUTTONS, NULL };
    int pressed = 1;
    if (!show_box(&box, &pressed)) return -1;
    const char *const stand_in = box_stand_in();
    if (stand_in != NULL) pressed = strcmp(stand_in, "done-yes") == 0 ? 0 : 1;
    return pressed == 0;
}

/* port (profiles): the three profiles as buttons, Stock, Restored, Restomod (the Game Mode selector's order), Restored '96 the one Return and Escape take, with what each
 * changes (game/sys/first_profile.h); the choice is kept in port.cfg */
static void choose_profile(void)
{
    Profile order[FIRST_PROFILE_COUNT];
    first_profile_order(order);
    char text[2000];
    first_profile_text(text, sizeof text);
    SDL_MessageBoxButtonData buttons[FIRST_PROFILE_COUNT];
    for (int i = 0; i < FIRST_PROFILE_COUNT; i++)
        buttons[i] = (SDL_MessageBoxButtonData){ i == FIRST_PROFILE_DEFAULT ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT : 0, i, port_profile_title(order[i]) };
    const SDL_MessageBoxData box = { box_flags(), NULL, "Pick your profile", text, FIRST_PROFILE_COUNT, buttons, NULL };
    int pressed = FIRST_PROFILE_DEFAULT;
    if (!show_box(&box, &pressed) || pressed < 0 || pressed >= FIRST_PROFILE_COUNT) pressed = FIRST_PROFILE_DEFAULT;
    first_run_flow_profile(&flow, order[pressed]);
}

typedef struct {
    SDL_AtomicInt done;   /* the dialog may answer on a thread of its own */
    bool failed;          /* no chooser could be shown (a cancel is not a failure) */
    char why[200];
    char path[1024];
} Picked;

static void picked_path(void *user, const char *const *list, int filter)
{
    (void)filter;
    Picked *p = user;
    p->path[0] = '\0';
    if (list == NULL) p->failed = true, snprintf(p->why, sizeof p->why, "%s", SDL_GetError());   /* SDL's error is the answering thread's */
    else if (list[0] != NULL) snprintf(p->path, sizeof p->path, "%s", list[0]);
    SDL_SetAtomicInt(&p->done, 1);
}

static bool no_chooser;   /* a chooser could not be shown: the wizard failed, the player gave nothing up */

/* the dialog's answer waited for: the path chosen into `out`; false for none, and a chooser that could not be shown is said (on a Linux with neither a desktop portal nor
 * zenity the wizard would just close) */
static bool wait_picked(Picked *p, char *out, size_t out_size)
{
    Signals old;
    leave_on_signal(&old);
    while (!SDL_GetAtomicInt(&p->done)) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {}
        SDL_Delay(30);
    }
    signals_back(&old);
    if (p->failed) {
        no_chooser = true;
        static const char *const QUIT[] = { FIRST_RUN_BUTTON_QUIT };
        port_log("first run: no file chooser: %s\n", p->why);
        ask("No window to choose the files", FIRST_RUN_NO_CHOOSER_TEXT, QUIT, 1);
    }
    snprintf(out, out_size, "%s", p->path);
    return p->path[0] != '\0';
}

/* the folder the player picks ("" when none) */
static bool pick_folder(char *out, size_t out_size)
{
    Picked p = { 0 };
    const char *const stand_in = box_stand_in();
    if (stand_in != NULL) return strcmp(stand_in, "pick-wait") == 0 && wait_picked(&p, out, out_size);   /* "pick-none": cancelled */
    SDL_ShowOpenFolderDialog(picked_path, &p, NULL, NULL, false);
    return wait_picked(&p, out, out_size);
}

/* port (ISO): the .iso file the player picks ("" when none), one filter, no multiple selection */
static bool pick_iso(char *out, size_t out_size)
{
    static const SDL_DialogFileFilter FILTERS[] = { { "CD image", "iso" } };
    Picked p = { 0 };
    if (box_stand_in() != NULL) return false;   /* "pick-none": cancelled */
    SDL_ShowOpenFileDialog(picked_path, &p, NULL, FILTERS, 1, NULL, false);
    return wait_picked(&p, out, out_size);
}

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    int64_t total;
    bool closed;   /* by the player: the copy stops, and that is no failure */
} Bar;

static int draw_bar(void *user, int64_t bytes)
{
    Bar *b = user;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            b->closed = true;
            return 0;
        }
    }
    const float done = b->total > 0 ? (float)bytes / (float)b->total : 0.0f;
    SDL_SetRenderDrawColor(b->renderer, 24, 24, 24, 255);
    SDL_RenderClear(b->renderer);
    const SDL_FRect frame = { 20, 40, 440, 24 }, fill = { 22, 42, 436.0f * (done > 1.0f ? 1.0f : done), 20 };
    SDL_SetRenderDrawColor(b->renderer, 120, 120, 120, 255);
    SDL_RenderRect(b->renderer, &frame);
    SDL_SetRenderDrawColor(b->renderer, 220, 60, 40, 255);
    SDL_RenderFillRect(b->renderer, &fill);
    SDL_RenderPresent(b->renderer);
    return 1;
}

typedef enum { WIZARD_FOLDER, WIZARD_ISO } WizardSource;

/* the copy of a folder, or of the folder `root` inside an image, with the bar */
static bool copy_with_bar(WizardSource kind, const char *src, const char *root, const char *dest, bool *closed)
{
    Bar bar = { .total = kind == WIZARD_ISO ? data_copy_iso_size(src, root) : data_copy_size(src) };
    const bool window = SDL_CreateWindowAndRenderer(GAME_NAME ": copying the game's files", 480, 104, 0, &bar.window, &bar.renderer);
    if (!window) port_log("first run: no window for the progress bar (%s): copying without\n", SDL_GetError());
    DataCopyProgress progress = window ? draw_bar : NULL;
    const bool ok = (kind == WIZARD_ISO ? data_copy_iso(src, root, dest, progress, &bar) : data_copy_tree(src, dest, progress, &bar)) != 0;
    if (window) SDL_DestroyRenderer(bar.renderer), SDL_DestroyWindow(bar.window);
    *closed = bar.closed;
    return ok;
}

/* A file chosen as an ISO image that cannot be read as one: asks. 1 it reads, 0 choose again, -1 quit. */
static int iso_readable_or_ask(const char *chosen)
{
    char why[200] = { 0 };
    if (data_iso_readable(chosen, why, sizeof why)) return 1;
    static const char *const AGAIN[] = { FIRST_RUN_BUTTON_AGAIN, FIRST_RUN_BUTTON_QUIT };
    char text[1500];
    snprintf(text, sizeof text, "%s\n\nIt could not be read as an ISO image of a CD (%s). Choose the .iso of The Need for Speed SE (PC), or the CD or a folder.", chosen, why);
    port_log("first run: %s: %s\n", chosen, why);
    return ask("This is not a CD image", text, AGAIN, 2) == 0 ? 0 : -1;
}

/* A choice that is not the expected game's files: asks what to do with it; the answer (0 choose another, 1 use it anyway when it can be, else quit). */
static int ask_unexpected(const char *chosen, const DataCheck *c, WizardSource kind, const char *what)
{
    char text[800];
    snprintf(text, sizeof text, "%s\n\n%d of the %d key files are as in The Need for Speed SE (PC); %d are missing and %d are different.\n\n%s"
                                "It may be another edition, a modified copy, or the wrong %s.\n\n%s",
             chosen, c->matched, c->total, c->missing, c->different,
             c->first_different ? "NFS_WIN.EXE is one of the different files: it is not the PC Special Edition's, and the game will not start with it.\n\n" : "", what,
             data_can_use_anyway(c) ? "Use anyway keeps it as it is; the other button lets you choose again." : "Choose the folder or image of the PC Special Edition CD.");
    static const char *const OTHER_FOLDER[] = { FIRST_RUN_BUTTON_OTHER_FOLDER, FIRST_RUN_BUTTON_ANYWAY, FIRST_RUN_BUTTON_QUIT };
    static const char *const OTHER_IMAGE[] = { FIRST_RUN_BUTTON_OTHER_IMAGE, FIRST_RUN_BUTTON_ANYWAY, FIRST_RUN_BUTTON_QUIT };
    static const char *const OTHER_NONE_FOLDER[] = { FIRST_RUN_BUTTON_OTHER_FOLDER, FIRST_RUN_BUTTON_QUIT };
    static const char *const OTHER_NONE_IMAGE[] = { FIRST_RUN_BUTTON_OTHER_IMAGE, FIRST_RUN_BUTTON_QUIT };
    const char *const title = kind == WIZARD_ISO ? "This is not the expected image" : "This is not the expected folder";
    const int found = data_can_use_anyway(c);   /* the game's own files are there, only some differ (not the exe, which the game checks at every start): using it is possible */
    return found ? ask(title, text, kind == WIZARD_ISO ? OTHER_IMAGE : OTHER_FOLDER, 3)
                 : ask(title, text, kind == WIZARD_ISO ? OTHER_NONE_IMAGE : OTHER_NONE_FOLDER, 2);
}

/* The chosen files copied into the game's folder, with the profile asked once; false (and told) when the copy fails. */
static bool install_chosen(WizardSource kind, const char *chosen, const char *dest, bool *closed)
{
    DataCheck c;
    (void)(kind == WIZARD_ISO ? data_check_iso(chosen, &c) : data_check(chosen, &c));   /* the folder that holds the files (one level down, perhaps) */
    const char *const root = kind == WIZARD_ISO ? c.root : (c.root[0] != '\0' ? c.root : chosen);
    const bool ok = copy_with_bar(kind, kind == WIZARD_ISO ? chosen : root, kind == WIZARD_ISO ? c.root : "", dest, closed);
    if (ok && c.matched != c.total) (void)data_mark_accepted(dest, &c);   /* Use it anyway: the next start must not ask again */
    if (ok && !port_settings_profile_chosen()) choose_profile();   /* a file that already names a profile (a reinstall) keeps it */
    if (!ok) {
        static const char *const OK[] = { "OK" };
        char text[1500];
        snprintf(text, sizeof text, "The game's files could not be copied: %s. Nothing was kept; the next start asks again.", data_copy_error());
        ask("The copy failed", text, OK, 1);
    }
    return ok;
}

void first_run_tell(const char *title, const char *text)
{
    const char *const display = SDL_getenv("SDL_VIDEO_DRIVER");
    if (display != NULL && strcmp(display, "dummy") == 0 && box_stand_in() == NULL) return;
    const bool started = !(SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO);
    if (started && !SDL_Init(SDL_INIT_VIDEO)) {
        port_log("first run: no display for the message (%s): %s\n", title, SDL_GetError());
        return;
    }
    static const char *const OK[] = { "OK" };
    (void)ask(title, text, OK, 1);
    if (started) SDL_Quit();
}

int first_run_ask_usage(void (*answered)(int yes))
{
    const char *const display = SDL_getenv("SDL_VIDEO_DRIVER");
    if (display != NULL && strcmp(display, "dummy") == 0 && box_stand_in() == NULL) return 0;
    if (!SDL_Init(SDL_INIT_VIDEO)) return 0;
    first_run_flow_begin(&flow, NULL);
    const int usage = ask_for_usage(FIRST_PLAY_COUNTS_TEXT);   /* the line about the counts goes first: nothing is counted before it was seen */
    if (usage >= 0) first_run_flow_usage(&flow, usage, answered);
    SDL_Quit();
    return usage >= 0;
}

FirstRunResult first_run_setup(const char *dest, void (*seen)(void), bool ask_usage, void (*answered)(int yes))
{
    const char *const display = SDL_getenv("SDL_VIDEO_DRIVER");
    if (display != NULL && strcmp(display, "dummy") == 0 && box_stand_in() == NULL) return FIRST_RUN_FAILED;   /* a headless run has nobody to ask */
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        port_fatal("first run: no display: %s\n", SDL_GetError());
        return FIRST_RUN_FAILED;
    }
    const Uint64 began = SDL_GetTicks();
    first_run_flow_begin(&flow, seen);
    static const char *const START[] = { FIRST_RUN_BUTTON_CD, FIRST_RUN_BUTTON_ISO, FIRST_RUN_BUTTON_QUIT };
    bool shown = false;
    const int start = ask_seen(GAME_NAME, FIRST_RUN_START_TEXT, START, 3, &shown);
    if (shown) first_run_flow_shown(&flow);
    if (start != 0 && start != 1) {
        if (shown) first_run_flow_left(&flow);   /* closed with no copy chosen */
        first_run_flow_end(&flow, FIRST_RUN_OUTCOME_QUIT, (int)((SDL_GetTicks() - began) / 1000));
        SDL_Quit();
        return shown ? FIRST_RUN_CANCELLED : FIRST_RUN_FAILED;
    }
    no_chooser = false;
    const WizardSource kind = start == 1 ? WIZARD_ISO : WIZARD_FOLDER;
    const char *const what = kind == WIZARD_ISO ? "image" : "folder";
    first_run_flow_source(&flow, kind == WIZARD_ISO);
    char chosen[1024] = { 0 };
    const char *const stand_in = box_stand_in();
    const bool skipped = stand_in != NULL && strncmp(stand_in, "done-", 5) == 0;   /* a development build's: nothing chosen nor copied */
    bool done = skipped;
    bool closed = false;
    while (!done) {
        if (!(kind == WIZARD_ISO ? pick_iso(chosen, sizeof chosen) : pick_folder(chosen, sizeof chosen))) {
            first_run_flow_left(&flow);   /* the chooser closed: counted before any copy was offered */
            break;
        }
        first_run_flow_pick(&flow);
        if (kind == WIZARD_ISO) {   /* a file that is not an ISO image: renamed, cut short, empty */
            const int readable = iso_readable_or_ask(chosen);
            if (readable != 1) first_run_flow_unreadable_image(&flow);   /* an image that cannot be read */
            if (readable == 0) continue;
            if (readable < 0) break;
        }
        DataCheck c;
        if (kind == WIZARD_ISO ? data_check_iso(chosen, &c) : data_check(chosen, &c)) {
            done = true;
            break;
        }
        const int found = data_can_use_anyway(&c);   /* no "Use anyway" for a different NFS_WIN.EXE: the game would stop at every start */
        first_run_flow_rejected(&flow, &c);   /* a copy offered and not accepted as it is, by the reason the box gives */
        const int answer = ask_unexpected(chosen, &c, kind, what);
        if (answer == 1 && found) {
            first_run_flow_used_anyway(&flow);
            done = true;
            break;
        }
        if (answer != 0) break;
    }
    bool ok = skipped;
    if (done && !skipped) ok = install_chosen(kind, chosen, dest, &closed);
    const int seconds = (int)((SDL_GetTicks() - began) / 1000);   /* the question's own time is not the installing's */
    /* the usage data question comes last, to a player who has the game; the start box has said what the counters send */
    const int usage = ok && ask_usage ? ask_for_usage("") : -1;
    if (usage >= 0) first_run_flow_usage(&flow, usage, answered);
    first_run_flow_end(&flow, ok ? FIRST_RUN_OUTCOME_DONE : done ? FIRST_RUN_OUTCOME_COPY_FAILED : FIRST_RUN_OUTCOME_QUIT, seconds);
    SDL_Quit();
    if (ok) return FIRST_RUN_DONE;
    return (done ? closed : !no_chooser) ? FIRST_RUN_CANCELLED : FIRST_RUN_FAILED;
}
