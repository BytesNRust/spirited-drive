#include "viewer/gen_sky_race.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/race/terrain_light.h"
#include "game/race/track_mask.h"
#include "game/race/light_synth.h"
#include "game/race/weather.h"
#include "platform/platform.h"
#include "sys/port_profile.h"
#include "sys/port_log.h"
#include "sys/port_settings.h"
#include "viewer/drive_light.h"
#include "viewer/gen_sky.h"
#include "game/race/lamp_flare.h"
#include "viewer/sky_art_draw.h"

static struct {
    char track[16];
    int mirrored;              /* the race's art is the mirrored variant's */
    GenSkyHour hour;
    int state;                 /* 0 not asked yet, 1 on, -1 off for this race */
    const uint8_t *source;     /* the picture that was cut */
    FshEntry art;
    uint8_t *texels, *cover;
    uint32_t *plane;
    int marker, width, height, painted;
    int32_t yaw;               /* the view's this frame */
    int line, rear, rear_body[2];
    FshEntry mirror_art;       /* the same picture cut with a second marker: the rear-view mirror's sky */
    uint8_t *mirror_texels;
    int mirror_marker, mirror_width, mirror_row;   /* the mirror's picture: 0 wide until it has drawn */
    uint32_t *rear_plane;
    const uint8_t *palette;    /* the track's, the frame's own */
} sky;

/* 0 when this race takes no generated sky: rain and snow keep the CD's overcast (TNFS_CD_SKY=1: a developer's switch back to the CD's) */
static int wanted(void)
{
    const char *const off = getenv("TNFS_CD_SKY");
    return sky.track[0] != 0 && port_settings_profile() == PROFILE_RESTOMOD && port_weather() == WEATHER_CLEAR && (off == NULL || off[0] != '1');
}

void gen_sky_race_start(const char *track, int time, int mirrored)
{
    lamp_halo_over_sky(NULL);
    sky.mirrored = mirrored;
    snprintf(sky.track, sizeof sky.track, "%s", track != NULL ? track : "");
    sky.hour = time == LIGHT_TIME_DAWN ? GEN_SKY_DAWN : time == LIGHT_TIME_DUSK ? GEN_SKY_DUSK : time == LIGHT_TIME_NIGHT ? GEN_SKY_NIGHT : GEN_SKY_DAY;
    sky.state = 0, sky.painted = 0, sky.source = NULL, sky.mirror_width = 0;
}

int gen_sky_race_tint(float tint[3])
{
    if (!wanted()) return 0;
    uint8_t *const mask = track_mask_load(sky.track, "sky", 1, 1);
    if (mask == NULL) return 0;
    free(mask);
    if (!gen_sky_tint(sky.hour, tint)) return 0;
    port_log("generated sky: the light's tint %.2f %.2f %.2f\n", tint[0], tint[1], tint[2]);
    return 1;
}

/* the picture's texels as the hour's light leaves them: at night its land takes the night the CD's sky takes, in the race's own colours. Into `out` */
static void lit_texels(const FshEntry *horz, const uint8_t palette[768], uint8_t *out, size_t n)
{
    static SkyArtDraw night;
    memcpy(out, horz->payload, n);
    if (!drive_light_night() || !sky_art_draw_make_indexed(&night, horz, palette)) return;
    uint8_t shown[768];
    drive_light_night_art(&night);
    drive_light_palette(palette, shown);
    sky_art_draw_target(&night, shown);
    const FshEntry *const dark = sky_art_draw_in_palette(&night);
    if (dark != NULL) memcpy(out, dark->payload, n);
    sky_art_draw_free(&night);
}

static int cut(const FshEntry *horz, const uint8_t palette[768])
{
    if (!wanted()) return 0;
    /* white land, black sky; a track whose mirrored picture is another one (TR7's is turned left to right) has a second mask for it */
    const char *name = "sky_mirror";
    uint8_t *land = sky.mirrored ? track_mask_load(sky.track, name, horz->width, horz->height) : NULL;
    if (land == NULL) name = "sky", land = track_mask_load(sky.track, name, horz->width, horz->height);
    if (land == NULL) return 0;
    port_log("generated sky: %s cut by %s\n", sky.track, name);
    const size_t n = (size_t)horz->width * horz->height;
    uint8_t *const texels = malloc(n);
    uint8_t *const lit = texels != NULL ? malloc(n) : NULL;
    if (lit != NULL) lit_texels(horz, palette, lit, n);
    const int marker = lit != NULL ? gen_sky_cut(lit, land, n, texels, 255) : -1;
    uint8_t *const behind = marker > 0 ? malloc(n) : NULL;   /* under 0xff: the 2D layer's copy of the mirror takes that one as nothing drawn */
    const int mirror_marker = behind != NULL ? gen_sky_cut(lit, land, n, behind, marker - 1) : -1;
    free(land);
    free(lit);
    if (sky.cover == NULL) sky.cover = malloc((size_t)GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE);
    if (mirror_marker < 0 || sky.cover == NULL) {
        port_log("generated sky: %s not used: no colour left to mark the sky with\n", sky.track);
        free(texels);
        free(behind);
        return 0;
    }
    free(sky.texels);
    sky.texels = texels, sky.marker = marker, sky.art = *horz, sky.art.payload = texels;
    free(sky.mirror_texels);
    sky.mirror_texels = behind, sky.mirror_marker = mirror_marker, sky.mirror_art = *horz, sky.mirror_art.payload = behind;
    gen_sky_clouds(sky.hour, sky.cover);
    port_log("generated sky: %s, hour %d, marker %d\n", sky.track, (int)sky.hour, marker);
    return 1;
}

