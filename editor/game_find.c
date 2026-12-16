#include "game_find.h"

#include <stdio.h>
#include <string.h>

/* `out` gets `path` when it is a file; `tried` is told in any case. 1 when found */
static int look(const GameFinder *f, const char *path, char *out, size_t cap, char *tried, size_t tried_cap)
{
    if (tried != NULL && tried_cap > 0) {
        const size_t n = strlen(tried);
        snprintf(tried + n, tried_cap - n, "%s%s", n > 0 ? ", " : "", path);
    }
    if (!f->is_file(path, f->ctx)) return 0;
    snprintf(out, cap, "%s", path);
    return 1;
}

int game_find(const GameFinder *f, char *out, size_t cap, char *tried, size_t tried_cap)
{
    char path[GAME_FIND_PATH];
    if (tried != NULL && tried_cap > 0) tried[0] = '\0';
    if (f->remembered != NULL && f->remembered[0] != '\0' && look(f, f->remembered, out, cap, tried, tried_cap)) return 1;
    /* the Manager's program inside the game's own app (tools/package_macos.sh): that app's game, translocated or not */
    if (f->base != NULL && strstr(f->base, ".app/Contents/Resources/") != NULL &&
        snprintf(path, sizeof path, "%s../MacOS/tnfs", f->base) < (int)sizeof path && f->is_file(path, f->ctx))   /* (not listed as tried: Studio has none there) */
        return look(f, path, out, cap, tried, tried_cap);
    if (f->base != NULL && strstr(f->base, "/AppTranslocation/") == NULL) {
        if (snprintf(path, sizeof path, "%s../../../%s", f->base, GAME_FIND_APP_EXE) < (int)sizeof path && look(f, path, out, cap, tried, tried_cap)) return 1;
        /* beside this program: the Linux and Windows folders that hold both */
        static const char *const BESIDE[] = { "tnfs", "tnfs.exe", "Spirited Drive.exe" };
        for (int i = 0; i < 3; i++)
            if (snprintf(path, sizeof path, "%s%s", f->base, BESIDE[i]) < (int)sizeof path && look(f, path, out, cap, tried, tried_cap)) return 1;
    }
    if (snprintf(path, sizeof path, "/Applications/%s", GAME_FIND_APP_EXE) < (int)sizeof path && look(f, path, out, cap, tried, tried_cap)) return 1;
    if (f->home != NULL && snprintf(path, sizeof path, "%sApplications/%s", f->home, GAME_FIND_APP_EXE) < (int)sizeof path &&
        look(f, path, out, cap, tried, tried_cap)) return 1;
    char app[GAME_FIND_PATH];
    if (f->by_bundle_id != NULL && f->by_bundle_id(app, sizeof app, f->ctx) && game_find_program_of(app, path, sizeof path) &&
        look(f, path, out, cap, tried, tried_cap)) return 1;
    /* where the Windows installer (packaging/windows/spirited-drive.iss) and the .deb (tools/package_deb.sh) put it */
    if (f->local_appdata != NULL && snprintf(path, sizeof path, "%s/Programs/Spirited Drive/Spirited Drive.exe", f->local_appdata) < (int)sizeof path &&
        look(f, path, out, cap, tried, tried_cap)) return 1;
    if (f->program_files != NULL && snprintf(path, sizeof path, "%s/Spirited Drive/Spirited Drive.exe", f->program_files) < (int)sizeof path &&
        look(f, path, out, cap, tried, tried_cap)) return 1;
    if (f->deb && look(f, "/opt/spirited-drive/tnfs", out, cap, tried, tried_cap)) return 1;
    if (look(f, "./tnfs", out, cap, tried, tried_cap)) return 1;
    snprintf(out, cap, "./tnfs");
    return 0;
}

int game_find_is_app_program(const char *path)
{
    static const char TAIL[] = ".app/Contents/MacOS/tnfs";
    const size_t n = path != NULL ? strlen(path) : 0;
    return n >= sizeof TAIL - 1 && strcmp(path + n - (sizeof TAIL - 1), TAIL) == 0;
}

/* the game's program by its name, where there is no .app: tnfs, the Windows installer's and zip's exe, the .deb's link and the AppImage */
static int is_program_name(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    const size_t n = strlen(name);
    return strcmp(name, "tnfs") == 0 || strcmp(name, "tnfs.exe") == 0 || strcmp(name, "Spirited Drive.exe") == 0 || strcmp(name, "spirited-drive") == 0 ||
           (strncmp(name, "Spirited-Drive", 14) == 0 && n > 9 && strcmp(name + n - 9, ".AppImage") == 0);
}

int game_find_program_of(const char *picked, char *out, size_t cap)
{
    if (picked == NULL) return 0;
    size_t n = strlen(picked);
    if (n == 0 || n >= GAME_FIND_PATH) return 0;
    if (game_find_is_app_program(picked) || is_program_name(picked)) return snprintf(out, cap, "%s", picked) < (int)cap;
    while (n > 1 && picked[n - 1] == '/') n--;
    if (n < 5 || strncmp(picked + n - 4, ".app", 4) != 0) return 0;
    return snprintf(out, cap, "%.*s/Contents/MacOS/tnfs", (int)n, picked) < (int)cap;
}
