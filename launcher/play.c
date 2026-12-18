/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "play.h"

static const char *const MODE_KEY[PLAY_MODES] = { "stock", "restored", "restomod" };

const char *play_mode_key(int mode) { return MODE_KEY[mode >= 0 && mode < PLAY_MODES ? mode : PLAY_RESTOMOD]; }

/* ---- the last choice ---- */

enum { PATH_MAX_LEN = 1024 };

/* the mode a player of the game was left in (port.cfg's profile=), Restored when there is none: a fresh install */
static int game_mode(const char *player)
{
    char path[PATH_MAX_LEN];
    SDL_snprintf(path, sizeof path, "%s/port.cfg", player);
    char *const text = (char *)SDL_LoadFile(path, NULL);
    int mode = PLAY_RESTORED;
    if (text == NULL) return mode;
    char *rest = NULL;
    for (char *line = SDL_strtok_r(text, "\r\n", &rest); line != NULL; line = SDL_strtok_r(NULL, "\r\n", &rest))
        for (int m = 0; m < PLAY_MODES; m++)
            if (SDL_strncmp(line, "profile=", 8) == 0 && SDL_strcmp(line + 8, MODE_KEY[m]) == 0) mode = m;
    SDL_free(text);
    return mode;
}

/* the edition Restomod was left on (restomod.cfg's edition=), "" the standard one */
static void game_edition(const char *player, char *out, size_t cap)
{
    char path[PATH_MAX_LEN];
    out[0] = '\0';
    SDL_snprintf(path, sizeof path, "%s/restomod.cfg", player);
    char *const text = (char *)SDL_LoadFile(path, NULL);
    if (text == NULL) return;
    char *rest = NULL;
    for (char *line = SDL_strtok_r(text, "\r\n", &rest); line != NULL; line = SDL_strtok_r(NULL, "\r\n", &rest))
        if (SDL_strncmp(line, "edition=", 8) == 0 && edition_id_ok(line + 8)) SDL_strlcpy(out, line + 8, cap);
    SDL_free(text);
}

void play_choice_load(const char *player, PlayChoice *c)
{
    c->mode = PLAY_RESTORED;   /* as a fresh install */
    c->edition[0] = '\0';
    c->game[0] = '\0';
    char path[PATH_MAX_LEN];
    if (player[0] == '\0') return;   /* no player folder: "/port.cfg" and "/manager.ini" would be at the root */
    c->mode = game_mode(player);
    game_edition(player, c->edition, sizeof c->edition);
    SDL_snprintf(path, sizeof path, "%s/manager.ini", player);
    char *const text = (char *)SDL_LoadFile(path, NULL);
    if (text == NULL) return;
    char *rest = NULL;
    for (char *line = SDL_strtok_r(text, "\r\n", &rest); line != NULL; line = SDL_strtok_r(NULL, "\r\n", &rest)) {
        /* an old file's mode= and edition= are ignored: those are the game's own (port.cfg's profile=, restomod.cfg's edition=) */
        if (SDL_strncmp(line, "game=", 5) == 0) {
            SDL_strlcpy(c->game, line + 5, sizeof c->game);
        }
    }
    SDL_free(text);
}

/* <file> with its `key`= line set to `value`, every other line as it was; written beside it and renamed over it, so the game never reads half a file */
static int cfg_set(const char *player, const char *file, const char *key, const char *value)
{
    char path[PATH_MAX_LEN], temp[PATH_MAX_LEN + 8];
    SDL_snprintf(path, sizeof path, "%s/%s", player, file);
    SDL_snprintf(temp, sizeof temp, "%s.tmp", path);
    size_t size = 0;
    char *const old = (char *)SDL_LoadFile(path, &size);
    char *text = (char *)SDL_malloc(size + 64 + SDL_strlen(value));
    if (text == NULL) { SDL_free(old); return 0; }
    size_t n = 0, klen = SDL_strlen(key);
    int done = 0;
    for (size_t at = 0; old != NULL && at < size;) {
        size_t end = at;
        while (end < size && old[end] != '\n') end++;
        const size_t len = end - at;   /* the line without its \n */
        if (len > klen && SDL_strncmp(old + at, key, klen) == 0 && old[at + klen] == '=') {
            if (!done) n += (size_t)SDL_snprintf(text + n, 64 + SDL_strlen(value), "%s=%s\n", key, value);
            done = 1;
        } else {
            SDL_memcpy(text + n, old + at, len);
            n += len;
            text[n++] = '\n';
        }
        at = end + 1;
    }
    if (!done) n += (size_t)SDL_snprintf(text + n, 64 + SDL_strlen(value), "%s=%s\n", key, value);
    SDL_free(old);
    const int ok = SDL_SaveFile(temp, text, n) && SDL_RenamePath(temp, path);
    SDL_free(text);
    return ok;
}

int play_choice_save(const char *player, const PlayChoice *c)
{
    char path[PATH_MAX_LEN], text[64 + EDITION_ID_MAX + PLAY_GAME_MAX];
    if (player[0] == '\0') return 0;
    SDL_CreateDirectory(player);
    SDL_snprintf(path, sizeof path, "%s/manager.ini", player);
    const int n = SDL_snprintf(text, sizeof text, "game=%s\n", c->game);
    if (!SDL_SaveFile(path, text, (size_t)n) || !cfg_set(player, "port.cfg", "profile", play_mode_key(c->mode))) return 0;
    return c->mode != PLAY_RESTOMOD || cfg_set(player, "restomod.cfg", "edition", c->edition);   /* Restomod's own file: no edition of a mode that has none */
}

/* ---- the editions there are ---- */

static int by_id(const void *a, const void *b) { return SDL_strcmp(((const PlayEdition *)a)->id, ((const PlayEdition *)b)->id); }

int play_editions(const char *player, PlayEdition *out, int cap)
{
    char dir[PATH_MAX_LEN];
    if (player[0] == '\0') return 0;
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

void play_args(const char *game, const char *user, int managed_updates, const char *data, const PlayChoice *c, const char *args[PLAY_ARGS_MAX])
{
    (void)c;   /* kept for the callers: the mode and edition are the game's own now */
    int n = 0;
    args[n++] = game;
    if (user != NULL) {
        args[n++] = "--user";
        args[n++] = user;
    }
    if (managed_updates) args[n++] = "--managed-updates";
    if (data != NULL) {
        args[n++] = "--data";
        args[n++] = data;
    }
    /* no --mode, no --edition: the mode and edition are the game's own (port.cfg, restomod.cfg), which play_choice_save wrote */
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

void play_leave(PlayRun *run, int managed_updates)
{
    int code = 0;
    if (run->process != NULL && (managed_updates || SDL_getenv("APPIMAGE") != NULL)) SDL_WaitProcess(run->process, true, &code);
    play_free(run);
}

void play_free(PlayRun *run)
{
    if (run->process != NULL) SDL_DestroyProcess(run->process);
    run->process = NULL;
}
