/* port: the wide dash art of the car being driven (dash_wide.h), read from the player's folder, else the game's data. Restored and Restomod, in the car, on a
 * screen wider than 640 at any field of view (the dash stays put, as the CD's); anything else, or no file, keeps the dash's sides stretched. */
#include "viewer/drive_wide_private.h"

#include "core/formats/png.h"
#include "game/platform/platform.h"
#include "game/sys/data_path.h"
#include "game/sys/mod_set.h"
#include "game/sys/port_profile.h"
#include "game/viewer/dash_wide.h"
#include "game/viewer/door_mirror.h"
#include "game/race/dash_mask.h"
#include "game/race/wiper.h"
#include "viewer/ported_view.h"
#include "viewer/track_viewer_cars.h"
#include "game/viewer/drive_light.h"
#include "game/viewer/screen_layout.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the CD blade's glints stand this many layer rows over the parked picture */
enum { BLADE_REACH = 6 };

static DashWide art;
static char art_stem[COCKPIT_NAME];   /* the car the file was looked for */
static int art_on;
static int mirror_set, mirror_x, mirror_top, mirror_width;   /* the car's .txt */
static unsigned art_serial;   /* the dash load the files were read for: again at each race's start */
/* the art's wiper blade: its pictures (parked first), what each measures from the pivot, and this frame's */
static DashWide blades[DASH_WIDE_BLADES];
static DashBladeShape shapes[DASH_WIDE_BLADES];
static int blade_count, blade_shown, pivot_x, pivot_y;
static DashBladePose blade_pose;
static int hidden_at[SCREEN_W * SCREEN_H], hidden_base, hidden_count, hidden_width;   /* the layer pixels not shown, for the screen width they were listed for: the .txt's boxes first, then the parked picture's */
static DashWidePoly hide_box[DASH_WIDE_HIDES];   /* the car's .txt hide= polygons */
static int hide_count;

/* the picture at `path` into `d`: 0 with none (said only for a file that is not the art's kind) */
static int read_art(DashWide *d, const char *path)
{
    size_t size = 0;
    uint8_t *const data = platform_read_data_file(path, &size);
    if (data == NULL) return 0;
    uint32_t w = 0, h = 0;
    PngImage img = { 0 };
    const int ok = png_size(data, size, &w, &h) == PNG_OK && w == DASH_WIDE_W && h == DASH_WIDE_H && png_read(data, size, &img) == PNG_OK
                   && !img.indexed && dash_wide_take(d, img.pixels);
    if (ok) printf("wide dash: %s\n", strrchr(path, '/') != NULL ? strrchr(path, '/') + 1 : path);
    else fprintf(stderr, "wide dash: %s is not a %d x %d RGBA picture\n", path, DASH_WIDE_W, DASH_WIDE_H);
    if (img.pixels != NULL) png_free(img.pixels);
    platform_free_file(data);
    return ok;
}

int drive_wide_dash_read_art(DashWide *d, const char *path) { return read_art(d, path); }

/* <car>_wiper.png and <car>_wiper1.png.. beside the art in `folder`: up to the first that is not there */
static void load_blades(const char *folder, const char *stem)
{
    for (int i = 0; i < DASH_WIDE_BLADES; i++) {
        char path[1100], number[2] = "";
        if (i > 0) number[0] = (char)('0' + i);
        if (snprintf(path, sizeof path, "%s%s_wiper%s.png", folder, stem, number) >= (int)sizeof path || !read_art(&blades[i], path)
            || !dash_wide_blade_measure(blades[i].rgba, pivot_x, pivot_y, &shapes[i]))
            return;
        blade_count = i + 1;
    }
}

/* whether the dash on screen is a mod's: its pictures do not meet the game's own wide art, which stays off then */
int drive_dash_from_mod(void)
{
    const char *dirs[DATA_PATH_MODS_MAX];
    const int n = mod_set_dirs(dirs, DATA_PATH_MODS_MAX);
    for (int i = 0; i < n; i++) {
        char path[DATA_PATH_MAX];
        if (snprintf(path, sizeof path, "%s/%s", dirs[i], drive_hud.dash_path) < (int)sizeof path && data_path_exists(path)) return 1;
    }
    return 0;
}

