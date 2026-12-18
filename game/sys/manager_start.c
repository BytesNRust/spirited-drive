/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "manager_start.h"

#include <stdio.h>
#include <string.h>

int manager_start_normal(int argc, char *const *argv)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--managed-updates") == 0) continue;
        if (strcmp(argv[i], "--user") != 0 || ++i >= argc) return 0;
    }
    return 1;
}

int big_picture_requested(const char *mode) { return mode != NULL && strcmp(mode, "bigpicture") == 0; }

int manager_start_find(const char *base, int (*is_file)(const char *path, void *ctx), void *ctx, char *out, size_t cap)
{
    if (base == NULL) return 0;
    /* in a bundle the data's folder is Resources and the programs are in MacOS (tools/package_macos.sh); elsewhere the Manager is beside the game, under
     * the Windows zip and installer's name or its own */
    static const char *const BUNDLE[] = { "../MacOS/tnfs-launcher" };
    static const char *const FOLDER[] = { "tnfs-launcher", "tnfs-launcher.exe", "Spirited Drive Manager.exe" };
    const int bundled = strstr(base, ".app/Contents/Resources/") != NULL;
    const char *const *const names = bundled ? BUNDLE : FOLDER;
    const int count = bundled ? 1 : 3;
    for (int i = 0; i < count; i++)
        if (snprintf(out, cap, "%s%s", base, names[i]) < (int)cap && is_file(out, ctx)) return 1;
    return 0;
}
