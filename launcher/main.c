/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Spirited Drive Manager (tnfs-launcher): the optional program that manages the game's editions and mods.
 *
 *   tnfs-launcher [--user DIR] [--data DIR] [--game PROGRAM]
 *
 * --user is the player folder, as in the game; --game the game's program (by default the one chosen with Choose the game, else the game beside the
 * Manager, else where an installed game is).
 * For the tests, with no display: [--frames N] [--click WIDGET]... [--type TEXT]... [--shot FILE.png]. The clicks and the texts typed are sent as a mouse's and a
 * keyboard's, in the order given; "page: NAME" is printed at the start and after each, "why: TEXT" after one that was refused, "game ended: N" or "game not
 * started: why" for what Play did, "install: ..." for an install, and the run ends after N frames, the last of them and what was started, with a
 * "row: id|version|state|used=N|backups=N" line per mod of the Mods page (and "why: id: ..." for one that cannot be read, "licence: id: ..." for one whose card names it).
 * A --click of "drop:FILE" drops FILE on the window, one of "pick:PATH" answers the file dialog of Choose the game, "pickdir:PATH" the folder dialog of the data folder, "nochooser:cd" or "nochooser:data" answers that dialog as one that could not be shown, one "size:WxH" resizes the window (no smaller than its minimum), one of "key:NAME" presses and releases a key (an SDL key name), one of
 * "now:WIDGET" does not wait for what the catalogue still runs. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "game/platform/stats_sender.h"
#include "game/sys/appimage_menu.h"
#include "game/sys/edition_file.h"
#include "game/sys/mod_store.h"
#include "game/sys/port_old_files.h"
#include "game/sys/port_stats.h"
#include "game/sys/port_usage.h"
#include "game/sys/usage_run.h"
#include "game_find.h"
#include "data_choice.h"
#include "game_name.h"
#include "highlight_sound.h"
#include "platform/platform.h"
#include "game/sys/data_folder.h"
#include "tnfs_version.h"
#include "ui_probe.h"
#include "manager_gauge.h"
#include "manager_window.h"
#include "game/sys/file_url.h"

enum { PATH_CAP = 1024, MOST_CLICKS = 32 };

typedef struct {
    const char *user, *game, *shot;
    const char *data;   /* --data: the game's data is here, not a copy of ours; given to the game */
    const char *clicks[MOST_CLICKS];
    int typed[MOST_CLICKS];   /* 1: clicks[i] is text typed, not a widget's name */
    int click_count, frames;
    int first_play;   /* --first-play: the game opened us on a new install whose CD was copied before (Easy Setup): welcome, usage question, Play */
    int managed_updates;   /* --managed-updates: the game was started with it and opened us; Play gives it back to the game */
} Options;

static int options_read(int argc, char **argv, Options *o)
{
    for (int i = 1; i < argc; i++) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--user") == 0 && has_value) o->user = argv[++i];
        else if (strcmp(argv[i], "--managed-updates") == 0) o->managed_updates = 1;
        else if (strcmp(argv[i], "--first-play") == 0) o->first_play = 1;
        else if (strcmp(argv[i], "--game") == 0 && has_value) o->game = argv[++i];
        else if (strcmp(argv[i], "--data") == 0 && has_value) o->data = argv[++i];
        else if (strcmp(argv[i], "--shot") == 0 && has_value) o->shot = argv[++i];
        else if (strcmp(argv[i], "--frames") == 0 && has_value) o->frames = atoi(argv[++i]);
        else if (strcmp(argv[i], "--click") == 0 && has_value && o->click_count < MOST_CLICKS) o->clicks[o->click_count++] = argv[++i];
        else if (strcmp(argv[i], "--type") == 0 && has_value && o->click_count < MOST_CLICKS)
            o->typed[o->click_count] = 1, o->clicks[o->click_count++] = argv[++i];
        else {
            fprintf(stderr, "usage: tnfs-launcher [--user DIR] [--game PROGRAM]\n");
            return 0;
        }
    }
    return 1;
}

/* the game's player folder, as the game finds it (game/sys/data_folder.h) */
static void player_folder(const Options *o, char *out, size_t cap)
{
    DataFolder found;
    data_folder_find(o->user, &found);
    out[0] = '\0';   /* a folder location.cfg names that is not there: none, nothing is made or written */
    const char *const env = SDL_getenv("TNFS_PREF_DIR");
    if (found.state == DATA_FOLDER_GIVEN) SDL_snprintf(out, cap, "%s", o->user != NULL ? o->user : env);   /* a named folder stays as it was typed */
    else if (found.state == DATA_FOLDER_DEFAULT || found.state == DATA_FOLDER_MOVED) SDL_snprintf(out, cap, "%s", found.dir);
}

