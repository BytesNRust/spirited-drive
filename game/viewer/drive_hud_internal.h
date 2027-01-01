/* What drive_hud.c (the drawing), drive_hud_load.c (the loading) and drive_hud_police.c (the police screen) share; nothing else includes it. */
#ifndef TNFS_DRIVE_HUD_INTERNAL_H
#define TNFS_DRIVE_HUD_INTERNAL_H

#include "viewer/drive_hud.h"

#include <stddef.h>
#include <stdint.h>

enum { ROOTED_PATH = 1024 };

uint8_t *read_bank(const char *root, const char *path, size_t dir_length, size_t *size);   /* drive_hud_load.c */
unsigned next_dash_serial(void);
void free_parts(DriveHud *h);

/* 00421160's surfaces: the frame (004c2da0 and the default both) and 004c2d98. */
typedef struct {
    DriveHud *h;
    RaceState *race;
    QuadTarget screen, back, target;
} CockpitSurfaces;

/* drive_hud.c */
QuadTarget *drive_hud_surface_select(void *ctx, HudSurface s);
void drive_hud_redraw_now(DriveHud *h, CockpitSurfaces *s);
void drive_hud_rgb_from_palette(DriveHud *h);   /* the frame's colours from the race palette's */
/* drive_hud_police.c */
void drive_hud_draw_police(DriveHud *h, RaceState *race, CockpitSurfaces *s);
void drive_hud_reload_cockpit(DriveHud *h, RaceState *race, CockpitSurfaces *s);

#endif
