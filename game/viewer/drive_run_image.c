/* --drive's picture (drive_run.c): the dash's lit colours and the overlays over a frame, and a screenshot's file. */
#include "viewer/gen_sky_race.h"
#include "viewer/drive_light.h"
#include "viewer/drive_audio.h"
#include "viewer/pedals_hud.h"
#include "game/viewer/map_disc.h"
#include "viewer/drive_run_private.h"
#include "game/viewer/replay_vhs.h"
#include "viewer/drive_session.h"
#include "viewer/light_edit.h"
#include "game/viewer/wrong_way_draw.h"
#include "game/sys/resource.h"
#include "game/sys/port_extras.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int vhs_wanted = -1;          /* port (replay_vhs): read as the race starts; -1 not read (a headless screenshot) */
static int vhs_fades;                /* port (replay_vhs_display): read with it */

/* port: the baked light's ambient at the car the dash is of (drive_light.h) */
void drive_light_dash_node(void)
{
    const Car *car = drive_sim.race.cars[race_slot(drive_sim.race.player)];
    float ratio[3];
    drive_light_dash_ratio(ported_view_car_ratio(car, ratio) ? ratio : NULL);
}

/* port (gauge_light = 5): a palette for each colour the dash paints (drive_wide_lit_colours), `palette` lit through it; how many */
int drive_lit_colour_palettes(const uint8_t *palette, uint8_t out[PLATFORM_LIT_SLOTS][768])
{
    uint8_t rgb[PLATFORM_LIT_SLOTS][3];
    const int n = drive_wide_lit_colours(rgb, PLATFORM_LIT_SLOTS);
    int made = 0;
    for (int i = 0; i < n; i++)
        if (!drive_light_palette_lit_colour(palette, rgb[i], out[made])) break;
        else made++;
    return made == n ? n : 0;
}

/* port: the baked light's time of day tints the 3D's pixels only (drive_light.h), the picture as the window shows it */
/* port (pedals_hud): what the input word gives the player's car, over the frame; a replay has no hands on it */
const uint8_t *drive_pedals_readout(const uint8_t *shown, int width, int height, const uint8_t *palette, int below)
{
    const RaceState *race = &drive_sim.race;
    if (drive_pedals_on < 0) drive_pedals_on = port_extras_load().pedals_hud;
    if (!drive_pedals_on || race->replay != 0 || drive_hud.police.screen != NULL || drive_wide_no_hud()) return shown;
    const CarInputShown given = car_input_shown(race, race->player);
    return pedals_hud_compose(1, shown, width, height, palette, &given, below);
}

/* port (#417): the circle behind the clear map where this frame's map is (map_disc.h); NULL when the frame shows none */
static const PlatformOverlay *map_backdrop(void)
{
    if (!drive_hud.map_clear || drive_hud.police.screen != NULL || drive_wide_no_hud()) return NULL;
    const ScreenPoint at = drive_wide_map_at();
    return map_disc_overlay(drive_hud.map + DRIVE_VIEW_HEADER, DRIVE_MAP_W, DRIVE_MAP_H, at.x, at.y, drive_wide_active() ? drive_wide.scale : 1);
}

/* port (replay_vhs): Customize's VHS replay over a replay, Restomod only (the other modes read Off) */
void drive_vhs_read(void)
{
    const PortExtras e = port_extras_load();
    vhs_wanted = e.replay_vhs, vhs_fades = e.replay_vhs_display;
}

static int vhs_level(void)
{
    if (vhs_wanted < 0) drive_vhs_read();
    return vhs_replay_shown(drive_sim.race.replay, drive_sim.race.phase) ? vhs_wanted : VHS_OFF;
}

static int vhs_deck_now(void) { return vhs_deck(drive_sim.race.phase, drive_replay.dir.button, drive_sim.race.unknown_4c5398 == 0); }

/* 1 when the display is on screen; told of every step, so that a headless run knows it too */
static int vhs_letters(void)
{
    static VhsDisplay display;
    const int level = vhs_level();
    return vhs_display(&display, vhs_fades, level, (uint32_t)drive_sim.race.tick, vhs_deck_now());
}

void drive_vhs_sound(void)
{
    (void)vhs_letters();
    drive_audio_tape(drive_sim.race.sound_silent ? VHS_OFF : vhs_level());
}

const PlatformOverlay *drive_frame_overlay(const uint8_t *shown, int width, int height)
{
    static VhsPicture vhs;
    drive_vhs_sound();
    const int clear_from = vhs_clear_from(height, drive_sim.race.replay != 0 && drive_replay_bare());   /* as drive_hud hides them */
    vhs.no_letters = !vhs_letters();
    return vhs_picture(&vhs, vhs_level(), (uint32_t)drive_sim.race.tick, width, height, clear_from, vhs_deck_now(), gen_sky_race_overlay(shown, width, height, map_backdrop()));
}

void drive_compose_image(const uint8_t *shown, int width, const uint8_t *palette, ViewerImage *out)
{
    const int height = drive_output_height();
    {   /* port (light_edit): a screenshot of a race with the editor on shows its lines, which checks them headless */
        const Car *followed = drive_sim.race.cars[race_slot(drive_sim.race.player)];
        if (!drive_light_editor_started) light_edit_start(&drive_light_editor, light_edit_wanted()), drive_light_editor_started = 1;
        shown = light_edit_compose(&drive_light_editor, shown, width, height, palette, followed != NULL ? (uint32_t)followed->node : 0);
    }
    shown = drive_pedals_readout(shown, width, height, palette, 0);
    shown = wrong_way_compose(&drive_wrong_way, shown, width, height, palette, resource_german());   /* port (wrong_way) */
    drive_light_dash_node();   /* the dash's ratio before the mask is asked for (drive_light_needs_split) */
    *out = (ViewerImage){ .pixels = shown, .rgb = palette, .width = width, .height = height, .overlay = drive_frame_overlay(shown, width, height) };
    out->mask = drive_light_world_mask(shown, (size_t)width * (size_t)height);
    if (out->mask == NULL) return;
    static uint8_t world[768], half[768], lit[768], colours[PLATFORM_LIT_SLOTS][768];
    drive_light_dash_node();
    drive_light_palette(palette, world);
    drive_light_palette_half(palette, half);
    out->colour_count = drive_lit_colour_palettes(palette, colours);
    out->world = world, out->half = half, out->lit = drive_light_palette_lit(palette, lit) ? lit : NULL;
    out->colours = out->colour_count > 0 ? colours[0] : NULL;
}

int write_drive_ppm(const char *path, const uint8_t *shown, int width, const uint8_t *palette)
{
    ViewerImage im;
    drive_compose_image(shown, width, palette, &im);
    return track_viewer_write_ppm_image(path, &im);
}