static int is_file(const char *path, void *ctx)
{
    (void)ctx;
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

/* --game, else the program the player chose while it is there, else the one beside the Manager, else where an installed game is */
static void game_program(const Options *o, const char *chosen, char *out, size_t cap)
{
    out[0] = '\0';
    if (o->game != NULL) {
        snprintf(out, cap, "%s", o->game);
        return;
    }
    if (chosen[0] != '\0' && is_file(chosen, NULL)) {
        snprintf(out, cap, "%s", chosen);
        return;
    }
    const char *const base = SDL_GetBasePath();
    /* the Windows package's name first (tools/package_windows.sh), then a build tree's */
    static const char *const BESIDE[] = { "Spirited Drive.exe", "tnfs.exe", "tnfs" };
    for (size_t i = 0; base != NULL && i < sizeof BESIDE / sizeof BESIDE[0]; i++)
        if (snprintf(out, cap, "%s%s", base, BESIDE[i]) < (int)cap && is_file(out, NULL)) return;
    const GameFinder finder = { .base = base, .home = SDL_GetUserFolder(SDL_FOLDER_HOME), .is_file = is_file };
    if (!game_find(&finder, out, cap, NULL, 0)) out[0] = '\0';
}

/* port: the game plays the standard edition when the chosen one has no car or no track left (edition_active): the Play bar says so before Play.
 * It reads the player folder, so only when the choice, the mods or the editions changed */
static void notice_read(Manager *m)
{
    if (!m->notice_stale && strcmp(m->noticed, m->choice.edition) == 0) return;
    m->notice_stale = 0;
    SDL_strlcpy(m->noticed, m->choice.edition, sizeof m->noticed);
    m->notice[0] = '\0';
    Edition e;
    char why[200];
    if (m->noticed[0] == '\0' || !edition_load(m->noticed, &e, why, sizeof why) || edition_usable(&e, why, sizeof why)) return;
    int cars = 0;
    for (int i = 0; i < e.cars; i++) cars += edition_car_present(e.car[i]);
    SDL_snprintf(m->notice, sizeof m->notice, "%s has no %s left: the game plays the standard edition.", e.name, cars == 0 ? "car" : "track");
}

/* the choice kept, without an edition that is gone */
static void editions_read(Manager *m)
{
    m->notice_stale = 1;
    m->edition_count = play_editions(m->player_folder, m->editions, MANAGER_EDITIONS);
    for (int i = 0; i < m->edition_count; i++)
        if (strcmp(m->choice.edition, m->editions[i].id) == 0) return;
    m->choice.edition[0] = '\0';
}

/* the Mods page's rows and their pictures, read again */
/* what the catalogue says of each installed mod it installed */
static void rows_status(Manager *m)
{
    const CatalogueRun *const r = m->catalogue;
    m->updates = 0;
    for (int i = 0; i < m->row_count; i++) {
        m->row_update[i] = -1;
        m->row_withdrawn[i] = NULL;
        CatalogueRecord record;
        if (r->catalogue.serial == 0 || m->rows[i].state != INSTALLED_OK || !catalogue_model_record(r->player, m->rows[i].id, &record)) continue;
        const char *reason = NULL;
        const int status = catalogue_model_status(&r->catalogue, m->rows[i].id, m->rows[i].version, &record, &reason);
        if (status & CATALOGUE_IS_WITHDRAWN) m->row_withdrawn[i] = reason;
        for (size_t e = 0; (status & CATALOGUE_HAS_UPDATE) && e < r->catalogue.entries; e++)
            if (strcmp(r->catalogue.entry[e].id, m->rows[i].id) == 0 && catalogue_model_block(&r->catalogue.entry[e], m->cd_set) == CATALOGUE_CAN_INSTALL)
                m->row_update[i] = (int)e, m->updates++;
    }
}

static void rows_read(Manager *m)
{
    for (int i = 0; i < m->row_count; i++) SDL_DestroyTexture(m->cards[i]);
    m->row_count = installed_list(m->rows, INSTALLED_MAX);
    for (int i = 0; i < m->row_count; i++) {
        char path[PATH_CAP + 64];
        snprintf(path, sizeof path, "%s/mods/%s/card.png", m->player_folder, m->rows[i].id);
        m->cards[i] = m->rows[i].state == INSTALLED_OK ? manager_window_picture(path) : NULL;
    }
    m->rows_stale = 0;
    m->notice_stale = 1;
    m->detail_stale = 1;
    rows_status(m);
}

/* does what the Mods page asked for */
static void installed_step(Manager *m, InstallJob *job)
{
    char why[300];
    if (m->pick_asked) {
        m->pick_asked = 0;
        manager_window_pick_zip();
    }
#ifndef TNFS_CONTENT_PAGES
    m->zip[0] = '\0';   /* no Mods page: a dropped zip is left alone */
#endif
    if (m->zip[0] != '\0' && !m->setup.installed) {   /* nothing is installed before the game is */
        m->zip[0] = '\0';
        printf("zip refused: set up first\n");
        snprintf(m->message, sizeof m->message, "Set up first, then install mods.");
    }
    if (m->zip[0] != '\0' && !m->installing) {
        m->installed_message[0] = '\0';
        m->page = PAGE_INSTALLED;   /* a zip dropped on another page: its answer is here */
        m->fresh_id[0] = '\0';
        m->installing = install_start(job, m->zip);
        if (!m->installing) snprintf(m->installed_message, sizeof m->installed_message, "%s", job->message);
        m->zip[0] = '\0';
    } else if (job->thread != NULL && !install_poll(job)) {
        m->installing = 0;
        m->rows_stale = 1;
        snprintf(m->installed_message, sizeof m->installed_message, "%s", job->message);
        SDL_strlcpy(m->fresh_id, job->id, sizeof m->fresh_id);
        printf("install: %s\n", job->message);
    }
    if (m->remove_id[0] != '\0') {
        const int ok = mod_store_uninstall(m->remove_id, why, sizeof why);
        snprintf(m->installed_message, sizeof m->installed_message, "%s%s", ok ? "Removed " : "", ok ? m->remove_id : why);
        m->remove_id[0] = '\0';
        m->rows_stale = 1;
    }
    if (m->aside_id[0] != '\0') {
        char to[MOD_INI_ID_MAX + 32];
        if (mod_store_set_aside(m->aside_id, to, sizeof to, why, sizeof why))
            snprintf(m->installed_message, sizeof m->installed_message, "Moved %s to %s in the player folder.", m->aside_id, to);
        else
            snprintf(m->installed_message, sizeof m->installed_message, "%s", why);
        printf("install: %s\n", m->installed_message);
        m->aside_id[0] = '\0';
        m->rows_stale = 1;
    }
    if (m->previous_id[0] != '\0') {
        const int ok = mod_store_restore(m->previous_id, why, sizeof why);
        snprintf(m->installed_message, sizeof m->installed_message, "%s%s", ok ? "Previous version back: " : "", ok ? m->previous_id : why);
        m->previous_id[0] = '\0';
        m->rows_stale = 1;
    }
    if (m->rows_stale && !m->installing) rows_read(m);
}

static void rows_print(const Manager *m)
{
    for (int i = 0; i < m->row_count; i++) {
        const InstalledRow *r = &m->rows[i];
        printf("row: %s|%s|%s|used=%d|backups=%d\n", r->id, r->version, installed_state_key(r->state), r->used, r->backups);
        if (r->licence[0] != '\0') printf("licence: %s: %s\n", r->id, r->licence);
        if (r->state == INSTALLED_UNREADABLE) printf("why: %s: %s\n", r->id, r->why);
        if (m->row_update[i] >= 0) printf("update: %s\n", r->id);
        if (m->row_withdrawn[i] != NULL) printf("withdrawn: %s|%s\n", r->id, m->row_withdrawn[i]);
    }
    if (m->catalogue->catalogue.serial != 0) printf("updates: %d\n", m->updates);
}

/* the Catalogue page's work; an install there holds the mods as the Mods page's does */
static void catalogue_step(Manager *m, InstallJob *job)
{
    CatalogueRun *const r = m->catalogue;
    const int shown = m->page == PAGE_CATALOGUE;
    if (shown && !r->opened) {
        if (job->thread == NULL) m->cd_set = installed_find_cd();   /* not under an install that reads the store's CD folder */
        m->rows_stale = 1;
    }
    const int installing = r->install != NULL;
    if (catalogue_run_step(r, shown)) {
        m->rows_stale = 1;
        rows_status(m);   /* now: the next frame draws the rows, and what they held was in the catalogue just freed */
    }
    if (installing && r->install == NULL && r->asks < 0) SDL_strlcpy(m->installed_message, r->installed_message, sizeof m->installed_message);
    m->installing = job->thread != NULL || catalogue_run_installing(r);
}

static void catalogue_print(const Manager *m)
{
    static const char *const STATES[] = { "install", "installed", "needs-newer", "needs-cd", "update" };
    const CatalogueRun *const r = m->catalogue;
    static int at[CATALOGUE_ENTRIES_MAX];
    if (!r->opened) return;
    printf("catalogue: %s|%s\n", r->catalogue.date, r->status);
    if (r->message[0] != '\0') printf("why: %s\n", r->message);
    if (r->installed_message[0] != '\0') printf("catalogue install: %s\n", r->installed_message);
    const int count = catalogue_model_list(&r->catalogue, &r->filter, at, CATALOGUE_ENTRIES_MAX);
    for (int i = 0; i < count; i++) {
        const CatalogueEntry *const e = &r->catalogue.entry[at[i]];
        printf("entry: %s|%s|%s\n", e->id, STATES[catalogue_entry_state(m, e)], r->pictures[at[i]] != NULL ? "thumb" : "");
    }
}

/* the state Setup shows; a mode picked in this window counts */
static void setup_read(Manager *m, const char *given)
{
    setup_state(m->player_folder, m->data_given, m->mode_chosen, &m->setup);
    char cd[1200] = "";
    if (given != NULL) SDL_strlcpy(cd, given, sizeof cd);
    else installed_cd_dir(cd, sizeof cd);
    highlight_sound_open(cd);   /* silent without a copy of the CD */
    if (m->page == PAGE_SETUP && m->setup.installed) setup_data(m->game, m->player_folder, given, &m->data);
}

static void setup_print(const Manager *m)
{
    printf("setup:");
    for (int i = 0; i < SETUP_STEPS; i++) printf(" %d=%s", i + 1, m->setup.done[i] ? "done" : i > 0 && !m->setup.done[i - 1] ? "waits" : "todo");
    printf("\n");
    if (m->setup.installed) {
        printf("game installed in: %s\n", m->data.folder[SETUP_FOLDER_GAME]);
        if (m->data_given) printf("game data: %s (not copied by us)\n", m->data.folder[SETUP_FOLDER_DATA]);
        else printf("game data: %s (%s)\n", m->data.folder[SETUP_FOLDER_DATA], m->data.size[SETUP_FOLDER_DATA]);
        printf("your data: %s (%s)\n", m->data.folder[SETUP_FOLDER_USER], m->data.size[SETUP_FOLDER_USER]);
        printf("player data: %s (%s in all)\nplayer data can be moved: %s\n", m->data.folder[SETUP_FOLDER_USER], m->data.total, m->data_base[0] != '\0' && !m->launcher ? "yes" : "no");
        if (m->launcher) printf("files kept by: RecompLauncher\n");
    }
    if (m->setup.installed && m->usage_on >= 0) printf("usage data: %s\n", m->usage_on == 1 ? "on" : "off");
    printf("versions: Manager %s\n", TNFS_VERSION);
}

/* opens one of Setup's folders for the player; a scripted run only says which */
static void data_folder_step(Manager *m, int scripted)
{
    if (m->folder_wanted == 0) return;
    const char *const folder = m->data.folder[m->folder_wanted - 1];
    m->folder_wanted = 0;
    char url[3700];
    if (scripted) printf("open folder: %s\n", folder);
    else if (file_url_from_path(folder, url, sizeof url) == 0 || !SDL_OpenURL(url))
        snprintf(m->message, sizeof m->message, "The folder could not be opened: %s", SDL_GetError());
}

static void count_first_start(void) { port_stats_event(STATS_FIRST_START); }
static void usage_answered(int yes) { port_stats_event(yes ? STATS_USAGE_YES : STATS_USAGE_NO); }

/* Setup's copy of the CD: a first start, counted like the game's own wizard. A folder or an image dropped on Setup is one chosen. */
static Uint64 copy_began;   /* when Setup opened, for the seconds it reports */

static void copy_step(Manager *m, int scripted, int new_install, const char *data)
{
    static SetupCopyState said;
    SetupCopy *const c = &m->copy;
    if (m->page == PAGE_SETUP && !m->setup.installed && !c->open && c->state != SETUP_COPY_DONE && m->player_folder[0] != '\0') {
        /* only here: an installed player's marks of the game's sessions are not the Manager's to touch */
        stats_sender_set();
        usage_run_setup();
        setup_copy_open(c, count_first_start);
        copy_began = SDL_GetTicks();
    }
    const int seconds = (int)((SDL_GetTicks() - copy_began) / 1000);
    const size_t len = strlen(m->zip);
    if (c->open && len > 0 && (len < 4 || SDL_strcasecmp(m->zip + len - 4, ".zip") != 0)) {
        SDL_strlcpy(m->cd_source, m->zip, sizeof m->cd_source);
        m->zip[0] = '\0';
        m->message[0] = '\0';   /* a CD was taken: what was said about choosing one is over */
        if (m->assist_step == 0) m->assist_step = 1;   /* dropped on the welcome: on to the CD */
    }
    if (m->pick_cd_asked) {
        if (scripted) printf("choose: %s\n", m->pick_cd_asked == 2 ? "image" : "folder");
        else manager_window_pick_cd(m->pick_cd_asked == 2);
        m->pick_cd_asked = 0;
    }
    static char tried[INSTALL_PATH_MAX];
    /* another CD chosen after one was not taken: its reason is not this one's */
    if ((c->state == SETUP_COPY_REFUSED || c->state == SETUP_COPY_FAILED) && strcmp(tried, m->cd_source) != 0) c->state = said = SETUP_COPY_IDLE;
    if (m->assist_install && m->cd_source[0] != '\0') {
        SDL_strlcpy(tried, m->cd_source, sizeof tried);
        char dest[PATH_CAP + 16];
        snprintf(dest, sizeof dest, "%s/gamedata", m->player_folder);
        SDL_PathInfo info;
        const bool image = SDL_GetPathInfo(m->cd_source, &info) && info.type == SDL_PATHTYPE_FILE;
        setup_copy_start(c, m->cd_source, dest, image);
        said = SETUP_COPY_IDLE;   /* the same answer again is told again */
    }
    if (m->use_anyway_asked) setup_copy_use_anyway(c);
    if (m->cancel_asked) setup_copy_cancel(c);
    if (m->usage_answer != 0 && c->state == SETUP_COPY_ASK_USAGE) {   /* the first start is over: on to PLAY */
        setup_copy_usage(c, m->usage_answer == 1, usage_answered, seconds);
        m->page = PAGE_PLAY;
        m->focus_play = 1;
    }
    m->use_anyway_asked = m->cancel_asked = m->usage_answer = m->assist_install = 0;
    if (said != c->state && c->state == SETUP_COPY_RUNNING) said = c->state, printf("copy: running\n");
    c->keep_profile = new_install;
    c->profile = m->choice.mode;   /* the order of port_profile.h */
    setup_copy_poll(c);
    if (c->state == SETUP_COPY_ASK_USAGE && !new_install) setup_copy_finish(c, seconds);
    if (said == c->state) return;
    static const char *const SAID[] = { "cancelled", "running", "refused", "failed", "ask-usage", "done" };
    said = c->state;
    if (c->state == SETUP_COPY_REFUSED) m->assist_step = 1;   /* another CD */
    printf("copy: %s\n", SAID[c->state]);
    char why[1500];
    manager_copy_why(c, why, sizeof why);
    if (why[0] != '\0') printf("why: %s\n", why);
    if (c->state == SETUP_COPY_DONE) {
        m->cd_set = installed_find_cd();   /* the copy just made is the CD from now on */
        setup_read(m, data);
        setup_print(m);
    }
}

/* the Manager's hold on the data folder, moved to `dir`: 0 when somebody is moving that one */
static int hold_data(const char *dir)
{
    char held[DATA_FOLDER_PATH];
    platform_data_folder_release();
    platform_set_user_dir(dir);
    return platform_data_folder_hold(held, sizeof held) == PLATFORM_DATA_HELD;
}

/* the data folder is another one now, and already held: what was read from the old one is read again */
static void data_folder_changed(Manager *m, char *player, size_t cap, const char *target, const char *given)
{
    SDL_strlcpy(player, target, cap);
    SDL_strlcpy(m->catalogue->player, player, sizeof m->catalogue->player);
    play_choice_load(player, &m->choice);
    m->mode_kept = m->choice.mode;
    SDL_strlcpy(m->edition_kept, m->choice.edition, sizeof m->edition_kept);
    editions_read(m);
    m->cd_set = installed_find_cd();
    m->free_stale = m->rows_stale = m->detail_stale = 1;
    setup_read(m, given);
    setup_print(m);
}

/* Setup's CHANGE: what the folder picked would mean, asked before anything is done */
static void relocate_ask(Manager *m, const char *player)
{
    char why[DATA_FOLDER_WHY];
    const DataDest dest = data_folder_check(player, m->data_picked, SDL_GetBasePath(), m->relocate_target, sizeof m->relocate_target, why, sizeof why);
    m->relocate = RELOCATE_NONE;
    if (dest == DATA_DEST_REFUSED) {
        SDL_strlcpy(m->message, why, sizeof m->message);
        return;
    }
    m->relocate = dest == DATA_DEST_HAS_DATA ? RELOCATE_ASK_USE : RELOCATE_ASK_MOVE;
    m->relocate_answer = 0;
    m->relocate_fresh = 1;
    printf("move: ask %s%s\n", dest == DATA_DEST_HAS_DATA ? "use " : "", m->relocate_target);
}

/* the question's answer, then a slice of the move each frame; `move` is the one running */
static void relocate_step(Manager *m, DataMove **move, char *player, size_t cap, const char *given)
{
    const int answer = m->relocate_answer;
    m->relocate_answer = 0;
    if (m->relocate == RELOCATE_RUNNING) {
        if (answer == 2) data_folder_move_cancel(*move);
        const DataMoveState state = data_folder_move_step(*move, &m->relocate_progress);
        if (state == DATA_MOVE_RUNNING) return;
        data_folder_move_free(*move);
        *move = NULL;
        m->relocate = RELOCATE_NONE;
        (void)hold_data(state == DATA_MOVE_DONE ? m->relocate_target : player);
        if (state == DATA_MOVE_DONE) {
            data_folder_changed(m, player, cap, m->relocate_target, given);
            SDL_snprintf(m->message, sizeof m->message, "Your data is now in the new folder. %d MB freed from the old one.", (int)(m->relocate_progress.freed >> 20));
            puts("move: done");
        } else {
            SDL_strlcpy(m->message, state == DATA_MOVE_FAILED ? m->relocate_progress.why : "Not moved.", sizeof m->message);
        }
        return;
    }
    if (m->relocate == RELOCATE_NONE || answer == 0) return;
    const int use = m->relocate == RELOCATE_ASK_USE;
    m->relocate = RELOCATE_NONE;
    if (answer != 1) return;
    char why[DATA_FOLDER_WHY];
    if (use) {
        const int held = hold_data(m->relocate_target);
        if (!held) SDL_strlcpy(why, "That folder is in use: close the other program first.", sizeof why);
        if (!held || !data_folder_point(m->data_base, m->relocate_target, why, sizeof why)) {
            (void)hold_data(player);
            SDL_strlcpy(m->message, why, sizeof m->message);
            return;
        }
        data_folder_changed(m, player, cap, m->relocate_target, given);
        SDL_strlcpy(m->message, "The data in that folder is used now. The old files stay where they were.", sizeof m->message);
        return;
    }
    platform_data_folder_release();   /* the move takes the folder alone */
    *move = data_folder_move_start(m->data_base, player, m->relocate_target, why, sizeof why);
    if (*move == NULL) {
        (void)hold_data(player);
        SDL_strlcpy(m->message, why, sizeof m->message);
        return;
    }
    memset(&m->relocate_progress, 0, sizeof m->relocate_progress);
    m->relocate = RELOCATE_RUNNING;
}

/* step 2's CHANGE chooses the folder at once; Setup's asks first (relocate_ask) */
static void data_choice_step(Manager *m, int scripted, char *player, size_t cap, const char *given)
{
    if (m->data_pick_asked) {
        if (scripted) printf("choose: data folder\n");
        else manager_window_pick_data();
        m->data_pick_asked = 0;
    }
    if (m->data_picked[0] == '\0') return;
    char target[PATH_CAP], why[MANAGER_MESSAGE];
    m->message[0] = '\0';
    if (m->setup.installed) relocate_ask(m, player);
    else if (!data_choice_apply(m->data_base, player, SDL_GetBasePath(), m->data_picked, target, sizeof target, why, sizeof why))
        SDL_strlcpy(m->message, why, sizeof m->message);
    else data_folder_changed(m, player, cap, target, given);
    m->data_picked[0] = '\0';
}

/* starts the game Play asked for, and says how it ended */
static void play_step(Manager *m, PlayRun *run, const char *user, int managed_updates, const char *data)
{
    if (m->play_asked) {
        m->play_asked = 0;
        m->message[0] = '\0';
        const char *args[PLAY_ARGS_MAX];
        char why[200];
        play_args(m->game, user, managed_updates, data, &m->choice, args);
        play_choice_save(m->player_folder, &m->choice);
        m->running = play_start(run, args, why, sizeof why);
        m->launched = m->running;
        if (!m->running) {
            snprintf(m->message, sizeof m->message, "The game could not be started. Check Setup, or choose the game again.");
            printf("game not started: %s\n", why);   /* the technical text: the log, not the window */
            SDL_Log("game not started: %s", why);
        }
    } else if (m->running && !play_poll(run)) {
        m->running = 0;
        printf("game ended: %d\n", run->exit_code);
        setup_read(m, data);
        if (run->exit_code != 0)
            snprintf(m->message, sizeof m->message, "The game ended with an error (code %d). See logs/spirited-drive.log in the player folder.", run->exit_code);
        editions_read(m);
        m->rows_stale = 1;
    }
}

/* a folder picked for the game: the program inside it (the names the game ships under), 0 when it is no folder or holds none */
static int program_in_folder(const char *folder, char *out, size_t cap)
{
    static const char *const NAMES[] = { "tnfs", "tnfs.exe", "Spirited Drive.exe", "spirited-drive" };
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(folder, &info) || info.type != SDL_PATHTYPE_DIRECTORY) return 0;
    for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0]; i++) {
        char path[PLAY_GAME_MAX];
        const size_t n = strlen(folder);
        if (SDL_snprintf(path, sizeof path, "%s%s%s", folder, n > 0 && folder[n - 1] == '/' ? "" : "/", NAMES[i]) >= (int)sizeof path) continue;
        if (is_file(path, NULL)) return SDL_snprintf(out, cap, "%s", path) < (int)cap;
    }
    int count = 0;
    char **found = SDL_GlobDirectory(folder, "Spirited-Drive*.AppImage", 0, &count);
    int ok = 0;
    if (found != NULL && count > 0) ok = SDL_snprintf(out, cap, "%s/%s", folder, found[0]) < (int)cap;
    SDL_free(found);
    return ok;
}

