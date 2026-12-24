/* See app_drive_settings.h. */
#include "app_drive_settings.h"

#include "app.h"
#include "car_race.h"
#include "proc_run.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define environ _environ
#else
extern char **environ;
#endif

static ProcRun game;

int app_drive_settings_poll(void) { return game.running ? proc_poll(&game) : 0; }

void app_drive_settings_close(void) { proc_free(&game); }

void app_drive_settings_copy(App *a, int mode)
{
    char why[APP_MSG];
    if (!car_race_studio_copy(mode, why, sizeof why)) snprintf(a->status, sizeof a->status, "%s", why);
    else snprintf(a->status, sizeof a->status, "The drives' settings are copied from the installed game.");
}

void app_drive_settings_installed(App *a)
{
    char why[APP_MSG];
    if (!car_race_studio_reset(why, sizeof why)) snprintf(a->status, sizeof a->status, "%s", why);
    else snprintf(a->status, sizeof a->status, "The drives use the installed game's settings.");
}

int app_drive_settings_open(App *a)
{
    static char *envp[1024];
    static char no_send[] = "TNFS_NO_SEND=1";   /* Studio's game is no player's: it sends nothing */
    static char on_settings[] = "TNFS_OPEN_SETTINGS=1";   /* it opens on its Options; an older game ignores it */
    const char *const user = car_race_studio_dir();
    char why[APP_MSG];
    if (app_drive_settings_poll()) return 1;
    if (user[0] == '\0' || !app_game_found(a) || !a->cd_found) {
        snprintf(a->status, sizeof a->status, "%s", user[0] == '\0' ? "Studio has no settings folder in this run" : !a->cd_found ? "choose your CD's folder first" : "choose where the game is first");
        return 0;
    }
    if (!car_race_studio_own() && !car_race_studio_copy(CAR_RACE_MODE_RESTOMOD, why, sizeof why)) fprintf(stderr, "drive settings: %s\n", why);   /* nothing installed to start from: the game's own defaults */
    if (!car_race_studio_window(why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "%s", why);
        return 0;
    }
    char *argv[] = { a->game, (char *)"--data", a->export_src.cd, (char *)"--user", (char *)user, NULL };
    int n = 0;
    for (char *const *e = environ; *e != NULL && n + 3 < (int)(sizeof envp / sizeof envp[0]); ++e)
        if (strncmp(*e, "TNFS_", 5) != 0) envp[n++] = *e;
    envp[n++] = no_send;
    envp[n++] = on_settings;
    envp[n] = NULL;
    proc_free(&game);
    if (!proc_start(&game, argv, envp, NULL, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "%s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "The game is open: what you change in its menus is kept for Studio's drives when you quit it.");
    return 1;
}
