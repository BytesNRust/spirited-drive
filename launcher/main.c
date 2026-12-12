/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Spirited Drive Manager (tnfs-launcher): the optional program that manages the game's editions and mods.
 *
 *   tnfs-launcher [--user DIR] [--game PROGRAM]
 *
 * --user is the player folder, as in the game; --game the game's program (by default the tnfs beside the Manager, else where an installed game is).
 * For the tests, with no display: [--frames N] [--click WIDGET]... [--shot FILE.png]. The clicks are sent as a mouse's, in order; "page: NAME" is printed at the
 * start and after each, and the run ends after N frames and the last click. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "game_find.h"
#include "game_name.h"
#include "manager_window.h"

enum { PATH_CAP = 1024, MOST_CLICKS = 32 };

typedef struct {
    const char *user, *game, *shot;
    const char *clicks[MOST_CLICKS];
    int click_count, frames;
} Options;

static int options_read(int argc, char **argv, Options *o)
{
    for (int i = 1; i < argc; i++) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--user") == 0 && has_value) o->user = argv[++i];
        else if (strcmp(argv[i], "--game") == 0 && has_value) o->game = argv[++i];
        else if (strcmp(argv[i], "--shot") == 0 && has_value) o->shot = argv[++i];
        else if (strcmp(argv[i], "--frames") == 0 && has_value) o->frames = atoi(argv[++i]);
        else if (strcmp(argv[i], "--click") == 0 && has_value && o->click_count < MOST_CLICKS) o->clicks[o->click_count++] = argv[++i];
        else {
            fprintf(stderr, "usage: tnfs-launcher [--user DIR] [--game PROGRAM]\n");
            return 0;
        }
    }
    return 1;
}

/* the game's player folder: --user, else $TNFS_PREF_DIR (tests, modders), else the one the game uses (platform_user_sdl3.c) */
static void player_folder(const Options *o, char *out, size_t cap)
{
    const char *const env = SDL_getenv("TNFS_PREF_DIR");
    const char *const own = o->user != NULL ? o->user : env != NULL && env[0] != '\0' ? env : NULL;
    out[0] = '\0';
    if (own != NULL) {
        snprintf(out, cap, "%s", own);
        return;
    }
    char *const pref = SDL_GetPrefPath(NULL, GAME_NAME);
    if (pref != NULL) snprintf(out, cap, "%s", pref);
    SDL_free(pref);
}

static int is_file(const char *path, void *ctx)
{
    (void)ctx;
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

static void game_program(const Options *o, char *out, size_t cap)
{
    out[0] = '\0';
    if (o->game != NULL) {
        snprintf(out, cap, "%s", o->game);
        return;
    }
    const char *const base = SDL_GetBasePath();
#ifdef _WIN32
    const char *const beside = "tnfs.exe";
#else
    const char *const beside = "tnfs";
#endif
    if (base != NULL && snprintf(out, cap, "%s%s", base, beside) < (int)cap && is_file(out, NULL)) return;
    const GameFinder finder = { .base = base, .home = SDL_GetUserFolder(SDL_FOLDER_HOME), .is_file = is_file };
    if (!game_find(&finder, out, cap, NULL, 0)) out[0] = '\0';
}

int main(int argc, char **argv)
{
    Options o = { 0 };
    if (!options_read(argc, argv, &o)) return 2;
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "Spirited Drive Manager: %s\n", SDL_GetError());
        return 1;
    }
    char player[PATH_CAP], game[PATH_CAP];
    player_folder(&o, player, sizeof player);
    game_program(&o, game, sizeof game);
    printf("player folder: %s\n", player);
    printf("game: %s\n", game[0] != '\0' ? game : "not found");

    Manager m = { PAGE_PLAY, player, game };
    char why[256] = "";
    if (!manager_window_open("Spirited Drive Manager", why, sizeof why)) {
        fprintf(stderr, "Spirited Drive Manager: %s\n", why);
        SDL_Quit();
        return 1;
    }
    const int scripted = o.frames > 0 || o.click_count > 0;
    int status = 0, click = 0, phase = 0;
    float x = 0, y = 0;
    for (int frame = 0; manager_window_events(); frame++) {
        manager_window_frame(&m);
        if (!scripted) {
            manager_window_present();
            continue;
        }
        /* a click is three frames: the mouse there, the button down, the button up; then two frames for the page it opens */
        if (frame == 2 || (click > 0 && frame > 2 && phase == 5)) {
            printf("page: %s\n", manager_page_name(m.page));
            phase = 0;
        }
        if (frame >= 2 && click < o.click_count && phase == 0) {
            if (!manager_window_find(o.clicks[click], &x, &y)) {
                fprintf(stderr, "Spirited Drive Manager: no widget '%s'\n", o.clicks[click]);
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
        const int done = click >= o.click_count && phase != 5 && frame >= 2 && frame >= o.frames;
        if (done && o.shot != NULL && !capture_save_png(manager_window_renderer(), o.shot, why, sizeof why)) {
            fprintf(stderr, "Spirited Drive Manager: %s\n", why);
            status = 1;
        }
        manager_window_present();
        if (done) break;
    }
    manager_window_close();
    SDL_Quit();
    return status;
}