/* the car's art: the player's <user folder>/dash_wide/<car>.png, else the game's own data/dash_wide/<car>.png (TNFS_DASH_WIDE=<folder> in its place).
 * With a mod's dash, only the player's or a mod's own. `path` gets the file read, `folder` what is before its name. 0 with none. */
static int read_car_art(const char *stem, char *path, char *folder, size_t cap)
{
    char user[1024], found[DATA_PATH_CANDIDATES][DATA_PATH_MAX], name[96];
    const char *const env = getenv("TNFS_DASH_WIDE");
    if (platform_user_dir(user, sizeof user) && snprintf(folder, cap, "%sdash_wide/", user) < (int)cap
        && snprintf(path, cap, "%s%s.png", folder, stem) < (int)cap && read_art(&art, path))
        return 1;
    const int modded = drive_dash_from_mod();
    if (!modded && env != NULL && env[0] != '\0')
        return snprintf(folder, cap, "%s/", env) < (int)cap && snprintf(path, cap, "%s%s.png", folder, stem) < (int)cap && read_art(&art, path);
    snprintf(name, sizeof name, "dash_wide/%s.png", stem);
    (void)data_path_candidates(name, found);
    for (int i = 0; i < (modded ? 1 : DATA_PATH_CANDIDATES); i++) {   /* the first is the mods' */
        if (found[i][0] == '\0' || !data_path_exists(found[i]) || snprintf(path, cap, "%s", found[i]) >= (int)cap || !read_art(&art, path)) continue;
        snprintf(folder, cap, "%.*s", (int)(strlen(path) - strlen(stem) - strlen(".png")), path);
        return 1;
    }
    return 0;
}

/* the body in the car's paint: what <car>_body.png beside the art marks */
static void paint_body(const char *folder, const char *stem, const uint8_t rgb[3])
{
    char path[1100];
    static DashWide mask;
    if (snprintf(path, sizeof path, "%s%s_body.png", folder, stem) < (int)sizeof path && read_art(&mask, path)) dash_wide_paint(art.rgba, mask.rgba, rgb);
    dash_wide_free(&mask);
}

/* <car>_mask.png beside the art: what is lit at night on the sides and the join, the dash mask's colours (dash_mask.h). Without it all of the art is the dash's. */
static void load_mask(const char *folder, const char *stem)
{
    char path[1100];
    if (snprintf(path, sizeof path, "%s%s_mask.png", folder, stem) >= (int)sizeof path) return;
    size_t size = 0;
    uint8_t *const data = platform_read_data_file(path, &size);
    if (data == NULL) return;
    uint32_t w = 0, h = 0;
    uint8_t *const classes = malloc((size_t)DASH_WIDE_W * DASH_WIDE_H);
    if (classes != NULL && png_size(data, size, &w, &h) == PNG_OK && w == DASH_WIDE_W && h == DASH_WIDE_H && dash_mask_parse(data, size, DASH_WIDE_W, DASH_WIDE_H, classes))
        dash_wide_take_mask(&art, classes);
    else fprintf(stderr, "wide dash: %s%s_mask.png is not a %d x %d mask\n", folder, stem, DASH_WIDE_W, DASH_WIDE_H);
    free(classes);
    platform_free_file(data);
}

static void load(const char *stem)
{
    snprintf(art_stem, sizeof art_stem, "%s", stem);
    dash_wide_free(&art);
    for (int i = 0; i < DASH_WIDE_BLADES; i++) dash_wide_free(&blades[i]);
    blade_count = 0;
    hidden_width = 0, hide_count = 0;
    mirror_set = 0;
    char path[1100], folder[1100];
    if (!read_car_art(stem, path, folder, sizeof path)) { door_mirror_load(NULL, "", ""); return; }
    door_mirror_load(&art, folder, stem);   /* before the paint: the mirror's housing takes it */
    const int stem_end = (int)strlen(path) - (int)strlen(".png");
    uint8_t rgb[3];
    if (drive_cars_dash_paint(rgb)) paint_body(folder, stem, rgb);
    load_mask(folder, stem);
    snprintf(path + stem_end, sizeof path - (size_t)stem_end, ".txt");
    size_t size = 0;
    uint8_t *const text = platform_read_data_file(path, &size);
    if (text == NULL) return;
    hide_count = dash_wide_hide_read((const char *)text, size, hide_box, DASH_WIDE_HIDES);
    mirror_set = dash_wide_mirror_read((const char *)text, size, &mirror_x, &mirror_top, &mirror_width);
    if (dash_wide_pivot_read((const char *)text, size, &pivot_x, &pivot_y)) load_blades(folder, stem);
    float on_glass[DASH_WIDE_BLADES];
    const int given = dash_wide_angles_read((const char *)text, size, on_glass, DASH_WIDE_BLADES);
    for (int i = 0; i < blade_count && i < given; i++) shapes[i].plane = on_glass[i];
    platform_free_file(text);
}

