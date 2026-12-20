/* Finding the game the editor runs and installs into (split from main.c) */
#include "main_internal.h"
#include "app.h"
#include "ui.h"
#include "app_select.h"
#include "game_find.h"
#include "light_photo.h"
#include "path_expand.h"
#include "workspace.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef __APPLE__   /* Show in Finder runs `open -R` */
#include <sys/wait.h>
#include <spawn.h>

extern char **environ;
#endif

/* the finder's questions to the file system and the system */
static int sdl_is_file(const char *path, void *ctx)
{
    (void)ctx;
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

#if defined(__APPLE__)
/* the game's app wherever Launch Services knows it by its bundle identifier (renamed, moved, on another volume) */
static int mdfind_game(char *app, size_t cap, void *ctx)
{
    (void)ctx;
    FILE *p = popen("/usr/bin/mdfind \"kMDItemCFBundleIdentifier == '" GAME_FIND_BUNDLE_ID "'\" 2>/dev/null", "r");
    if (p == NULL) return 0;
    const int got = fgets(app, (int)cap, p) != NULL;
    pclose(p);
    if (!got) return 0;
    app[strcspn(app, "\r\n")] = '\0';
    return app[0] != '\0';
}
#endif

int editor_path_has_dir(const char *dir, const char *sub)
{
    char probe[APP_PATH + 32];
    struct stat st;
    return dir[0] != '\0' && snprintf(probe, sizeof probe, "%s/%s", dir, sub) < (int)sizeof probe && stat(probe, &st) == 0 && S_ISDIR(st.st_mode);
}

/* The game's program, when --game is not given: the one the user located, the app beside this one (the DMG's "Spirited Drive.app" next to
 * "Spirited Drive Studio.app", in the Applications folder or anywhere both were dragged), /Applications, ~/Applications, the app the system knows
 * by its bundle id, else ./tnfs as a build tree has it (game_find.h). `tried` gets every place; `memo` is the file the located game is kept in. */
/* The player's documents folder, with a trailing slash; NULL when the system has none. TNFS_STUDIO_DOCUMENTS is a test's own: the real one is never written by a test. */
const char *editor_documents_dir(void)
{
    static char own[GAME_FIND_PATH];
    const char *given = getenv("TNFS_STUDIO_DOCUMENTS");
    if (given != NULL && given[0] != '\0' && snprintf(own, sizeof own, "%s/", given) < (int)sizeof own) return own;
    return SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
}

int editor_default_game(char *out, size_t cap, char *tried, size_t tried_cap, char *memo, size_t memo_cap)
{
    const char *docs = editor_documents_dir();
    memo[0] = '\0';
    char remembered[GAME_FIND_PATH] = "";
    if (docs != NULL && snprintf(memo, memo_cap, "%sSpirited Drive Studio/game.txt", docs) < (int)memo_cap) {
        FILE *f = fopen(memo, "rb");
        if (f != NULL) {
            if (fgets(remembered, sizeof remembered, f) != NULL) remembered[strcspn(remembered, "\r\n")] = '\0';
            fclose(f);
        }
    }
    const char *search = getenv("TNFS_STUDIO_GAME_SEARCH");   /* "off": a test that needs the game not to be found, whatever is installed on the machine */
    if (search != NULL && strcmp(search, "off") == 0) return out[0] = '\0', snprintf(tried, tried_cap, "(the search is off: TNFS_STUDIO_GAME_SEARCH)"), 0;
    GameFinder finder = { .base = SDL_GetBasePath(), .home = SDL_GetUserFolder(SDL_FOLDER_HOME), .remembered = remembered, .is_file = sdl_is_file };
#if defined(_WIN32)
    finder.local_appdata = getenv("LOCALAPPDATA");
    finder.program_files = getenv("ProgramFiles");
#elif defined(__linux__)
    finder.deb = 1;
#endif
#if defined(__APPLE__)
    finder.by_bundle_id = mdfind_game;
#endif
    return game_find(&finder, out, cap, tried, tried_cap);
}
