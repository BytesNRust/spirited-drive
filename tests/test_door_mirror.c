/* The door mirror's reflection costs nothing once the wide art is off (a 4:3 race after a wide one in the same session, a window back to 4:3): no mirror
 * pass, nothing drawn. door_mirror.c alone, with the viewer around it stood in for here. */
#include "game/sys/port_extras.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/viewer/door_mirror.h"
#include "viewer/drive_light.h"
#include "viewer/drive_session.h"
#include "viewer/drive_wide_private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int wide, passes;
DriveHud drive_hud;
int drive_wide_dash_on(void) { return wide; }
int drive_wide_active(void) { return wide; }
PortSettings port_settings_load(void) { PortSettings s = { 0 }; s.profile = PROFILE_RESTOMOD; return s; }
PortExtras port_extras_load(void) { PortExtras e = { 0 }; e.mirrors = MIRRORS_DOORS; return e; }
int drive_wide_dash_read_art(DashWide *d, const char *path)
{
    (void)path;
    d->rgba = calloc((size_t)DASH_WIDE_W * DASH_WIDE_H, 4);
    if (d->rgba == NULL) return 0;
    memset(d->rgba, 255, (size_t)DASH_WIDE_W * 4 * 4);   /* a glass of four rows */
    return 1;
}
void dash_wide_over(uint8_t *rgba, const uint8_t *over) { (void)rgba; (void)over; }
void dash_wide_free(DashWide *d) { free(d->rgba); d->rgba = NULL; }
int dash_wide_art_at(int x, int y, int width, int drop) { (void)width; (void)drop; return y * DASH_WIDE_W + x; }
static int columns[DASH_WIDE_W];
const int *screen_dash_rest_columns(int width) { (void)width; return columns; }
int screen_dash_rest_row(int y) { return y; }
void drive_light_world_shape(const uint8_t *shape, int width, int height) { (void)shape; (void)width; (void)height; }
int drive_mirror_start_sized(DriveMirror *m, int32_t width, int32_t height)
{
    static uint8_t picture[DRIVE_MIRROR_SHAPE_HEADER + 64 * 1024];
    m->picture = picture, m->width = width, m->height = height;
    return 1;
}
void gen_sky_race_mirror_at(int mirror, float at) { (void)mirror; (void)at; }
void drive_mirror_zoom(DriveMirror *m, int32_t zoom) { (void)m; (void)zoom; }
void drive_mirror_free(DriveMirror *m) { m->picture = NULL; }
int drive_mirror_begin(DriveMirror *m, const DriveMirrorWorld *w, DriveMirrorFrame *f) { (void)m; (void)w; (void)f; passes++; return 0; }
MirrorFrameOps drive_mirror_ops(DriveMirrorFrame *f) { MirrorFrameOps o = { 0 }; (void)f; return o; }

int main(void)
{
    static DashWide art;
    static RaceState race;
    static DriveMirrorWorld world;
    world.race = &race;
    art.rgba = calloc(1, 4);
    wide = 1;
    door_mirror_load(&art, "", "car");
    door_mirror_render(&world, 0);
    CHECK(passes == 1);
    wide = 0;   /* 4:3 now: the last car's glass is still loaded */
    door_mirror_render(&world, 0);
    CHECK(passes == 1);
    door_mirror_load(NULL, "", "");
    free(art.rgba);
    return failures != 0;
}