/* the Choose the game buttons: the file dialog, then what was picked there (an app folder gives its program), kept for the next start */
static void game_step(Manager *m, char *game, size_t cap, int scripted)
{
    if (m->game_asked) {
        m->game_asked = 0;
        if (!scripted) manager_window_pick_game();
    }
    if (m->picked_game[0] == '\0') return;
    char program[PLAY_GAME_MAX];
    if (!game_find_program_of(m->picked_game, program, sizeof program) && !program_in_folder(m->picked_game, program, sizeof program))
        SDL_strlcpy(program, m->picked_game, sizeof program);
    if (is_file(program, NULL) && strlen(program) < cap) {
        SDL_strlcpy(game, program, cap);
        SDL_strlcpy(m->choice.game, program, sizeof m->choice.game);
        play_choice_save(m->player_folder, &m->choice);
        m->message[0] = '\0';
        printf("game chosen: %s\n", game);
    } else {
        SDL_snprintf(m->message, sizeof m->message, "That is not the game's program: %s", m->picked_game);
        printf("game not chosen: %s\n", m->picked_game);
    }
    m->picked_game[0] = '\0';
}

/* opens the player folder for the player; a scripted run only says which */
static void folder_step(Manager *m, int scripted)
{
    if (!m->folder_asked) return;
    m->folder_asked = 0;
    if (scripted) printf("open folder: %s\n", m->player_folder);
    else if (!platform_open_user_dir()) snprintf(m->message, sizeof m->message, "The folder could not be opened: %s", SDL_GetError());
}

