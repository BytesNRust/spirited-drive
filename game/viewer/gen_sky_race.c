#include "viewer/gen_sky_race.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "game/gfx/sky_behind.h"
#include "game/race/terrain_light.h"
#include "game/race/track_mask.h"
#include "game/race/track_traits.h"
#include "game/race/light_synth.h"
#include "game/race/weather.h"
#include "platform/platform.h"
#include "sys/palette.h"
#include "sys/port_profile.h"
#include "sys/port_log.h"
#include "sys/port_settings.h"
#include "viewer/drive_light.h"
#include "viewer/gen_sky.h"
#include "viewer/sky_tilt.h"
#include "viewer/sky_art_draw.h"
#include "viewer/sun_flare.h"

static struct {
    char track[16];
    int mirrored;              /* the race's art is the mirrored variant's */
    GenSkyHour hour;
    int state;                 /* 0 not asked yet, 1 on, -1 off for this race */
    const uint8_t *source;     /* the picture that was cut */
    FshEntry art;
    uint8_t *texels, *cover;
    uint8_t *edge;             /* the sky's share of the land texels about the outline (gen_sky_edge_cover), NULL none */
    unsigned edge_serial;      /* changes with each cut */
    uint32_t *plane;
    int marker, width, height, painted;
    int32_t yaw;               /* the view's this frame */
    int line, rear, rear_body[2];
    float focal;
    /* the same picture cut with a marker of its own for each mirror (the inside one, the door's: two pictures of their own size and level on one screen) */
    struct {
        FshEntry art;
        uint8_t *texels;
        uint32_t *plane;       /* its sky behind, the frame's size */
        int marker;            /* -1: no colour left for it */
        int width, row;        /* the mirror's picture and its level row: 0 wide until it has drawn */
        float at;              /* that row's height on the screen, 0..1; under 0: found from the sky's box */
    } mirror[GEN_SKY_MIRRORS];
    const uint8_t *palette;    /* the track's, the frame's own */
    GenSkyShot shot;           /* the frame's, as gen_sky_race_paint had it */
    int covered;               /* this frame's is the weather's covered sky: in the picture, not under it */
    uint8_t shown[768];        /* and the palette it is shown with */
    const void *hour_art;      /* that one, once counted */
    uint32_t cd[256];          /* how many of the CD sky's texels have each colour: the picture's, or the hour's own sky's */
    int *tilt;                 /* the frame's columns moved with the camera's roll; `most` 0: level */
    int most, body_down;       /* and the sun's */
    uint8_t foot_rgb[3];       /* the picture's foot colour */
    int flare;                 /* how much of the sun's flare shows, percent; -1 before the race's first frame */
    int open;                  /* percent of the sun the cockpit leaves open (gen_sky_race_sun_cover) */
} sky;

static GenSkyDeck deck;   /* the covered sky's clouds, of the race's hour */

/* the root the sky's choices are picked by: a clone's is the track it looks like, its masks are its own (sky.track) */
static const char *look(void) { return track_look_of(sky.track); }

/* 0 when this race takes no generated sky: the game's own horizon stays (TNFS_CD_SKY=1: a developer's switch back to the CD's) */
static int wanted(void)
{
    const char *const off = getenv("TNFS_CD_SKY");
    return sky.track[0] != 0 && port_settings_profile() == PROFILE_RESTOMOD && (off == NULL || off[0] != '1');
}

/* City's tracks (CY1..CY3): their noon is overcast, as on the CD */
static int city(void) { return (look()[0] | 32) == 'c' && (look()[1] | 32) == 'y'; }

void gen_sky_race_start(const char *track, int time, int mirrored)
{
    sky_behind_set(NULL);
    sky.mirrored = mirrored;
    snprintf(sky.track, sizeof sky.track, "%s", track != NULL ? track : "");
    sky.hour = time == LIGHT_TIME_DAWN ? GEN_SKY_DAWN : time == LIGHT_TIME_DUSK ? GEN_SKY_DUSK : time == LIGHT_TIME_NIGHT ? GEN_SKY_NIGHT : GEN_SKY_DAY;
    if (strcasecmp(track_look_of(sky.track), "TR4") == 0) sky.hour = GEN_SKY_NIGHT;   /* Lost Vegas, and its clones, are always the night, whatever time the race carries */
    sky.state = 0, sky.painted = 0, sky.source = NULL, sky.flare = -1, sky.open = 100;
    for (int m = 0; m < GEN_SKY_MIRRORS; m++) sky.mirror[m].width = 0;
}

