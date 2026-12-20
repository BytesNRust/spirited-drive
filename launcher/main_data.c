/* Spirited Drive Manager: the steps that open a data folder, copy the CD's data, move the game's data and choose it (split out of main.c, no behaviour change). */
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
#include "main_data.h"
#include "manager_words.h"

enum { PATH_CAP = 1024 };

/* opens one of Setup's folders for the player; a scripted run only says which */
void manager_data_folder_step(Manager *m, int scripted)
{
    if (m->folder_wanted == 0) return;
    const char *const folder = m->data.folder[m->folder_wanted - 1];
    m->folder_wanted = 0;
    char url[3700];
    if (scripted) printf("open folder: %s\n", folder);
    else if (file_url_from_path(folder, url, sizeof url) == 0 || !SDL_OpenURL(url))
        snprintf(m->message, sizeof m->message, "The folder could not be opened: %s", SDL_GetError());
}

void manager_count_first_start(void) { port_stats_event(STATS_FIRST_START); }
static void usage_answered(int yes) { port_stats_event(yes ? STATS_USAGE_YES : STATS_USAGE_NO); }

/* Setup's copy of the CD: a first start, counted like the game's own wizard. A folder or an image dropped on Setup is one chosen. */
Uint64 manager_copy_began;   /* when Setup opened, for the seconds it reports */

void manager_copy_step(Manager *m, int scripted, int new_install, const char *data)
{
    static SetupCopyState said;
    SetupCopy *const c = &m->copy;
    if (m->page == PAGE_SETUP && !m->setup.installed && !c->open && c->state != SETUP_COPY_DONE && m->player_folder[0] != '\0') {
        /* only here: an installed player's marks of the game's sessions are not the Manager's to touch */
        stats_sender_set();
        usage_run_setup();
        setup_copy_open(c, manager_count_first_start);
        manager_copy_began = SDL_GetTicks();
    }
    const int seconds = (int)((SDL_GetTicks() - manager_copy_began) / 1000);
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
        manager_setup_read(m, data);
        manager_setup_print(m);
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
    manager_editions_read(m);
    m->cd_set = installed_find_cd();
    m->free_stale = m->rows_stale = m->detail_stale = 1;
    manager_setup_read(m, given);
    manager_setup_print(m);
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
    if (dest == DATA_DEST_HAS_DATA) printf("move question: %s\n", MANAGER_USE_ASK);
}

/* the question's answer, then a slice of the move each frame; `move` is the one running */
void manager_relocate_step(Manager *m, DataMove **move, char *player, size_t cap, const char *given)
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
void manager_data_choice_step(Manager *m, int scripted, char *player, size_t cap, const char *given)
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