/* Setup's ADD or REMOVE: the AppImage's entries in the applications menu */
static void menu_step(Manager *m)
{
    if (!m->menu_asked) return;
    m->menu_asked = 0;
    m->menu = appimage_menu_switch(m->menu != APPIMAGE_MENU_PRESENT);
    if (m->menu == APPIMAGE_MENU_FAILED) snprintf(m->message, sizeof m->message, "The menu entries could not be changed.");
}

/* Setup's USAGE DATA: read when the page opens and after each answer, not each frame; TURN ON and TURN OFF keep the answer as the game's own switch does */
static void usage_step(Manager *m)
{
    if (m->page != PAGE_SETUP || !m->setup.installed || m->player_folder[0] == '\0') {
        m->usage_on = -1;
        m->usage_asked = 0;
        return;
    }
    if (m->usage_asked) {
        m->usage_asked = 0;
        if (m->usage_on == 1 || m->usage_can_turn_on) port_usage_set_enabled(m->usage_on != 1);
        m->usage_on = -1;
    }
    if (m->usage_on < 0) {
        m->usage_on = port_usage_enabled() != 0;
        m->usage_can_turn_on = port_extras_load().update_check != 0;
    }
}

/* opens one of the project's pages for the player; a scripted run only says the address. Nothing is sent: it is a page the browser shows */
static void link_step(Manager *m, int *asked, const char *url, int scripted)
{
    if (!*asked) return;
    *asked = 0;
    if (scripted) printf("open page: %s\n", url);
    else if (!SDL_OpenURL(url)) snprintf(m->message, sizeof m->message, "The page could not be opened: %s", SDL_GetError());
}

