/* Finding the game and installing the package into it (split from app.c) */
#include "app.h"
#include "app_internal.h"
#include "aw6_import.h"
#include "track_tex.h"
#include "edit_seq.h"
#include "track_kit_project.h"
#include "studio_log.h"

#include "build.h"
#include "library.h"
#include "game_find.h"
#include "car_export_kit.h"
#include "formats/car_kit_paths.h"
#include "formats/car_piece.h"
#include "studio/car_card.h"

#include <sys/stat.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void set_status(App *a, const char *text)
{
    snprintf(a->status, sizeof a->status, "%s", text);
}

static int game_missing_status(App *a, const char *what)
{
    snprintf(a->status, sizeof a->status, "%sthe game was not found: copy Spirited Drive and Spirited Drive Studio to Applications, pick it with Locate game, or start the editor with --game PATH (looked at %s)",
             what, a->game_tried[0] != '\0' ? a->game_tried : a->game);
    return 0;
}

/* the game's program can be opened (a file the player's system lets this one read; whether it runs is the exec's to say) */
static int game_there(const App *a)
{
    FILE *f = fopen(a->game, "rb");
    if (f == NULL) return 0;
    fclose(f);
    return 1;
}

/* asked while drawing (the start screen's status bar, the settings): looked up when the path changes and at most once a second, never every frame (the game may be on a network folder) */
int app_game_found(const App *a)
{
    static char path[sizeof a->game];
    static time_t looked;
    static int found;
    const time_t now = time(NULL);
    if (now != looked || strcmp(path, a->game) != 0) {
        snprintf(path, sizeof path, "%s", a->game);
        looked = now;
        found = game_there(a);
    }
    return found;
}

/* the folder the memo files are in ("Spirited Drive Studio" in Documents) does not exist on a clean machine: made before the first write, or neither the located game nor the answer is kept and the question comes back at every start */
static void memo_folder_make(const char *file)
{
    char dir[APP_PATH + 8];
    snprintf(dir, sizeof dir, "%s", file);
    char *slash = strrchr(dir, '/');
    if (slash != NULL && slash != dir) *slash = '\0', mkdir(dir, 0777);
}

void app_set_game_lookup(App *a, const char *tried, const char *memo)
{
    snprintf(a->game_tried, sizeof a->game_tried, "%s", tried != NULL ? tried : "");
    snprintf(a->game_memo, sizeof a->game_memo, "%s", memo != NULL ? memo : "");
}

int app_set_game(App *a, const char *picked)
{
    char program[APP_PATH];
    if (!game_find_program_of(picked, program, sizeof program)) {
        snprintf(a->status, sizeof a->status, "locate game: %s is not Spirited Drive (pick the game's .app or program)", picked != NULL ? picked : "nothing");
        return 0;
    }
    FILE *f = fopen(program, "rb");
    if (f == NULL) {
        snprintf(a->status, sizeof a->status, "locate game: no game program at %s", program);
        return 0;
    }
    fclose(f);
    snprintf(a->game, sizeof a->game, "%s", program);
    if (a->game_memo[0] != '\0') {
        memo_folder_make(a->game_memo);
        FILE *m = fopen(a->game_memo, "wb");
        if (m != NULL) fprintf(m, "%s\n", program), fclose(m);
    }
    snprintf(a->status, sizeof a->status, "the game is %s", program);
    return 1;
}

int app_check_game(App *a)
{
    return game_there(a) || game_missing_status(a, "");
}

static void install_again(App *a) { (void)app_install(a); }

static int install_start(App *a);

int app_install(App *a)
{
    studio_log_action("install", a->zip);
    return studio_log_result("install", install_start(a), a->status);
}

static int install_start(App *a)
{
    struct stat st;
    if (!app_car_is_kit(a) && a->kind != APP_KIND_KIT && a->kind != APP_KIND_IMPORT && !app_track_open(a)) return 0;
    if (!game_there(a)) return game_missing_status(a, "install: ");
    if (app_car_is_kit(a) && car_piece_stem_is_original(a->car.info.stem)) return set_status(a, "install: an original car is the game's own: it is not installed (look at it, retouch its masks, take a photo)"), 0;
    if (app_car_is_kit(a)) {   /* the kit's package is the one its last build made; it is there from an earlier session too */
        if (car_build_job_busy(&a->car_build)) return set_status(a, "install: the car is being built: wait for it to end"), 0;
        if (!app_car_zip_path(a, a->zip, sizeof a->zip) || stat(a->zip, &st) != 0) {
            a->zip[0] = '\0';
            return set_status(a, "Zip first (Deliver > Zip): install takes that zip"), 0;
        }
    }
    if (a->kind == APP_KIND_IMPORT) {   /* Install needs no Zip first */
        const int b = app_build_async(a, install_again);
        if (b != APP_BUILT) return b == APP_BUILD_STARTED;
    }
    if (a->zip[0] == '\0') {
        set_status(a, "Zip first (Deliver > Zip, or B): install takes that zip");
        return 0;
    }
    if (install_job_busy(&a->install)) return set_status(a, "install: one is running already"), 0;
    if (car_race_busy(&a->race)) return set_status(a, "install: a drive is running: wait for it to end, or press Stop"), 0;
    char why[APP_MSG];
    if (!install_job_start(&a->install, a->game, a->zip, a->user, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "install failed: %s", why);
        return 0;
    }
    set_status(a, "installing...");
    return 1;
}

int app_install_poll(App *a)
{
    if (!install_job_busy(&a->install)) return 0;
    if (install_job_poll(&a->install)) return 1;
    if (a->install.ok) {
        snprintf(a->status, sizeof a->status, "installed into %s", a->user[0] != '\0' ? a->user : "the game's player folder");
        char next[MOD_INI_VERSION_MAX + 1];
        if (a->kind == APP_KIND_CAR && install_version_unraised(a->install.run.log)) {   /* the game kept the old version: the person raises it (was Rehacer's offer) */
            const size_t n = strlen(a->status);
            if (car_edit_version_next(a->edit.now.value[CE_VERSION], next, sizeof next))
                snprintf(a->status + n, sizeof a->status - n, "; the game says the files changed but the version did not: raise Version in the Car tab to %s", next);
            else snprintf(a->status + n, sizeof a->status - n, "; the game says the files changed but the version did not: raise Version in the Car tab");
        } else {   /* installing only makes a piece available (docs/modding.md, Editions) */
            const size_t n = strlen(a->status);
            snprintf(a->status + n, sizeof a->status - n, "; off until an edition lists it, Restomod only (Stock and Restored load no mods)");
        }
    } else {
        snprintf(a->status, sizeof a->status, "install failed: %s", a->install.why);
    }
    return 0;
}

void app_install_stop(App *a)
{
    install_job_stop(&a->install);
}

int app_install_busy(const App *a)
{
    return install_job_busy(&a->install);
}
