/* The drive HUD's loading: the dashboard's files and the cockpit's parts read from the data root (drive_hud.c draws; drive_hud_internal.h is what they share).
 * Split out of drive_hud.c; no behaviour change. */
#include "viewer/drive_hud.h"
#include "viewer/drive_hud_internal.h"
#include "viewer/drive_hud_mask.h"
#include "viewer/dash_box.h"
#include "viewer/drive_replay.h"
#include "viewer/drive_session.h"
#include "formats/fmm.h"
#include "game/race/car_registry.h"
#include "game/platform/platform.h"
#include "game/gfx/blit.h"
#include "game/gfx/clip.h"
#include "game/gfx/flat.h"
#include "game/sys/key_codes.h"
#include "game/sys/port_extras.h"
#include "game/sys/car_radar_of.h"
#include "game/sys/port_log.h"
#include "game/sys/shape_bank.h"
#include "game/sys/resource.h"
#include "game/race/dash_controls.h"
#include "game/race/dash_load.h"
#include "game/race/hud_cycle.h"
#include "game/race/hud_keys.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/race/race_chase.h"
#include "game/race/race_panel.h"
#include "game/race/race_view.h"
#include "game/race/hud_colours.h"
#include "game/race/hud_frame.h"
#include "game/race/hud_redraw.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum { HIGH_RES = DRIVE_HUD_HIGH_RES };

/* A name 00450838 / 0041e3f4 builds in its 80 bytes as the original's, under the data root ("SIMDATA/..."): read
 * from the root, upper case past the directory when the mixed-case name is missing (the CD's files are). The root
 * stays out of those 80 bytes, which a long one would cut. */
static uint8_t *read_sized(const char *root, const char *path, size_t dir_length, size_t *size)
{
    char full[ROOTED_PATH];
    const int n = snprintf(full, sizeof full, "%s/%s", root, path);
    if (n < 0 || n >= (int)sizeof full) return NULL;
    uint8_t *file = platform_read_file(full, size);
    if (file != NULL) return file;
    for (size_t i = strlen(root) + 1 + dir_length; full[i] != '\0'; i++) full[i] = (char)toupper((unsigned char)full[i]);
    return platform_read_file(full, size);
}

/* port: a shape bank read as read_sized does, refused as a missing one when the HUD and the cockpit cannot read it within its
 * bytes (shape_bank_valid: a damaged or hostile mod's) */
uint8_t *read_bank(const char *root, const char *path, size_t dir_length, size_t *size)
{
    uint8_t *bank = read_sized(root, path, dir_length, size);
    if (bank == NULL || shape_bank_valid(bank, *size)) return bank;
    port_log("drive_hud: %s is not a shape bank the game can read\n", path);
    platform_free_file(bank);
    return NULL;
}