/* the piece the sheet says: the one clicked while the page has it, else the page's first; "" on the other pages */
static const char *detail_wanted(const Manager *m)
{
    if (m->page == PAGE_INSTALLED) {
        for (int i = 0; i < m->row_count; i++)
            if (strcmp(m->rows[i].id, m->picked) == 0) return m->rows[i].id;
        return m->row_count > 0 ? m->rows[0].id : "";
    }
    if (m->page != PAGE_EDITIONS) return "";
    const ContentRows *const rows = &m->model->rows;
    for (int i = 0; i < rows->count; i++)
        if (strcmp(rows->row[i].id, m->picked) == 0) return rows->row[i].id;
    return rows->count > 0 ? rows->row[0].id : "";
}

/* the sheet read again when another piece is picked, or the mods or editions changed; it reads files, so only then */
static void detail_step(Manager *m, int scripted)
{
    const char *const id = detail_wanted(m);
    if (m->installing) return;
    if (id[0] == '\0') {   /* nothing to show: the sheet of the piece seen before goes */
        if (m->detail.id[0] == '\0') return;
        detail_clear(&m->detail);
        if (scripted) printf("detail: \n");
        return;
    }
    if (!m->detail_stale && strcmp(id, m->detail.id) == 0) return;
    char cd[1200];
    installed_cd_dir(cd, sizeof cd);
    detail_load(&m->detail, id, m->player_folder, cd);
    m->detail_stale = 0;
    const DetailSheet *const d = &m->detail;
    if (!scripted) return;
    char card[32] = "none";
    if (d->card != NULL) snprintf(card, sizeof card, "%dx%d", d->card_w, d->card_h);
    printf("detail: %s|%s|%s|%s|used=%d|card=%s\n", d->id, d->name, d->by, d->description, d->used, card);
}

