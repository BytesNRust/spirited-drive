/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "play.h"

static const char *const MODE_KEY[PLAY_MODES] = { "stock", "restored", "restomod" };

const char *play_mode_key(int mode) { return MODE_KEY[mode >= 0 && mode < PLAY_MODES ? mode : PLAY_RESTOMOD]; }

const char *play_mode_tag(int mode)
{
    static const char *const T[PLAY_MODES] = { "Factory spec, recalls done.", "Original paint, new bearings.", "Original block, modern running gear." };
    return T[mode >= 0 && mode < PLAY_MODES ? mode : PLAY_RESTORED];
}

const char *play_mode_body(int mode)
{
    static const char *const T[PLAY_MODES] = {
        "The 1996 game as it shipped: 4:3, original menus, only its bugs fixed.",
        "The same game on a modern screen: widescreen and smooth motion up to 144 fps.",
        "Everything in Restored, plus weather, four times of day, night lighting, shining cars, a 360 degree camera and the lost moon track." };
    return T[mode >= 0 && mode < PLAY_MODES ? mode : PLAY_RESTORED];
}

const char *play_mode_fine(int mode)
{
    static const char *const T[PLAY_MODES] = {
        "Nothing else is changed. Loads no mods.",
        "Nothing else is changed. Loads no mods. Start here if unsure.",
        "Takes editions. Still being tuned: expect odd reflections and tunnels (always in the workshop). 8-bit colour." };
    return T[mode >= 0 && mode < PLAY_MODES ? mode : PLAY_RESTORED];
}

const char *play_picture_reason(void) { return "No picture yet"; }

void play_edition_line(int mode, const char *name, char *out, size_t cap)
{
    if (mode != PLAY_RESTOMOD || name == NULL || name[0] == '\0') SDL_snprintf(out, cap, "The game's own cars and tracks.");
    else SDL_snprintf(out, cap, "%s: your own cars and tracks.", name);
}

/* ---- the last choice ---- */

enum { PATH_MAX_LEN = 1024 };

void play_choice_load(const char *player, PlayChoice *c)
{
    c->mode = PLAY_RESTORED;
    c->edition[0] = '\0';
    c->game[0] = '\0';
    char path[PATH_MAX_LEN];
    SDL_snprintf(path, sizeof path, "%s/manager.ini", player);
    char *const text = (char *)SDL_LoadFile(path, NULL);
    if (text == NULL) return;
    char *rest = NULL;
    for (char *line = SDL_strtok_r(text, "\r\n", &rest); line != NULL; line = SDL_strtok_r(NULL, "\r\n", &rest)) {
        if (SDL_strncmp(line, "mode=", 5) == 0) {
            for (int m = 0; m < PLAY_MODES; m++)
                if (SDL_strcmp(line + 5, MODE_KEY[m]) == 0) c->mode = m;
        } else if (SDL_strncmp(line, "edition=", 8) == 0 && edition_id_ok(line + 8)) {
            SDL_strlcpy(c->edition, line + 8, sizeof c->edition);
        } else if (SDL_strncmp(line, "game=", 5) == 0) {
            SDL_strlcpy(c->game, line + 5, sizeof c->game);
        }
    }
    SDL_free(text);
}

int play_choice_save(const char *player, const PlayChoice *c)
{
    char path[PATH_MAX_LEN], text[64 + EDITION_ID_MAX + PLAY_GAME_MAX];
    SDL_CreateDirectory(player);
    SDL_snprintf(path, sizeof path, "%s/manager.ini", player);
    const int n = SDL_snprintf(text, sizeof text, "mode=%s\nedition=%s\ngame=%s\n", play_mode_key(c->mode), c->edition, c->game);
    return SDL_SaveFile(path, text, (size_t)n);
}

/* ---- the editions there are ---- */

static int by_id(const void *a, const void *b) { return SDL_strcmp(((const PlayEdition *)a)->id, ((const PlayEdition *)b)->id); }

int play_editions(const char *player, PlayEdition *out, int cap)
{
    char dir[PATH_MAX_LEN];
    SDL_snprintf(dir, sizeof dir, "%s/editions", player);
    int files = 0, count = 0;
    char **const names = SDL_GlobDirectory(dir, "*.ini", 0, &files);
    for (int i = 0; names != NULL && i < files && count < cap; i++) {
        const size_t len = SDL_strlen(names[i]);
        char id[EDITION_ID_MAX + 1];
        if (len < 5 || len - 4 > EDITION_ID_MAX) continue;
        SDL_strlcpy(id, names[i], len - 3);
        if (!edition_id_ok(id)) continue;
        char path[PATH_MAX_LEN], why[160];
        SDL_snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        size_t size = 0;
        uint8_t *const text = (uint8_t *)SDL_LoadFile(path, &size);
        static Edition edition; /* large */
        if (text != NULL && size <= EDITION_MAX_SIZE && edition_parse(text, size, &edition, why, sizeof why)) {
            SDL_strlcpy(out[count].id, id, sizeof out[count].id);
            SDL_strlcpy(out[count].name, edition.name, sizeof out[count].name);
            count++;
        }
        SDL_free(text);
    }
    SDL_free(names);
    SDL_qsort(out, (size_t)count, sizeof *out, by_id);
    return count;
}

/* ---- the game ---- */

void play_args(const char *game, const char *user, const char *data, const PlayChoice *c, const char *args[PLAY_ARGS_MAX])
{
    int n = 0;
    args[n++] = game;
    if (user != NULL) {
        args[n++] = "--user";
        args[n++] = user;
    }
    if (data != NULL) {
        args[n++] = "--data";
        args[n++] = data;
    }
    args[n++] = "--mode";
    args[n++] = play_mode_key(c->mode);
    if (c->mode == PLAY_RESTOMOD) {
        args[n++] = "--edition";
        args[n++] = c->edition[0] != '\0' ? c->edition : "original";
    }
    args[n] = NULL;
}

int play_start(PlayRun *run, const char *const *args, char *why, size_t why_cap)
{
    if (run->process != NULL) {
        SDL_snprintf(why, why_cap, "the game is already running");
        return 0;
    }
    run->process = SDL_CreateProcess(args, false);
    if (run->process == NULL) {
        SDL_snprintf(why, why_cap, "%s", SDL_GetError());
        return 0;
    }
    return 1;
}

int play_poll(PlayRun *run)
{
    if (run->process == NULL) return 0;
    int code = 0;
    if (!SDL_WaitProcess(run->process, false, &code)) return 1;
    run->exit_code = code;
    play_free(run);
    return 0;
}

void play_free(PlayRun *run)
{
    if (run->process != NULL) SDL_DestroyProcess(run->process);
    run->process = NULL;
}
