/* What drive_hud.c (the drawing) and drive_hud_load.c (the loading) share; nothing else includes it. */
#ifndef TNFS_DRIVE_HUD_INTERNAL_H
#define TNFS_DRIVE_HUD_INTERNAL_H

#include "viewer/drive_hud.h"

#include <stddef.h>
#include <stdint.h>

enum { ROOTED_PATH = 1024 };

uint8_t *read_bank(const char *root, const char *path, size_t dir_length, size_t *size);   /* drive_hud_load.c */
unsigned next_dash_serial(void);
void free_parts(DriveHud *h);

#endif