/* Add to edition: the chosen mod is switched on there, and that edition is shown */
static void add_step(Manager *m)
{
    if (!m->add_asked) return;
    m->add_asked = 0;
    if (editions_model_add(m->model, m->add_to, m->add_id)) {
        printf("added: %s|%s\n", m->add_id, m->model->list[m->model->selected].id);
        SDL_strlcpy(m->picked, m->add_id, sizeof m->picked);   /* its sheet, not the first row's */
        m->page = PAGE_EDITIONS;
        m->fresh_id[0] = m->installed_message[0] = '\0';
        m->rows_stale = 1;
    } else {
        SDL_snprintf(m->installed_message, sizeof m->installed_message, "%s", m->model->why);
    }
}

int main(int argc, char **argv)
{
    Options o = { 0 };
    if (!options_read(argc, argv, &o)) return 2;
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "Spirited Drive Manager: %s\n", SDL_GetError());
        return 1;
    }
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) fprintf(stderr, "Spirited Drive Manager: no gamepad support: %s\n", SDL_GetError());   /* the mouse and keyboard are enough */
    const AppImageMenuResult menu = appimage_menu_start(o.managed_updates);   /* an AppImage: the game and the Manager in the applications menu */
    char player[PATH_CAP], game[PATH_CAP];
    const int beside = data_folder_use_beside(o.user, SDL_GetBasePath());   /* a recompdata folder beside the Manager is the player's folder, as the game takes it */
    player_folder(&o, player, sizeof player);

    if (player[0] != '\0') platform_set_user_dir(player);
    char data_dir[DATA_FOLDER_PATH];
    const PlatformDataFolder held = platform_data_folder_hold(data_dir, sizeof data_dir);
    if (held == PLATFORM_DATA_BUSY) return platform_data_folder_says("Spirited Drive Manager", PLATFORM_DATA_BUSY, data_dir), 1;
    port_old_files_migrate();   /* before a setting is read or anything is counted, as in the game */
    const int new_install = player[0] != '\0' && port_usage_new_install();   /* before anything writes a settings file */
    static EditionsModel model;
    static Manager m; /* the editions' list is large */
    static CatalogueRun catalogue;
    catalogue_run_init(&catalogue, player);
    m.catalogue = &catalogue;
#ifdef TNFS_CATALOGUE_PAGE
    catalogue_run_cached(&catalogue);   /* updates and withdrawals are said without asking the network */
    m.cd_set = installed_find_cd();
