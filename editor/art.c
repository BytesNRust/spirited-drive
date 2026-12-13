#include "art.h"

#include <SDL3/SDL.h>

#include <stdio.h>

static const char NAME[] = "GENERIC.FAM";

/* 1 when `path` is a file */
static int is_file(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

/* The folder ("" or the bundle's Resources) beside the running program that holds `file`; with `folder`, its path, else `file`'s */
static int beside(const char *file, int folder, char *out, size_t cap)
{
    static const char *const BESIDE[] = { "", "../Resources/" };   /* the folder SDL names, then the bundle's Resources from MacOS */
    const char *base = SDL_GetBasePath();   /* ".../Spirited Drive Studio.app/Contents/Resources/" in a bundle, the program's folder otherwise */
    if (base == NULL) return 0;
    for (size_t i = 0; i < sizeof BESIDE / sizeof *BESIDE; ++i) {
        char path[4096];
        const int n = snprintf(path, sizeof path, "%s%s%s", base, BESIDE[i], file);
        if (n > 0 && (size_t)n < sizeof path && (size_t)n < cap && is_file(path)) {
            if (folder) snprintf(out, cap, "%s%s", base, BESIDE[i]);
            else snprintf(out, cap, "%s", path);
            return 1;
        }
    }
    return 0;
}

int art_generic_find(char *out, size_t cap) { return beside(NAME, 0, out, cap); }

int art_empty_car_find(char *out, size_t cap) { return beside("empty_car/mod.ini", 1, out, cap); }