/* port (dep59): the dash bank's reads, counted: drive_hud.dash_serial */
unsigned next_dash_serial(void)
{
    static unsigned reads;
    return ++reads != 0 ? reads : ++reads;
}
int drive_hud_cockpit(DriveHud *h, RaceState *race, const char *data_root, const char *stem)
{
    char dir[COCKPIT_PATH];
    /* port: the exe's German cockpits are SIMDATA/GDASH/ (0042a188, 0041f9a0): its speedo reads km/h, and in the frame
     * it differs from DASH's mph dial only in those numbers. So the dial follows the units, as the needle does. */
    const int n = snprintf(dir, sizeof dir, "%s", resource_kmh() ? "SIMDATA/GDASH/" : "SIMDATA/DASH/");
    snprintf(h->root, sizeof h->root, "%s", data_root);
    CockpitFiles files;
    if (n < 0 || n >= (int)sizeof dir || cockpit_paths(&files, dir, stem, HIGH_RES) != 0) return 0;
    size_t bank_size = 0, fmm_size = 0;
    snprintf(h->dash_path, sizeof h->dash_path, "%s", files.bank);
    snprintf(h->dash_stem, sizeof h->dash_stem, "%s", stem);
    snprintf(h->misc_dir, sizeof h->misc_dir, "SIMDATA/MISC/");
    h->dash_dir_length = (size_t)n;
    h->dash_bank = read_bank(h->root, files.bank, (size_t)n, &bank_size);
    h->dash_serial = next_dash_serial();
    if (h->dash_bank != NULL && h->dash_paint != NULL) h->dash_paint(h, h->dash_bank, bank_size);
    h->dash_fmm = read_sized(h->root, files.fmm, (size_t)n, &fmm_size);
    const Car *const driver = race->cars[race_slot(race->player)];
    h->cockpit.radar = car_radar_of(driver != NULL ? driver->model : -1);   /* port: an added car's own place for the detector */
    h->cockpit.speed_digits = car_speed_digits_of(driver != NULL ? driver->model : -1);   /* port: an added car's own place for the speed in figures */
    const int wants_digits = h->cockpit.speed_digits.step != 0;
    h->cockpit.rpm_bar = car_rpm_bar_of(driver != NULL ? driver->model : -1);   /* port: likewise its rev bar */
    const int wants_bar = h->cockpit.rpm_bar.on;
    h->cockpit_ready = h->dash_bank != NULL && h->dash_fmm != NULL && fmm_check(h->dash_fmm, fmm_size, DRIVE_VIEW_W, DRIVE_VIEW_H) == 0 &&
                       cockpit_load(&h->cockpit, &h->cockpit_world, &h->hud, race, &h->keys.dash_camera, h->dash_bank,
                                    bank_size, h->dash_fmm, stem, HIGH_RES, 1) == 0;
    /* port: an added car only: a CD car's view stays the original's */
    h->view_floor = h->cockpit_ready && driver != NULL && car_registry_is_added(driver->model) ? fmm_view_floor(h->dash_fmm, fmm_size, DRIVE_VIEW_W, DRIVE_VIEW_H) : 0;
    if (h->cockpit_ready && wants_digits && h->cockpit.speed_digits.step == 0) port_log("drive_hud: %s has no num0..num9 and numb for speed_digits\n", files.bank);
    if (h->cockpit_ready && wants_bar && !h->cockpit.rpm_bar.on) port_log("drive_hud: %s has no rpmd, rpml and rpmr of one size inside the dash for rpm_bar\n", files.bank);
    if (!h->cockpit_ready) port_log("drive_hud: no dashboard from %s\n", files.bank);
    else if (!drive_mirror_start(&h->mirror, &h->cockpit)) port_log("drive_hud: no mirror picture\n");  /* 0044bd64 */
    return h->cockpit_ready;
}

void free_parts(DriveHud *h)
{
    for (int r = 0; r < DASH_PART_ROWS; r++)
        for (int c = 0; c < DASH_PART_COLUMNS; c++) platform_free_file(h->parts[r][c]), h->parts[r][c] = NULL;
}

/* one of the mask's parts: a single run list, NULL when missing or when it does not fit the screen */
static uint8_t *read_part(const char *root, const char *path, size_t dir_length)
{
    size_t size = 0;
    uint8_t *part = read_sized(root, path, dir_length, &size);
    if (part != NULL && fmm_list_check(part, size, 0, DRIVE_VIEW_W, DRIVE_VIEW_H) != 0) platform_free_file(part), part = NULL;
    return part;
}

int drive_hud_read(DriveHud *h, const char *data_root)
{
    memset(h, 0, sizeof *h);
    char dir[DASH_PATH];
    const int n = snprintf(dir, sizeof dir, "SIMDATA/MISC/");
    snprintf(h->root, sizeof h->root, "%s", data_root);
    DashFiles files;
    if (n < 0 || n >= (int)sizeof dir || dash_load_paths(&files, dir, (int16_t)resource_german(), HIGH_RES) != 0) return 0;
    size_t bank_size = 0, mmb_size = 0;
    h->bank = read_bank(h->root, files.bank, (size_t)n, &bank_size);
    h->mmb = read_sized(h->root, files.mmb, (size_t)n, &mmb_size);
    if (h->mmb != NULL && mmb_check(h->mmb, mmb_size, DRIVE_VIEW_W, DRIVE_VIEW_H) != 0) platform_free_file(h->mmb), h->mmb = NULL;
    if (h->bank == NULL || h->mmb == NULL) {
        port_log("drive_hud: no %s or %s\n", files.bank, files.mmb);
        drive_hud_free(h);
        return 0;
    }
    int parts = 1;
    for (int r = 0; r < DASH_PART_ROWS; r++)
        for (int c = 0; c < DASH_PART_COLUMNS; c++)
            parts = parts && (h->parts[r][c] = read_part(h->root, files.parts[r][c], (size_t)n)) != NULL;
    if (!parts) {
        port_log("drive_hud: no %s and the other parts, the mask from %s\n", files.parts[0][0], files.mmb);
        free_parts(h);
    }
    /* port: the distance unit's word comes from the bank of the units' language when that is not the language's */
    DashFiles units;
    if (resource_kmh() != resource_german() && dash_load_paths(&units, dir, (int16_t)resource_kmh(), HIGH_RES) == 0)
        h->units_bank = read_bank(h->root, units.bank, (size_t)n, &bank_size);
    return 1;
}