const FshEntry *gen_sky_race_art(const FshEntry *horz, const uint8_t palette[768], int *marker)
{
    sky.palette = palette;
    if (sky.state == 0 || (sky.state > 0 && sky.source != horz->payload)) sky.state = cut(horz, palette) ? 1 : -1, sky.source = horz->payload;
    if (sky.state < 0) return NULL;
    *marker = sky.marker;
    return &sky.art;
}

int gen_sky_race_sun(int32_t way[3])
{
    if (sky.state <= 0 || port_weather() != WEATHER_CLEAR) return 0;
    float azimuth = 0.0f, elevation = 0.0f;
    if (sky.hour == GEN_SKY_NIGHT) elevation = 0.21f;   /* the moon: low in the sky, 12 degrees */
    else if (!drive_light_sun(&azimuth, &elevation)) {   /* no made shadows: the hour's own sun */
        TerrainLightSun sun;
        terrain_light_sun_shadowed(sky.hour == GEN_SKY_DAWN ? LIGHT_SYNTH_DAWN : sky.hour == GEN_SKY_DUSK ? LIGHT_SYNTH_DUSK : LIGHT_SYNTH_DAY, &sun);
        azimuth = sun.azimuth, elevation = sun.elevation;
    }
    gen_sky_sun_way(azimuth, elevation, way);
    return 1;
}

typedef struct {
    GenSkyShot shot;
    uint32_t *plane;
    int first, rows;
} PaintJob;

enum { BAND_ROWS = 16 };

static void paint_band(void *ctx, int index)
{
    const PaintJob *job = ctx;
    const int first = job->first + index * BAND_ROWS;
    gen_sky_paint(&job->shot, job->plane, first, first + BAND_ROWS < job->rows ? first + BAND_ROWS : job->rows);
}

const FshEntry *gen_sky_race_mirror(const FshEntry *horz, const uint8_t palette[768], int width, int height)
{
    int marker;
    if (gen_sky_race_art(horz, palette, &marker) == NULL) return NULL;
    sky.mirror_width = width, sky.mirror_row = height / 2;
    return &sky.mirror_art;
}

static void paint(const GenSkyShot *shot, uint32_t *plane, int first, int last)
{
    PaintJob job = { *shot, plane, first, last };
    platform_parallel_for((last - first + BAND_ROWS - 1) / BAND_ROWS, paint_band, &job, platform_cpu_count());
}

void gen_sky_race_paint(int width, int height, int line, int32_t yaw, const int32_t body[2], const int32_t rear_body[2])
{
    sky.painted = 0;
    if (sky.state <= 0) return;
    if (width != sky.width || height != sky.height) {
        free(sky.plane);
        free(sky.rear_plane);
        sky.plane = malloc((size_t)width * height * sizeof *sky.plane);
        sky.rear_plane = malloc((size_t)width * height * sizeof *sky.rear_plane);
        sky.width = width, sky.height = height;
    }
    if (sky.plane == NULL || sky.rear_plane == NULL) return;
    sky.yaw = yaw, sky.line = line, sky.rear = rear_body != NULL;
    if (sky.rear) sky.rear_body[0] = rear_body[0], sky.rear_body[1] = rear_body[1];
    const GenSkyShot shot = { sky.hour, width, height, line, yaw, body != NULL, body != NULL ? body[0] : 0, body != NULL ? body[1] : 0, sky.cover };
    paint(&shot, sky.plane, 0, height);
    sky.painted = 1;
    int black = 0;   /* the darkest colour: what a halo's table makes of it is the halo's own light */
    for (int d = 1; d < 256; d++)
        if (d != sky.marker && sky.palette[3 * d] + sky.palette[3 * d + 1] + sky.palette[3 * d + 2] < sky.palette[3 * black] + sky.palette[3 * black + 1] + sky.palette[3 * black + 2]) black = d;
    const LampHaloSky under = { sky.plane, width, sky.palette, (uint8_t)sky.marker, (uint8_t)black };
    lamp_halo_over_sky(&under);
}

/* the mirror's sky: the one behind, on the rows where the mirror shows and level with its middle; `next` when it does not show */
static const PlatformOverlay *behind(const uint8_t *pixels, int width, int height, const PlatformOverlay *next)
{
    static GenSkyUnder under;
    static PlatformOverlay overlay;
    GenSkyBox box;
    if (sky.mirror_width <= 0 || !gen_sky_find(pixels, width, height, (uint8_t)sky.mirror_marker, &box)) return next;
    const int shown = box.right - box.left + 1;
    const int line = box.top + (int)((int64_t)sky.mirror_row * shown / sky.mirror_width);
    const GenSkyShot shot = { sky.hour, width, height, line, sky.yaw + (1 << 23), sky.rear, sky.rear_body[0], sky.rear_body[1] + line - sky.line,
                              sky.cover };
    paint(&shot, sky.rear_plane, box.top, box.bottom + 1);
    under = (GenSkyUnder){ pixels, sky.rear_plane, width, height, (uint8_t)sky.mirror_marker, next, width / 2 + box.left + shown / 2 };
    overlay = gen_sky_under(&under);
    return &overlay;
}

const PlatformOverlay *gen_sky_race_overlay(const uint8_t *pixels, int width, int height, const PlatformOverlay *next)
{
    static GenSkyUnder under;
    static PlatformOverlay overlay;
    if (!sky.painted || width != sky.width || height != sky.height) return next;
    under = (GenSkyUnder){ pixels, sky.plane, width, height, (uint8_t)sky.marker, behind(pixels, width, height, next), 0 };
    overlay = gen_sky_under(&under);
    return &overlay;
}
