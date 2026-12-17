// SPDX-License-Identifier: GPL-3.0-or-later
#include "data_choice.h"

#include "game/sys/data_folder.h"
#include "game_name.h"

#include <SDL3/SDL.h>

#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <limits.h>
#endif

static int with_separator(const char *path, char *out, size_t cap)
{
    const size_t n = strlen(path);
    const char *const sep = n > 0 && (path[n - 1] == '/' || path[n - 1] == '\\') ? "" : "/";
    return n > 0 && (size_t)SDL_snprintf(out, cap, "%s%s", path, sep) < cap;
}

// a folder as one spelling, to compare: links followed where the system has them (macOS's /tmp is /private/tmp), Windows' two separators made one
static void one_spelling(const char *path, char *out, size_t cap)
{
#ifdef _WIN32
    SDL_strlcpy(out, path, cap);
    for (char *c = out; *c != '\0'; ++c)
        if (*c == '\\') *c = '/';
#else
    char real[PATH_MAX];
    if (realpath(path, real) == NULL || !with_separator(real, out, cap)) SDL_strlcpy(out, path, cap);
#endif
}

// `path` is `folder` or somewhere under it; both end in a separator
static int inside(const char *path, const char *folder)
{
    char a[DATA_FOLDER_PATH], b[DATA_FOLDER_PATH];
    if (folder[0] == '\0') return 0;
    one_spelling(path, a, sizeof a);
    one_spelling(folder, b, sizeof b);
#ifdef _WIN32
    return SDL_strncasecmp(a, b, strlen(b)) == 0;
#else
    return strncmp(a, b, strlen(b)) == 0;
#endif
}

static int same(const char *a, const char *b) { return inside(a, b) && inside(b, a); }

static int exists(const char *folder, const char *name)
{
    char path[DATA_FOLDER_PATH + 64];
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    return SDL_GetPathInfo(path, NULL);
}

static SDL_EnumerationResult SDLCALL any_entry(void *found, const char *folder, const char *name)
{
    (void)folder;
    if (strcmp(name, ".DS_Store") == 0) return SDL_ENUM_CONTINUE;
    *(int *)found = 1;
    return SDL_ENUM_SUCCESS;
}

// the files at the top of the old folder (settings, counts, marks): copied, never over one that is there
static SDL_EnumerationResult SDLCALL bring_file(void *to, const char *folder, const char *name)
{
    if (strcmp(name, DATA_FOLDER_POINTER) == 0 || strcmp(name, DATA_FOLDER_MARK) == 0) return SDL_ENUM_CONTINUE;
    char from[DATA_FOLDER_PATH + 256], dest[DATA_FOLDER_PATH + 256];
    SDL_snprintf(from, sizeof from, "%s%s", folder, name);
    SDL_snprintf(dest, sizeof dest, "%s%s", (const char *)to, name);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(from, &info) && info.type == SDL_PATHTYPE_FILE && !SDL_GetPathInfo(dest, NULL) && !SDL_CopyFile(from, dest))
        return SDL_ENUM_FAILURE;
    return SDL_ENUM_CONTINUE;
}

int data_choice_apply(const char *base, const char *current, const char *program, const char *picked, char *target, size_t target_cap, char *why, size_t why_cap)
{
    char home[DATA_FOLDER_PATH], from[DATA_FOLDER_PATH], to[DATA_FOLDER_PATH], own[DATA_FOLDER_PATH] = "";
    why[0] = '\0';
    if (!with_separator(base, home, sizeof home) || !with_separator(current, from, sizeof from) || !with_separator(picked, to, sizeof to))
        return SDL_strlcpy(why, "That folder's path is too long.", why_cap), 0;
    if (program != NULL) with_separator(program, own, sizeof own);
    if (!same(to, from)) {
        if (inside(to, from)) return SDL_strlcpy(why, "That folder is inside the one in use now.", why_cap), 0;
        if (inside(to, own)) return SDL_strlcpy(why, "That folder is inside the program's: an update would remove it.", why_cap), 0;
    }
    int files = 0;
    if (!SDL_EnumerateDirectory(to, any_entry, &files)) return SDL_strlcpy(why, "That folder cannot be read.", why_cap), 0;
    if (files && !same(to, home) && !exists(to, "gamedata") && !exists(to, DATA_FOLDER_MARK)) {
        const size_t n = strlen(to);
        if (n + sizeof GAME_NAME + 1 > sizeof to) return SDL_strlcpy(why, "That folder's path is too long.", why_cap), 0;
        SDL_snprintf(to + n, sizeof to - n, "%s/", GAME_NAME);
        if (!SDL_CreateDirectory(to)) return SDL_strlcpy(why, "A folder cannot be made there.", why_cap), 0;
    }
    if (!same(to, from) && !SDL_EnumerateDirectory(from, bring_file, to)) return SDL_strlcpy(why, "That folder cannot be written.", why_cap), 0;
    char said[DATA_FOLDER_WHY];
    if (!data_folder_point(home, to, said, sizeof said)) return SDL_strlcpy(why, said, why_cap), 0;
    SDL_strlcpy(target, to, target_cap);
    return 1;
}