#endif
    m.page = m.shown = PAGE_PLAY;
    m.menu = menu;
    m.player_folder = player;
    static DataFolder found;
    data_folder_find(o.user, &found);
    m.data_base = found.state == DATA_FOLDER_DEFAULT || found.state == DATA_FOLDER_MOVED ? found.base : "";
    m.data_missing = held == PLATFORM_DATA_MISSING ? data_dir : "";
    m.game = game;
    m.model = &model;
    play_choice_load(player, &m.choice);
    m.mode_kept = m.choice.mode;
    SDL_strlcpy(m.edition_kept, m.choice.edition, sizeof m.edition_kept);
    game_program(&o, m.choice.game, game, sizeof game);
    printf("player folder: %s\n", player);
    printf("game: %s\n", game[0] != '\0' ? game : "not found");
    editions_read(&m);
    m.data_given = o.data != NULL;
    setup_read(&m, o.data);
    if (!m.setup.installed) m.page = m.shown = PAGE_SETUP;
    PlayRun run = { 0 };
    DataMove *move = NULL;
    static InstallJob job;
    char why[256] = "";
    if (!manager_window_open("Spirited Drive Manager", why, sizeof why)) {
        fprintf(stderr, "Spirited Drive Manager: %s\n", why);
        SDL_Quit();
        return 1;
    }
    m.background = manager_window_background();
    m.gauge = manager_gauge_art(manager_window_renderer());
    rows_read(&m);
    m.managed = o.managed_updates;
    m.launcher = beside || o.managed_updates || (SDL_getenv("RECOMPLAUNCHER") != NULL && strcmp(SDL_getenv("RECOMPLAUNCHER"), "1") == 0);
    int asks_usage = 0;   /* the first opening after Easy Setup: asked even though the game already wrote port.cfg */
    if (o.first_play && m.setup.installed && player[0] != '\0' && !port_stats_usage_was_asked()) {
        stats_sender_set();
        usage_run_setup();
        setup_copy_open(&m.copy, count_first_start);   /* the welcome is on the first frame: the counts are sent from here */
        copy_began = SDL_GetTicks();
        port_stats_event(STATS_DATA_READY);
        m.copy.state = SETUP_COPY_ASK_USAGE;
        m.first_welcome = 1;
        m.page = m.shown = PAGE_SETUP;
        port_stats_usage_mark_asked();   /* asked once: a Manager closed at the question does not ask again at the next start */
        asks_usage = 1;
        printf("first play: welcome\n");
    }
    const int scripted = o.frames > 0 || o.click_count > 0;
    if (scripted) {
        char font_line[96];
        manager_window_font_line(font_line, sizeof font_line);
        printf("display scale: %.2f\n%s\n", manager_window_scale(), font_line);
        printf("window: %s\n", manager_window_full_screen() ? "full screen" : "floating");
        float art_w = 0, art_h = 0;
        if (m.background != NULL) SDL_GetTextureSize(m.background, &art_w, &art_h);
        printf("art: background %.0fx%.0f\n", art_w, art_h);
    }
    for (int i = 0; i < o.click_count; i++)
        if (strncmp(o.clicks[i], "pad:", 4) == 0 && !manager_window_pad_plug()) fprintf(stderr, "Spirited Drive Manager: no virtual pad: %s\n", SDL_GetError());
    manager_window_fade(!scripted ? 1 : getenv("TNFS_MANAGER_FADE") != NULL ? 2 : 0);   /* scripted runs do not fade, but for the test that asks: with a stepped clock, not the real one */
    int status = 0, click = 0, phase = 0, quiet = 0, listed = 0;   /* the Editions page's list the Play bar has */
    float x = 0, y = 0;
    for (int frame = 0; manager_window_events(&m); frame++) {
        const ManagerPage before = m.page;
        manager_window_frame(&m);
        if (scripted && getenv("TNFS_MANAGER_FADE") != NULL) { printf("fade: %d\n", manager_window_fade_alpha()); if (manager_window_fade_phase() == 1) printf("fade out: %d\n", manager_window_fade_alpha()); }
        if (highlight_sound_frame() && scripted) puts("sound: highlight");
        if (m.launched) {   /* the game runs: the Manager is done, unless a failed start or a scripted run needs it */
            m.launched = 0;
            if (scripted) puts("window closes: the game started");
            else break;
        }
        if (m.quit_asked) {   /* the menu's EXIT */
            if (scripted) puts("exit asked");
            break;
        }
        if (!m.running && (m.choice.mode != m.mode_kept || strcmp(m.choice.edition, m.edition_kept) != 0)) {   /* another mode or edition picked: the game's own files take it now, so a direct start agrees */
            m.mode_kept = m.choice.mode;
            SDL_strlcpy(m.edition_kept, m.choice.edition, sizeof m.edition_kept);
            play_choice_save(m.player_folder, &m.choice);
        }
        relocate_step(&m, &move, player, sizeof player, o.data);
        if (m.relocate != RELOCATE_RUNNING) {
            game_step(&m, game, sizeof game, scripted);
            play_step(&m, &run, o.user, o.managed_updates, o.data);
            folder_step(&m, scripted);
            data_folder_step(&m, scripted);
            menu_step(&m);
            usage_step(&m);
            link_step(&m, &m.report_asked, "https://github.com/BytesNRust/spirited-drive/issues/new/choose", scripted);
            link_step(&m, &m.feedback_asked, "https://github.com/BytesNRust/spirited-drive/discussions", scripted);
            link_step(&m, &m.star_asked, "https://github.com/BytesNRust/spirited-drive", scripted);
            add_step(&m);
            if (model.revision != listed) listed = model.revision, m.detail_stale = 1, editions_read(&m);
            if (m.page != before && m.page == PAGE_INSTALLED) m.rows_stale = 1; /* files may have changed since */
            if ((m.page != before && m.page == PAGE_SETUP) || (m.mode_chosen && !m.setup.done[2] && m.setup.done[1])) setup_read(&m, o.data);
            data_choice_step(&m, scripted, player, sizeof player, o.data);
            copy_step(&m, scripted, new_install || asks_usage, o.data);
            installed_step(&m, &job);
            catalogue_step(&m, &job);
            notice_read(&m);
            detail_step(&m, scripted);
        }
        if (!scripted) {
            manager_window_present();
            continue;
        }
        {   /* every change of what is lit, frame by frame: a test sees an item that lights for one frame only */
            static char lit[64];
            if (strcmp(lit, ui_probe_focused()) != 0) printf("lit: %s\n", SDL_strlcpy(lit, ui_probe_focused(), sizeof lit) > 0 ? lit : "-");
        }
        /* a click is three frames: the mouse there, the button down, the button up; then two frames for the page it opens */
        if (frame == 2 || (click > 0 && frame > 2 && phase == 5)) {
            printf("page: %s\n", manager_page_name(m.page));
            {
                float x, y, w, h;
                if (ui_probe_find("play", &x, &y, &w, &h)) printf("play button: %.0f|%.0f|%.0f|%.0f\n", x, y, w, h);
                if (ui_probe_find("report_link", &x, &y, &w, &h)) printf("report link: %.0f|%.0f|%.0f|%.0f\n", x, y, w, h);
            }
            if (m.message[0] != '\0') printf("message: %s\n", m.message);
            if (m.page == PAGE_SETUP) printf("game program: %s\n", manager_game_state(&m));
            if (m.page == PAGE_SETUP) setup_print(&m);
            if (m.page == PAGE_SETUP && m.data_missing[0] != '\0') printf("data missing: %s\n", m.data_missing);
            if (m.page == PAGE_SETUP && !m.setup.installed && m.data_missing[0] == '\0' && m.copy.state != SETUP_COPY_ASK_USAGE) {
                if (m.assist_step == 0) puts("assistant: welcome");
                else if (m.assist_step == 1) printf("assistant: 1 cd=%s button=%s\n", m.cd_source[0] != '\0' ? m.cd_source : "-", m.cd_source[0] != '\0' ? "CHANGE" : "CHOOSE");
                else printf("assistant: 2 data=%s\nfree space: %s\n", m.player_folder, m.free_space);
            }
            if (m.page == PAGE_SETUP && manager_menu_state(&m) != NULL) printf("menu: %s\n", manager_menu_state(&m));
            {
                float x, y, w, h;
                if (ui_probe_find("setup_why", &x, &y, &w, &h)) printf("error box: %.0f|%.0f|%.0f|%.0f\n", x, y, w, h);
            }
            if (m.page == PAGE_INSTALLED) printf("mods note: %s\n", MANAGER_MODS_NOTE);
            if (m.page == PAGE_PLAY) printf("about: %s\n", manager_profile_about(&m));
            if (m.page == PAGE_PLAY || m.page == PAGE_SETUP) {   // the two pages with the status block
                const char *v[MANAGER_STATUS_VALUES];
                manager_status_values(&m, v);
                printf("status: %s|%s|%s|%s\n", v[0], v[1], v[2], v[3]);
            }
            if (m.choice.mode == PLAY_RESTOMOD && m.notice[0] != '\0') printf("notice: %s\n", m.notice);
            printf("focus: %s\n", ui_probe_focused());
            printf("pad mode: %d\n", manager_window_pad_mode());
            printf("scale: %.2f\n", manager_window_scale());
            int ww = 0, wh = 0;
            manager_window_size(&ww, &wh);
            printf("window size: %dx%d\n", ww, wh);
            printf("play layout: %d column%s\n", manager_play_columns(), manager_play_columns() == 1 ? "" : "s");
            printf("menu factor: %.2f\n", manager_menu_factor());
            if (m.page == PAGE_EDITIONS && model.why[0] != '\0') printf("why: %s\n", model.why);
            phase = 0;
        }
        /* a click waits for what the last one started, and for the frames a table takes to lay out what arrived */
        quiet = catalogue_run_busy(&catalogue) || m.rows_stale || m.installing || m.copy.state == SETUP_COPY_RUNNING ? 0 : quiet + 1;
        const int waiting = quiet < 2 || ((catalogue.opened || catalogue.catalogue.serial != 0) && quiet < 4);   /* 2: a frame drawn with what arrived */
        const char *widget = click < o.click_count ? o.clicks[click] : "";
        const int now = strncmp(widget, "now:", 4) == 0;   /* clicked without waiting, under what still runs */
        if (now) widget += 4;
        if (frame >= 2 && click < o.click_count && phase == 0 && waiting && !now) {
            SDL_Delay(1);
        } else if (frame >= 2 && click < o.click_count && phase == 0 && o.typed[click]) {
            manager_window_type(o.clicks[click]);
            phase = 3;
        } else if (frame >= 2 && click < o.click_count && phase == 0 && strncmp(o.clicks[click], "pick:", 5) == 0) {
            SDL_strlcpy(m.picked_game, o.clicks[click] + 5, sizeof m.picked_game);
            phase = 3;
        } else if (frame >= 2 && click < o.click_count && phase == 0 && strncmp(o.clicks[click], "pickdir:", 8) == 0) {
            SDL_strlcpy(m.data_picked, o.clicks[click] + 8, sizeof m.data_picked);
            phase = 3;
        } else if (frame >= 2 && click < o.click_count && phase == 0 && strncmp(o.clicks[click], "nochooser:", 10) == 0) {
            manager_window_no_chooser(strcmp(o.clicks[click] + 10, "data") == 0);
            phase = 3;
        } else if (frame >= 2 && click < o.click_count && phase == 0 && strncmp(widget, "pad:", 4) == 0) {
            if (!manager_window_pad_button(widget + 4, 1)) {
                fprintf(stderr, "Spirited Drive Manager: no pad button '%s'\n", widget + 4);
                status = 1;
                break;
            }
            phase = 1;
        } else if (frame >= 2 && click < o.click_count && phase == 0 && strncmp(widget, "key:", 4) == 0) {
            if (!manager_window_key(widget + 4, 1)) {
                fprintf(stderr, "Spirited Drive Manager: no key '%s'\n", widget + 4);
                status = 1;
                break;
            }
            phase = 1;
        } else if (phase == 1 && click < o.click_count && strncmp(o.clicks[click] + (now ? 4 : 0), "key:", 4) == 0) {
            manager_window_key(o.clicks[click] + (now ? 8 : 4), 0);
            phase = 3;
        } else if (phase == 1 && click < o.click_count && strncmp(o.clicks[click] + (now ? 4 : 0), "pad:", 4) == 0) {
            manager_window_pad_button(o.clicks[click] + (now ? 8 : 4), 0);
            phase = 3;
        } else if (frame >= 2 && click < o.click_count && phase == 0 && strncmp(widget, "size:", 5) == 0) {
            int w = 0, h = 0;
            if (sscanf(widget + 5, "%dx%d", &w, &h) != 2) {
                fprintf(stderr, "Spirited Drive Manager: no size '%s'\n", widget + 5);
                status = 1;
                break;
            }
            manager_window_resize(w, h);
            phase = 3;
        } else if (frame >= 2 && click < o.click_count && phase == 0 && !m.installing && strncmp(o.clicks[click], "drop:", 5) == 0) {
            manager_window_drop(o.clicks[click] + 5);
            phase = 3;
        } else if (frame >= 2 && click < o.click_count && phase == 0) {
            if (!manager_window_find(widget, &x, &y)) {
                fprintf(stderr, "Spirited Drive Manager: no widget '%s'\n", widget);
                status = 1;
                break;
            }
            manager_window_mouse(x, y, 0);
            phase = 1;
        } else if (phase == 1 || phase == 2) {
            manager_window_mouse(x, y, phase == 1 ? 1 : -1);
            phase++;
        } else if (phase >= 3) {
            if (++phase == 5) click++;
        }
        const int done = click >= o.click_count && phase != 5 && frame >= 2 && frame >= o.frames && !m.play_asked && !m.running && !m.installing && m.relocate != RELOCATE_RUNNING && m.copy.state != SETUP_COPY_RUNNING && m.zip[0] == '\0' && !m.rows_stale && ((!catalogue.opened && catalogue.catalogue.serial == 0) || quiet >= 4);
        if (m.running || m.installing || m.relocate == RELOCATE_RUNNING || m.copy.state == SETUP_COPY_RUNNING) SDL_Delay(1);
        if (done) rows_print(&m), catalogue_print(&m);
        if (done && o.shot != NULL && !capture_save_png(manager_window_renderer(), o.shot, why, sizeof why)) {
            fprintf(stderr, "Spirited Drive Manager: %s\n", why);
            status = 1;
        }
        manager_window_present();
        if (done) break;
    }
    while (move != NULL && m.relocate_progress.removing && data_folder_move_step(move, &m.relocate_progress) == DATA_MOVE_RUNNING) {}
    data_folder_move_free(move);   /* the window closed during the copy: cancelled, the old folder stays */
    setup_copy_close(&m.copy, (int)((SDL_GetTicks() - copy_began) / 1000));
    catalogue_run_quit(&catalogue);
    detail_clear(&m.detail);
    install_wait(&job);
    SDL_DestroyTexture(m.background);
    SDL_DestroyTexture(m.gauge);
    highlight_sound_close();
    manager_window_close();
    play_leave(&run, o.managed_updates);   /* after the window: nothing of it stays on screen while the game is waited for */
    SDL_Quit();
    return status;
}
