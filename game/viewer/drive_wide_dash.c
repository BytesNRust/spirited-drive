/* port: the wide dash art of the car being driven (dash_wide.h), read from the player's folder. Restored and Restomod, in the car, on a
 * screen wider than 640 and at field of view 0; anything else, or no file, keeps the dash's sides stretched. */
#include "viewer/drive_wide_private.h"

#include "core/formats/png.h"
#include "game/platform/platform.h"
#include "game/sys/palette.h"
#include "game/sys/port_profile.h"
#include "game/viewer/dash_wide.h"
#include "game/viewer/drive_light.h"
#include "game/viewer/screen_layout.h"

#include <stdio.h>
#include <string.h>

static DashWide art;
static char art_stem[COCKPIT_NAME];   /* the car the file was looked for */
static int art_on;

static void load(const char *stem)
{
    snprintf(art_stem, sizeof art_stem, "%s", stem);
    dash_wide_free(&art);
    char user[1024], path[1100];
    if (!platform_user_dir(user, sizeof user) || snprintf(path, sizeof path, "%sdash_wide/%s.png", user, stem) >= (int)sizeof path) return;
    size_t size = 0;
    uint8_t *const data = platform_read_data_file(path, &size);
    if (data == NULL) return;
    uint32_t w = 0, h = 0;
    PngImage img = { 0 };
    if (png_size(data, size, &w, &h) == PNG_OK && w == DASH_WIDE_W && h == DASH_WIDE_H && png_read(data, size, &img) == PNG_OK && !img.indexed
        && dash_wide_take(&art, img.pixels))
        printf("wide dash: %s.png\n", stem);
    else
        fprintf(stderr, "wide dash: %s.png is not a %d x %d RGBA picture\n", stem, DASH_WIDE_W, DASH_WIDE_H);
    if (img.pixels != NULL) png_free(img.pixels);
    platform_free_file(data);
}

static void over_frame(const void *user, uint8_t *wide, int top, int bottom)
{
    (void)user;
    dash_wide_rows(&art, wide, drive_wide.width, DASH_DROP, LAYER_KEY, top, bottom);
}

static void over_classes(const void *user, uint8_t *classes, int top, int bottom)
{
    (void)user;
    dash_wide_class_rows(&art, classes, drive_wide.width, DASH_DROP, LIGHT_CLASS_DASH, top, bottom);
}

void drive_wide_dash_frame(int in_car, LayerCompose *c)
{
    art_on = 0;
    if (in_car && drive_wide.width > SCREEN_W && drive_wide.width <= DASH_WIDE_W && drive_wide.fov_adjust == 0 && lit_palette != NULL
        && drive_hud.cockpit_ready && port_settings_load().profile != PROFILE_STOCK) {
        if (strcmp(art_stem, drive_hud.dash_stem) != 0) load(drive_hud.dash_stem);
        art_on = art.rgba != NULL;
    }
    screen_dash_extend(art_on);
    if (!art_on) return;
    dash_wide_colours(&art, lit_palette, palette_usable());
    c->over = over_frame;
}

void drive_wide_dash_classed(LayerCompose *c)
{
    if (c->over != NULL) c->over = over_classes;
}
