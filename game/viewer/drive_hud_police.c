/* The drive HUD's police screen (004214e4) and the dashboard's load again behind it (004217a8); drive_hud.c calls them. */
#include "viewer/drive_hud_internal.h"
#include "viewer/drive_hud_mask.h"

#include "game/platform/platform.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/sys/shape_bank.h"
#include "game/race/dash_load.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* 004214e4's calls: the file from SIMDATA/MISC (upper case on a case-sensitive file system; the original's dir
 * 005246e8 is passed empty, the port's path being longer than its 80 bytes), the race palette. */
static void police_free_bank(void *ctx, uint8_t *bank)
{
    DriveHud *h = ((CockpitSurfaces *)ctx)->h;
    (void)bank;
    platform_free_file(h->dash_bank);
    h->dash_bank = NULL;
}

static uint8_t *police_load(void *ctx, const char *name)
{
    const DriveHud *h = ((CockpitSurfaces *)ctx)->h;
    char path[ROOTED_PATH];
    const size_t dir = strlen(h->root) + 1 + strlen(h->misc_dir);
    snprintf(path, sizeof path, "%s/%s%s", h->root, h->misc_dir, name);
    size_t size = 0;
    uint8_t *file = resource_load(path, &size);
    if (file == NULL) {
        for (size_t i = dir; path[i] != '\0'; i++) path[i] = (char)toupper((unsigned char)path[i]);
        file = resource_load(path, &size);
    }
    if (file == NULL || shape_bank_valid(file, size)) return file;
    port_log("drive_hud: %s is not a shape bank the game can read\n", path);   /* port: refused as a missing one */
    resource_free(file);
    return NULL;
}

static void police_palette_read(void *ctx)
{
    DriveHud *h = ((CockpitSurfaces *)ctx)->h;
    race_palette_read(h->palette, 0, RACE_PALETTE_COLOURS, h->colours.saved);
}

static void police_palette_write(void *ctx, const uint8_t *colours)
{
    DriveHud *h = ((CockpitSurfaces *)ctx)->h;
    race_palette_write(h->palette, 0, 0xfe, colours);
    drive_hud_rgb_from_palette(h);
}

static void police_palette_bank(void *ctx, uint8_t *bank, const uint8_t *palette)
{
    race_palette_remap_track_bank(((CockpitSurfaces *)ctx)->h->palette, bank, palette);
}

static void police_movie(void *ctx) { (void)ctx; }  /* 00464240: the word 00524e63 is 0 in --drive */

void drive_hud_draw_police(DriveHud *h, RaceState *race, CockpitSurfaces *s)
{
    const CockpitPoliceOps ops = { s, police_free_bank, police_load, police_palette_read, police_palette_write,
                                   police_palette_bank, drive_hud_surface_select, police_movie };
    HudViewClipInputs view_clip = drive_hud_view_clip_inputs(s->screen.pitch, s->screen.clip_bottom);
    view_clip.unknown_4c5390 = race->phase;  /* a replay takes the 'R' pictures, fitted to the palette; 'D' writes theirs over the controls' colours (#1236) */
    const CockpitPoliceInputs in = { 0, race->stop_notice[0], (int16_t)resource_german(), 0, "", view_clip };
    const int had = h->police.screen_bank != NULL;
    if (cockpit_police(&ops, &h->cockpit, &h->police, &h->hud, &in) != 0 && !had)
        port_log("drive_hud: no police screen\n");
}

/* 004217a8's calls. */
static void reload_free_saved(void *ctx)
{
    DriveHud *h = ((CockpitSurfaces *)ctx)->h;
    resource_free(h->police.screen_bank);
    h->police.screen_bank = NULL, h->police.screen = NULL;
}

static void reload_none(void *ctx) { (void)ctx; }  /* 00464a30 (no back buffer here); port: 00473614 is platform only */

static void reload_load(void *ctx)
{
    CockpitSurfaces *s = ctx;
    DriveHud *h = s->h;
    size_t size = 0;
    h->dash_bank = read_bank(h->root, h->dash_path, h->dash_dir_length, &size);
    h->dash_serial = next_dash_serial();
    if (h->dash_bank != NULL && h->dash_paint != NULL) h->dash_paint(h, h->dash_bank, size);
    if (h->dash_bank == NULL || cockpit_load(&h->cockpit, &h->cockpit_world, &h->hud, s->race, &h->keys.dash_camera,
                                             h->dash_bank, size, h->dash_fmm, h->dash_stem, DRIVE_HUD_HIGH_RES, 0) != 0) {
        port_log("drive_hud: the dashboard did not load again\n");
        h->cockpit_ready = 0;
    }
}

static void reload_palette_copy(void *ctx)
{
    DriveHud *h = ((CockpitSurfaces *)ctx)->h;
    race_palette_write(h->palette, 0, 0xfe, h->colours.saved);
    drive_hud_rgb_from_palette(h);
}

static void reload_palette_bank(void *ctx, uint8_t *bank, uint8_t *palette)
{
    if (bank != NULL && palette != NULL) race_palette_remap_track_bank(((CockpitSurfaces *)ctx)->h->palette, bank, palette);
}

static void reload_redraw(void *ctx)
{
    CockpitSurfaces *s = ctx;
    if (s->h->cockpit_ready) drive_hud_redraw_now(s->h, s);
}

void drive_hud_reload_cockpit(DriveHud *h, RaceState *race, CockpitSurfaces *s)
{
    const CockpitReloadOps ops = { s, reload_free_saved, reload_none, drive_hud_surface_select, reload_none, reload_load,
                                   reload_palette_copy, reload_palette_bank, reload_redraw };
    CockpitReloadState st = { h->police.screen_bank != NULL, 0, 0 };
    const CockpitReloadInputs in = { 0, 0, race->stop_notice[0], race->stop_notice[1], 0, h->keys.dash_camera,
                                     race->chase.kind, DRIVE_HUD_LIVE_RACE };
    cockpit_reload(&ops, &h->cockpit, &st, &in);
}