int gen_sky_race_tint(float tint[3])
{
    if (!wanted() || port_weather() != WEATHER_CLEAR) return 0;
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

/* the row where a coast's horizon drawing starts its water; 0 for any other track */
static int coast_sea(void)
{
    static const struct { char track[4]; int sea; } COASTS[] = { { "CL1", 64 }, { "CL2", 81 }, { "CL3", 86 } };
    for (size_t c = 0; c < sizeof COASTS / sizeof *COASTS; c++)
        if (strcmp(COASTS[c].track, look()) == 0) return COASTS[c].sea;
    return 0;
}

/* The coast's horizons (BYTES-820): the sea of the drawing from `sea` down. Under the mask's edge, the rows above it (CL2's and CL3's brown
 * haze) take that water, and at dawn and dusk the far sea leans to the sky's low colour */
static void sea(uint8_t *texels, const FshEntry *horz, const uint8_t *land, const uint8_t palette[768], int marker, const int under_it[GEN_SKY_MIRRORS])
{
    const int from = coast_sea();
    if (from == 0) return;
    int top = 0;
    while (top < horz->height && land[(size_t)top * horz->width] == 0) top++;
    uint8_t shown[768], usable[256], low[3];
    drive_light_palette(palette, shown);
    memcpy(usable, palette_usable(), sizeof usable);
    usable[marker] = 0;
    for (int m = 0; m < GEN_SKY_MIRRORS; m++)
        if (under_it[m] >= 0) usable[under_it[m]] = 0;
    gen_sky_colour(sky.hour, 0.0f, low);
    gen_sky_sea(texels, horz->width, horz->height, top, from, shown, usable, low,
                sky.hour == GEN_SKY_DAWN || sky.hour == GEN_SKY_DUSK ? 0.6f : 0.0f);
}

/* the mood's mist over the hills' foot (Vertigo Ridge, Industrial), in the colour its sky takes at the horizon */
static void haze(uint8_t *texels, const FshEntry *horz, const uint8_t palette[768], int marker, const int under_it[GEN_SKY_MIRRORS])
{
    const GenSkyMood *const mood = gen_sky_mood(look());
    if (mood == NULL || mood->haze <= 0.0f || mood->hour[sky.hour] == NULL) return;
    uint8_t shown[768], usable[256];
    drive_light_palette(palette, shown);
    memcpy(usable, palette_usable(), sizeof usable);
    usable[marker] = 0;
    for (int m = 0; m < GEN_SKY_MIRRORS; m++)
        if (under_it[m] >= 0) usable[under_it[m]] = 0;
    gen_sky_haze(texels, horz->width, horz->height, (int16_t)horz->misc[1], shown, usable, marker, mood->hour[sky.hour]->sky[0], mood->haze);
    port_log("generated sky: %s hazed\n", sky.track);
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
    uint8_t *const texels = malloc(n + (size_t)horz->width);   /* a row more: gen_sky_foot_row */
    uint8_t *const lit = texels != NULL ? malloc(n) : NULL;
    uint8_t *const clean = lit != NULL ? malloc(n) : NULL;
    if (clean != NULL) {   /* the edge is cleaned on the noon picture, before the night darkens it */
        memcpy(clean, horz->payload, n);
        gen_sky_clean_edge(clean, land, horz->width, horz->height, palette);
        FshEntry noon = *horz;
        noon.payload = clean;
        lit_texels(&noon, palette, lit, n);
        free(clean);
    } else if (lit != NULL) {
        lit_texels(horz, palette, lit, n);
    }
    const int marker = lit != NULL ? gen_sky_cut(lit, land, n, texels, 255) : -1;
    uint8_t *behind[GEN_SKY_MIRRORS] = { NULL };
    int under_it[GEN_SKY_MIRRORS], next = marker - 1;   /* under 0xff: the 2D layer's copy of the mirror takes that one as nothing drawn */
    for (int m = 0; m < GEN_SKY_MIRRORS; m++) {
        behind[m] = marker > 0 && next >= 0 ? malloc(n) : NULL;
        under_it[m] = behind[m] != NULL ? gen_sky_cut(lit, land, n, behind[m], next) : -1;
        next = under_it[m] - 1;
    }
    memset(sky.cd, 0, sizeof sky.cd);
    sky.hour_art = NULL;
    for (size_t i = 0; marker > 0 && i < n; i++)
        if (land[i] == 0) sky.cd[((const uint8_t *)horz->payload)[i]]++;
    free(sky.edge);
    sky.edge = NULL, sky.edge_serial++;
    /* the wider dither is the hills': City's skylines, TR7's thin shapes and the coast's sea line keep the one-texel outline */
    if (marker > 0 && !city() && !coast_sea() && !((look()[0] | 32) == 't' && (look()[1] | 32) == 'r' && look()[2] == '7') && (sky.edge = malloc(n)) != NULL) gen_sky_edge_cover(land, horz->width, horz->height, sky.edge);
    if (marker > 0) sea(texels, horz, land, palette, marker, under_it);
    for (int m = 0; m < GEN_SKY_MIRRORS; m++)
        if (under_it[m] >= 0) sea(behind[m], horz, land, palette, marker, under_it);
    free(land);
    free(lit);
    port_log_detail("generated sky: markers %d %d %d\n", marker, under_it[0], under_it[1]);
    if (sky.cover == NULL) sky.cover = malloc((size_t)GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE);
    if (under_it[0] < 0 || sky.cover == NULL) {
        port_log("generated sky: %s not used: no colour left to mark the sky with\n", sky.track);
        free(texels);
        for (int m = 0; m < GEN_SKY_MIRRORS; m++) free(behind[m]);
        return 0;
    }
    free(sky.texels);
    sky.texels = texels, sky.marker = marker, sky.art = *horz, sky.art.payload = texels;
    gen_sky_foot_row(texels, horz->width, horz->height, (int16_t)horz->misc[1] > 0 ? (size_t)(int16_t)horz->misc[1] : 0, marker);
    haze(texels, horz, palette, marker, under_it);   /* after the foot row: its flat rows are told by their one colour, which the dither would break */
    for (int m = 0; m < GEN_SKY_MIRRORS; m++)
        if (under_it[m] >= 0) haze(behind[m], horz, palette, under_it[m], under_it);
    sky.art.height++, sky.art.payload_size = n + (size_t)horz->width;
    for (int m = 0; m < GEN_SKY_MIRRORS; m++) {
        free(sky.mirror[m].texels);
        sky.mirror[m].texels = behind[m], sky.mirror[m].marker = under_it[m], sky.mirror[m].art = *horz, sky.mirror[m].art.payload = behind[m];
    }
    gen_sky_clouds(sky.hour, sky.cover);
    gen_sky_deck(&deck, sky.cover);
    port_log("generated sky: %s, hour %d, marker %d\n", sky.track, (int)sky.hour, marker);
    return 1;
}

void gen_sky_race_hour_art(const FshEntry *art)
{
    if (sky.state <= 0 || art->payload == sky.hour_art) return;
    sky.hour_art = art->payload;
    memset(sky.cd, 0, sizeof sky.cd);
    /* its upper half: all sky, the land stands lower */
    for (size_t i = 0, n = (size_t)art->width * (size_t)(art->height / 2); i < n; i++) sky.cd[((const uint8_t *)art->payload)[i]]++;
}

const FshEntry *gen_sky_race_art(const FshEntry *horz, const uint8_t palette[768], int *marker)
{
    sky.palette = palette;
    if (sky.state == 0 || (sky.state > 0 && sky.source != horz->payload)) sky.state = cut(horz, palette) ? 1 : -1, sky.source = horz->payload;
    if (sky.state < 0) return NULL;
    *marker = sky.marker;
    return &sky.art;
}

const uint8_t *gen_sky_race_edge(int *rows, unsigned *serial)
{
    *rows = sky.art.height - 1, *serial = sky.edge_serial;   /* the row of gen_sky_foot_row is not the picture's */
    return sky.state > 0 ? sky.edge : NULL;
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

const FshEntry *gen_sky_race_mirror(int mirror, const FshEntry *horz, const uint8_t palette[768], int width, int height, int covered)
{
    int marker;
    const int clear = port_weather() == WEATHER_CLEAR;
    /* a mirror without the weather's sky keeps the CD's */
    if ((!clear && !covered) || gen_sky_race_art(horz, palette, &marker) == NULL || sky.mirror[mirror].marker < 0) return NULL;
    sky.mirror[mirror].width = clear ? width : 0, sky.mirror[mirror].row = height / 2;   /* covered: in the mirror's picture, not under it */
    sky.mirror[mirror].at = -1.0f;
    return &sky.mirror[mirror].art;
}

void gen_sky_race_mirror_at(int mirror, float at) { sky.mirror[mirror].at = at; }

static void paint(const GenSkyShot *shot, uint32_t *plane, int first, int last)
{
    PaintJob job = { *shot, plane, first, last };
    static GenSkyColumn *columns;   /* the frame's, for every band; without the memory the rows work them out */
    static int room;
    if (shot->width > room) {
        free(columns);
        columns = malloc((size_t)shot->width * sizeof *columns);
        room = columns != NULL ? shot->width : 0;
    }
    if (columns != NULL) gen_sky_columns(&job.shot, columns);
    job.shot.columns = columns;
    platform_parallel_for((last - first + BAND_ROWS - 1) / BAND_ROWS, paint_band, &job, platform_cpu_count());
}

/* what reads the pixel below (smoke, dust, halos, shadows) acts on the sky over its pixels (sky_behind.h) */
static void sky_under_frame(const uint8_t *palette)
{
    int black = 0, white = 0, darkest = 3 * 256, lightest = -1;   /* what a table makes of these two is what it makes of the sky */
    for (int d = 0; d < 256; d++) {
        if (d == sky.marker || d == sky.mirror[0].marker || d == sky.mirror[1].marker) continue;
        const int sum = palette[3 * d] + palette[3 * d + 1] + palette[3 * d + 2];
        if (sum < darkest) darkest = sum, black = d;
        if (sum > lightest) lightest = sum, white = d;
    }
    drive_light_palette(sky.palette, sky.shown);
    const SkyBehind under = { .shown = sky.shown, .sky = sky.plane, .width = sky.width, .palette = palette, .marker = sky.marker, .mirror_marker = sky.mirror[0].marker, .door_marker = sky.mirror[1].marker,
                              .black = (uint8_t)black, .white = (uint8_t)white };
    sky_behind_set(&under);
}

/* the covered sky's grey: the weather's colour as the frame shows it (`sky.shown`) */
static const uint8_t *covered_colour(const uint8_t fog[3], const uint8_t rain[256])
{
    static uint8_t colour[3];
    const int at = palette_nearest(sky.palette, palette_usable(), fog[0], fog[1], fog[2]);
    drive_light_palette(sky.palette, sky.shown);
    memcpy(colour, sky.shown + 3 * at, 3);
    /* dawn and dusk: the light's tint leaves the fog's colour, compensated past white, with a hue of its own (olive); the sky takes the hue of the CD's rain sky, greyed */
    if (port_weather() != WEATHER_FOG && (sky.hour == GEN_SKY_DAWN || sky.hour == GEN_SKY_DUSK)) {
        uint64_t sum[3] = { 0 }, n = 0;
        for (int i = 0; i < 256; i++) {
            for (int k = 0; k < 3; k++) sum[k] += (uint64_t)sky.cd[i] * sky.shown[3 * rain[i] + k];
            n += sky.cd[i];
        }
        if (n > 0) {
            const uint8_t cd[3] = { (uint8_t)(sum[0] / n), (uint8_t)(sum[1] / n), (uint8_t)(sum[2] / n) };
            const uint8_t today[3] = { colour[0], colour[1], colour[2] };
            gen_sky_warm_grey(sky.hour, today, cd, colour);
        }
    }
    return colour;
}

static struct {
    uint32_t tick;
    int level;
    GenSkyBolt bolt;   /* the last strike drawn: its place is chosen once, from the view it is first seen from */
} lightning;

void gen_sky_race_lightning(uint32_t tick, int level) { lightning.tick = tick, lightning.level = level; }

static void bolt_over(const GenSkyShot *shot, uint32_t *plane, int first, int last)
{
    uint32_t strike = 0;
    const int age = weather_strike_age(lightning.tick, &strike);
    if (age < 0 || lightning.level <= 0) return;
    if (strike != lightning.bolt.strike) lightning.bolt.strike = strike, lightning.bolt.azimuth = gen_sky_bolt_azimuth(&sky.shot, strike);
    lightning.bolt.age = age, lightning.bolt.level = lightning.level;
    gen_sky_bolt(shot, &lightning.bolt, plane, first, last);
}

/* the frame's sky into sky.plane: painted level, on rows to spare above and below, and then read with the columns moved when the road banks */
static void paint_sky(int bolt)
{
    static uint32_t *level;
    static size_t room;
    int margin = sky.most > 0 ? (sky.most / 12 + 1) * 12 : 0;   /* 12: a multiple of every block of the sky's */
    const size_t need = (size_t)sky.width * (size_t)(sky.height + 2 * margin);
    if (margin > 0 && need > room) {
        free(level);
        level = malloc(need * sizeof *level);
        room = level != NULL ? need : 0;
    }
    if (margin > 0 && level == NULL) margin = 0;
    uint32_t *const into = margin > 0 ? level + (size_t)margin * sky.width : sky.plane;
    paint(&sky.shot, into, -margin, sky.height + margin);
    if (bolt) bolt_over(&sky.shot, into, 0, sky.height);
    if (margin > 0) sky_tilt_words(into, sky.width, sky.height, margin, sky.tilt, sky.plane);
}

int gen_sky_race_overcast(const uint8_t fog[3], const uint8_t rain[256], uint32_t tick)
{
    if (sky.state <= 0 || !sky.painted) return -1;
    sky.shot.overcast = covered_colour(fog, rain), sky.shot.drift = gen_sky_drift(tick);
    sky.shot.weather = port_weather(), sky.shot.deck = &deck;
    sky.covered = 1;
    paint_sky(1);
    sky_under_frame(sky.palette);
    return sky.marker;
}

/* `plane`'s colours (its column is the picture's plus `shift`) into the `marker` pixels of `box`, in the colours of `sky.shown` */
static void bake(uint8_t *pixels, int pitch, const int32_t box[4], const uint32_t *plane, int stride, int shift, int marker, const uint8_t *flash)
{
    static int16_t near[32 * 32 * 32];   /* the palette's colour for a cell of 8 steps a side, -1 not sought yet */
    static uint8_t near_palette[768];
    static int made;
    if (!made || memcmp(near_palette, sky.shown, 768) != 0) memset(near, 0xff, sizeof near), memcpy(near_palette, sky.shown, 768), made = 1;
    static const int BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    const uint8_t *const usable = palette_usable();
    for (int y = box[1]; y < box[3]; y++) {
        uint8_t *const row = pixels + (size_t)y * (size_t)pitch;
        const uint32_t *const from = plane + (size_t)y * (size_t)stride;
        for (int x = box[0]; x < box[2]; x++) {
            if (row[x] != marker) continue;
            const int push = BAYER[y & 3][x & 3] - 8;   /* dithered: the palette has few greys */
            int cell = 0;
            for (int bits = 16; bits >= 0; bits -= 8) {
                const int v = (int)(from[x + shift] >> bits & 255) + push;
                cell = cell << 5 | (v < 0 ? 0 : v > 255 ? 255 : v) >> 3;
            }
            if (near[cell] < 0) near[cell] = (int16_t)palette_nearest(sky.shown, usable, (cell >> 10) * 8 + 4, (cell >> 5 & 31) * 8 + 4, (cell & 31) * 8 + 4);
            row[x] = flash != NULL ? flash[near[cell]] : (uint8_t)near[cell];
        }
    }
}

void gen_sky_race_bake(uint8_t *pixels, int pitch, const int32_t box[4], const uint8_t *flash)
{
    if (!sky.covered) return;
    const int32_t in[4] = { box[0] < 0 ? 0 : box[0], box[1] < 0 ? 0 : box[1], box[2] > sky.width ? sky.width : box[2], box[3] > sky.height ? sky.height : box[3] };
    bake(pixels, pitch, in, sky.plane, sky.width, 0, sky.marker, flash);
}

int gen_sky_race_mirror_marker(int mirror)
{
    return sky.state > 0 ? sky.mirror[mirror].marker : -1;
}

void gen_sky_race_mirror_overcast(int mirror, uint8_t *pixels, int pitch, const int32_t box[4], int screen_width, const uint8_t fog[3], const uint8_t rain[256], uint32_t tick,
                                  const uint8_t *flash)
{
    static uint32_t *plane;
    static size_t size;
    if (sky.state <= 0 || box[2] <= box[0] || box[3] <= box[1]) return;
    /* the frame's own scale: a mirror's pixel is a screen's, so the clouds behind are as large as those ahead */
    const int width = screen_width > box[2] ? screen_width : box[2], height = box[3];
    const size_t n = (size_t)width * (size_t)height;
    if (n > size) {
        free(plane);
        plane = malloc(n * sizeof *plane);
        size = plane != NULL ? n : 0;
    }
    if (plane == NULL) return;
    /* a mirror draws before the first view ahead, when no lens is known yet: a lens of 0 has no direction for the middle column */
    const GenSkyShot shot = { sky.hour, width, height, (box[1] + box[3]) / 2, sky.yaw + (1 << 23), 0, 0, 0, sky.cover, covered_colour(fog, rain), gen_sky_drift(tick), port_weather(), &deck,
                              sky.focal > 0.0f ? sky.focal : (float)width * 0.714f, NULL, NULL, NULL, 0 };
    paint(&shot, plane, box[1], box[3]);
    bolt_over(&shot, plane, box[1], box[3]);
    bake(pixels, pitch, box, plane, width, (width - (box[2] - box[0])) / 2 - box[0], sky.mirror[mirror].marker, flash);
}

/* the average of the picture's lowest row that has land, as the hour shows it; NULL without one */
static const uint8_t *foot_colour(uint8_t rgb[3])
{
    const uint8_t *const texels = sky.art.payload;
    const int w = sky.art.width;
    drive_light_palette(sky.palette, sky.shown);
    for (int y = sky.art.height - 1; y >= 0; y--) {
        uint32_t sum[3] = { 0 }, n = 0;
        for (int x = 0; x < w; x++) {
            const int at = texels[(size_t)y * w + x];
            if (at == sky.marker) continue;
            for (int k = 0; k < 3; k++) sum[k] += sky.shown[3 * at + k];
            n++;
        }
        if (n == 0) continue;
        for (int k = 0; k < 3; k++) rgb[k] = (uint8_t)(sum[k] / n);
        return rgb;
    }
    return NULL;
}

void gen_sky_race_paint(int width, int height, int line, float focal, int32_t yaw, const int32_t body[2], const int32_t rear_body[2],
                        const int *tilt, int most, int foot)
{
    sky.painted = 0, sky.covered = 0;
    if (sky.state <= 0) return;
    if (width != sky.width || height != sky.height) {
        free(sky.plane);
        for (int m = 0; m < GEN_SKY_MIRRORS; m++) free(sky.mirror[m].plane);
        sky.plane = malloc((size_t)width * height * sizeof *sky.plane);
        for (int m = 0; m < GEN_SKY_MIRRORS; m++) sky.mirror[m].plane = malloc((size_t)width * height * sizeof *sky.mirror[m].plane);
        sky.width = width, sky.height = height;
        free(sky.tilt);
        sky.tilt = malloc((size_t)width * sizeof *sky.tilt);
    }
    if (sky.plane == NULL || sky.mirror[0].plane == NULL || sky.mirror[1].plane == NULL) return;
    sky.most = tilt != NULL && sky.tilt != NULL ? most : 0;
    if (sky.most > 0) memcpy(sky.tilt, tilt, (size_t)width * sizeof *tilt);
    sky.body_down = sky.most > 0 && body != NULL && body[0] >= 0 && body[0] < width ? sky.tilt[body[0]] : 0;
    sky.yaw = yaw, sky.line = line, sky.focal = focal, sky.rear = rear_body != NULL;
    if (sky.rear) sky.rear_body[0] = rear_body[0], sky.rear_body[1] = rear_body[1];
    sky.shot = (GenSkyShot){ sky.hour, width, height, line, yaw, body != NULL, body != NULL ? body[0] : 0, body != NULL ? body[1] : 0, sky.cover, NULL, 0, 0, NULL, focal, gen_sky_mood(look()), NULL, foot_colour(sky.foot_rgb), foot };
    paint_sky(0);
    sky.painted = 1;
    sky_under_frame(sky.palette);
}

void gen_sky_race_flare(uint8_t *pixels, int pitch, const int32_t box[4])
{
    if (sky.state <= 0 || !sky.painted || sky.covered || sky.hour == GEN_SKY_NIGHT || !port_sparks()) return;
    const int32_t in[4] = { box[0] < 0 ? 0 : box[0], box[1] < 0 ? 0 : box[1], box[2] > sky.width ? sky.width : box[2], box[3] > sky.height ? sky.height : box[3] };
    const int seen = sky.shot.body ? sun_flare_seen(pixels, pitch, in, sky.shot.body_x, sky.shot.body_y + sky.body_down, sky.height / 40, (uint8_t)sky.marker) : 0;
    const int shows = seen * sky.open / 100;   /* port (BYTES-815): what the car's roof, pillars, dash and mirror leave of it */
    /* a quarter of the way to what is seen each frame: a tree passing in front does not make it blink */
    sky.flare = sky.flare < 0 ? shows : sky.flare + (shows - sky.flare) / 4 + (shows > sky.flare) - (shows < sky.flare);
    if (sky.flare <= 0 || !sky.shot.body) return;
    uint8_t colour[3];
    gen_sky_sun_colour(sky.hour, colour);
    drive_light_palette(sky.palette, sky.shown);
    const SunFlareFrame frame = { pixels, pitch, sky.plane, sky.width, in, (uint8_t)sky.marker, sky.shown, palette_world_usable() };
    sun_flare_draw(&frame, sky.shot.body_x, sky.shot.body_y + sky.body_down, sky.height, colour, sky.flare);
}

int gen_sky_race_sun_rows(int *top, int *bottom)
{
    if (sky.state <= 0 || !sky.painted || sky.covered || sky.hour == GEN_SKY_NIGHT || !sky.shot.body || !port_sparks()) return 0;
    const int at = sky.shot.body_y + sky.body_down;
    *top = at - sky.height / 40, *bottom = at + sky.height / 40 + 1;
    return 1;
}

void gen_sky_race_sun_cover(const uint8_t *layer, int width, int height, uint8_t key)
{
    sky.open = layer == NULL || !sky.shot.body || width <= 0 || sky.width < width
                   ? 100
                   : sun_flare_open(layer, width, height, sky.width / width, sky.shot.body_x, sky.shot.body_y + sky.body_down, sky.height / 40, key);
}

/* a mirror's sky: the one behind, on the rows where the mirror shows and level with its picture's level row; `next` when it does not show */
static const PlatformOverlay *behind(int mirror, const uint8_t *pixels, int width, int height, const PlatformOverlay *next)
{
    static GenSkyUnder under[GEN_SKY_MIRRORS];
    static PlatformOverlay overlay[GEN_SKY_MIRRORS];
    GenSkyBox box;
    const int wide = sky.mirror[mirror].width, marker = sky.mirror[mirror].marker;
    if (wide <= 0 || marker < 0 || !gen_sky_find(pixels, width, height, (uint8_t)marker, &box)) return next;
    const int shown = box.right - box.left + 1;
    const float at = sky.mirror[mirror].at;
    const int line = at >= 0.0f ? (int)(at * (float)height) : box.top + (int)((int64_t)sky.mirror[mirror].row * shown / wide);
    const GenSkyShot shot = { sky.hour, width, height, line, sky.yaw + (1 << 23), sky.rear, sky.rear_body[0], sky.rear_body[1] + line - sky.line,
                              sky.cover, NULL, 0, 0, NULL, sky.focal, gen_sky_mood(look()), NULL, NULL, -1 };   /* no ground: a band above its picture otherwise */
    paint(&shot, sky.mirror[mirror].plane, box.top, box.bottom + 1);
    under[mirror] = (GenSkyUnder){ pixels, sky.mirror[mirror].plane, width, height, (uint8_t)marker, next, width / 2 + box.left + shown / 2 };
    overlay[mirror] = gen_sky_under(&under[mirror]);
    return &overlay[mirror];
}

const PlatformOverlay *gen_sky_race_overlay(const uint8_t *pixels, int width, int height, const PlatformOverlay *next)
{
    if (sky.covered) return next;   /* the covered sky is in the picture: a colour of the rain's must not pass for the marker */
    static GenSkyUnder under;
    static PlatformOverlay overlay;
    if (!sky.painted || width != sky.width || height != sky.height) return next;
    under = (GenSkyUnder){ pixels, sky.plane, width, height, (uint8_t)sky.marker,
                           behind(0, pixels, width, height, behind(1, pixels, width, height, next)), 0 };
    overlay = gen_sky_under(&under);
    return &overlay;
}