static void over_frame(const void *user, uint8_t *wide, int top, int bottom)
{
    (void)user;
    dash_wide_rows(&art, wide, drive_wide.width, DASH_DROP, LAYER_KEY, top, bottom);
    if (blade_count > 0 && blade_shown == 0)   /* parked it lies on the dash */
        dash_wide_blade_rows(&blades[0], wide, drive_wide.width, DASH_DROP, &blade_pose, -1, -1, top, bottom);
}

/* sweeping it goes under the layer and the art: the glass shows it and the dash hides its root */
static void under_frame(const void *user, uint8_t *wide, int top, int bottom)
{
    (void)user;
    if (blade_shown > 0) dash_wide_blade_rows(&blades[blade_shown], wide, drive_wide.width, DASH_DROP, &blade_pose, -1, -1, top, bottom);
}

static void under_classes(const void *user, uint8_t *classes, int top, int bottom)
{
    (void)user;
    if (blade_shown > 0)
        dash_wide_blade_rows(&blades[blade_shown], classes, drive_wide.width, DASH_DROP, &blade_pose, -1, LIGHT_CLASS_DASH, top, bottom);
}

static void over_classes(const void *user, uint8_t *classes, int top, int bottom)
{
    (void)user;
    const int lit = drive_light_gauges_lit() && port_gauge_light() > 0 ? LIGHT_CLASS_LIT : -1;   /* port (gauge_light), as the CD's dash (drive_wide.c) */
    dash_wide_class_rows(&art, classes, drive_wide.width, DASH_DROP, LIGHT_CLASS_DASH, lit, drive_wide_lit_pixel, top, bottom);
    if (blade_count > 0 && blade_shown == 0)
        dash_wide_blade_rows(&blades[0], classes, drive_wide.width, DASH_DROP, &blade_pose, -1, LIGHT_CLASS_DASH, top, bottom);
}

int drive_wide_dash_on(void) { return art_on && drive_wide.width > SCREEN_W; }

void drive_wide_dash_update(int in_car)
{
    art_on = 0;
    if (in_car && drive_wide.width > SCREEN_W && drive_wide.width <= DASH_WIDE_W && drive_hud.rgb != NULL
        && drive_hud.cockpit_ready && port_settings_load().profile != PROFILE_STOCK) {
        if (art_serial != drive_hud.dash_serial || strcmp(art_stem, drive_hud.dash_stem) != 0) {
            art_serial = drive_hud.dash_serial;
            load(drive_hud.dash_stem);
        }
        art_on = art.rgba != NULL;
    }
    screen_dash_extend(art_on);
    screen_dash_zoom(art_on ? screen_dash_zoom_for(drive_wide.width, drive_wide.fov_adjust) : 1.0);
    if (!art_on) return;
    dash_wide_fit(&art, drive_hud.rgb);   /* the frame's palette, there before the first frame */
    for (int i = 0; i < blade_count; i++) dash_wide_fit(&blades[i], drive_hud.rgb);
}

void drive_wide_dash_frame(int in_car, LayerCompose *c)
{
    drive_wide_dash_update(in_car);
    if (!art_on) return;
    c->over = over_frame;
    if (blade_count == 0) return;
    blade_pose.x = (float)pivot_x, blade_pose.y = (float)pivot_y;
    blade_shown = dash_wide_blade_pick(shapes, blade_count, ported_view_wiper_fraction(), &blade_pose.turn, &blade_pose.scale);
    c->under = under_frame;
}

int drive_wide_dash_has_blade(void) { return art_on && blade_count > 0; }

int drive_wide_dash_wiper(WiperBlade *out)
{
    if (!art_on || blade_count < 2) return 0;
    float top = shapes[1].angle, len = 0.0f;
    for (int i = 1; i < blade_count; i++) {
        if (shapes[i].angle > top) top = shapes[i].angle;
        if (shapes[i].len > len) len = shapes[i].len;
    }
    memset(out, 0, sizeof *out);
    out->x = (float)screen_dash_frame_x(drive_wide.width, pivot_x - (DASH_WIDE_W - drive_wide.width) / 2);
    out->y = (float)screen_dash_frame_y(pivot_y - DASH_WIDE_Y + DASH_DROP);
    out->len = len * (float)screen_dash_zoom_now(), out->park = shapes[0].angle, out->top = top;
    out->unseen = 1;
    return 1;
}

int drive_wide_dash_has_hide(void)
{
    return art_on && hide_count > 0;
}

/* the layer pixel of an art pixel (ax, ay) on this screen, or -1 off the layer */
static int layer_at(int ax, int ay)
{
    const int x = ax - (DASH_WIDE_W - drive_wide.width) / 2, y = ay - DASH_WIDE_Y + DASH_DROP;
    const int sx = x - drive_wide.width / 2 + SCREEN_W / 2, sy = y < DASH_DROP + HUD_BAR_HEIGHT ? HUD_BAR_HEIGHT : y - DASH_DROP;
    return sx < 0 || sx >= SCREEN_W || sy < 0 || sy >= SCREEN_H ? -1 : sy * SCREEN_W + sx;
}

/* the layer pixels the CD's dash does not show: the .txt's hide= boxes (the door mirror it draws where the art made glass), and, while the art's blade is away from rest,
 * where the parked picture lies (the CD dash has its own blade about there) and a few rows above it */
int drive_wide_dash_hidden(const int **at)
{
    *at = hidden_at;
    if (!art_on || (hide_count == 0 && (blade_count < 2 || blade_shown <= 0))) return 0;
    if (hidden_width != drive_wide.width) {
        static uint8_t listed[SCREEN_W * SCREEN_H];
        memset(listed, 0, sizeof listed);
        hidden_width = drive_wide.width, hidden_base = hidden_count = 0;
        for (int k = 0; k < hide_count; k++) {
            const DashWidePoly *const shape = &hide_box[k];
            int x0 = DASH_WIDE_W, y0 = DASH_WIDE_H, x1 = 0, y1 = 0;
            for (int c = 0; c < shape->count; c++) {
                x0 = shape->x[c] < x0 ? shape->x[c] : x0, x1 = shape->x[c] > x1 ? shape->x[c] : x1;
                y0 = shape->y[c] < y0 ? shape->y[c] : y0, y1 = shape->y[c] > y1 ? shape->y[c] : y1;
            }
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) {
                    const int i = dash_wide_inside(shape, x, y) ? layer_at(x, y) : -1;
                    if (i >= 0 && !listed[i]) listed[i] = 1, hidden_at[hidden_count++] = i;
                }
        }
        hidden_base = hidden_count;
        if (blade_count >= 2)
            for (int y = 0; y < DASH_WIDE_H; y++)
                for (int x = 0; x < DASH_WIDE_W; x++) {
                    if (blades[0].rgba[((size_t)y * DASH_WIDE_W + x) * 4 + 3] < 128) continue;
                    for (int up = 0; up <= BLADE_REACH; up++) {   /* upwards only: under it the dash starts */
                        const int i = layer_at(x, y - up);
                        if (i >= 0 && !listed[i]) listed[i] = 1, hidden_at[hidden_count++] = i;
                    }
                }
    }
    return blade_count >= 2 && blade_shown > 0 ? hidden_count : hidden_base;
}

void drive_wide_dash_grab(uint8_t *out, int x, int y, int w, int h)
{
    if (art_on) dash_wide_grab(&art, out, x, y, w, h, drive_wide.width, DASH_DROP);
}

int32_t drive_wide_dash_mirror_scale(int picture_w, int32_t scale)
{
    return art_on && mirror_set && mirror_width > 0 && picture_w > 0 ? (int32_t)((double)mirror_width * screen_dash_zoom_now() * 65536 / picture_w) : scale;
}

void drive_wide_dash_mirror(int mirror_w, ScreenPoint *at)
{
    if (art_on && mirror_set) dash_wide_mirror_at(mirror_x, mirror_top, drive_wide.width, DASH_DROP, mirror_w, &at->x, &at->y);
}

void drive_wide_dash_classed(LayerCompose *c)
{
    if (c->over != NULL) c->over = over_classes;
    if (c->under != NULL) c->under = under_classes;
}
