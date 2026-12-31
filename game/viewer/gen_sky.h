/* port (generated sky): Restomod's sky for the CD's tracks, painted by the game and not by a picture: a gradient by the hour, clouds of the hour's own, the
 * sun or the moon with a soft edge. The clear sky is flat colours of the VGA's 6 bits with a dot pattern between them. Pure: colours and coverage, no screen. */
#ifndef GAME_VIEWER_GEN_SKY_H
#define GAME_VIEWER_GEN_SKY_H

#include <stddef.h>
#include <stdint.h>

#include "platform/overlay.h"

typedef enum { GEN_SKY_DAWN, GEN_SKY_DAY, GEN_SKY_DUSK, GEN_SKY_NIGHT, GEN_SKY_HOURS } GenSkyHour;

enum { GEN_SKY_CLOUD_SIDE = 512 };

/* the sky's colour `t` of the way up, 0 at the horizon and 1 at the top */
void gen_sky_colour(GenSkyHour hour, float t, uint8_t rgb[3]);
void gen_sky_cloud_colour(GenSkyHour hour, uint8_t rgb[3]);
/* the sun's (at night, the moon's) and the ground's under the horizon */
void gen_sky_sun_colour(GenSkyHour hour, uint8_t rgb[3]);
void gen_sky_ground_colour(GenSkyHour hour, uint8_t rgb[3]);
/* the hour's cloud cover (GEN_SKY_CLOUD_SIDE squared, it tiles): 0 clear sky, 255 cloud */
void gen_sky_clouds(GenSkyHour hour, uint8_t *cover);
/* the covered sky's cloud layer: noise that tiles, and the figures its painting is centred on */
typedef struct {
    uint8_t v[GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE];
    float mean;    /* the layer's own mean tone */
    float level;   /* the mean of the hour's cover: the light the covered sky keeps */
} GenSkyDeck;
void gen_sky_deck(GenSkyDeck *deck, const uint8_t *cover);

/* the fog's sky: 0 today's grey (darker overhead), 1 the weather's colour flat, lighter, as the original's */
#define GEN_SKY_FOG_LIGHT 1

/* `ref`'s hue at the brightness of `today`, into `out`; `today` itself when `ref` is black */
void gen_sky_hue(const uint8_t today[3], const uint8_t ref[3], uint8_t out[3]);
/* the rain's covered sky at dawn and dusk: gen_sky_hue at a third of its saturation, then weighed so that the hour's light shows it as a warm grey,
 * dusk a little cooler than dawn */
void gen_sky_warm_grey(GenSkyHour hour, const uint8_t today[3], const uint8_t ref[3], uint8_t out[3]);
/* how much of the pixel at (dx, dy) from its middle a disc of radius r covers: 0..255 */
int gen_sky_disc(int dx, int dy, int r);

/* where a column of the sky looks over the ground */
typedef struct {
    float ca, sa;
} GenSkyColumn;

/* a frame's sky */
/* a track's own sky (gen_sky_mood.c): an hour's colours in place of the hour's own */
typedef struct {
    uint8_t sky[2][3];             /* at the horizon and at the top */
    uint8_t cloud[2][3];           /* the thin and the thick */
    float gain, add, stars;        /* of the hour's cloud cover, times `gain` plus `add`; the share of its stars */
} GenSkyHourMood;
typedef struct {
    float low;                     /* long banks in the sky's lowest quarter, 0 none */
    int noon_city;                 /* at noon: an overcast near white, broad banks under the hour's clouds (City) */
    const GenSkyHourMood *hour[GEN_SKY_HOURS];   /* NULL: the hour's own */
    float haze;                    /* mist from the hills' foot up, in the sky's low colour: how far the foot leans to it, 0 none */
} GenSkyMood;
/* the named original track's mood, NULL: the hour's sky */
const GenSkyMood *gen_sky_mood(const char *track);

typedef struct {
    GenSkyHour hour;
    int width, height;
    int line;                      /* the horizon's row */
    int32_t yaw;                   /* the view's: 1 << 24 a turn */
    int body, body_x, body_y;      /* the sun or moon is in the frame, and where */
    const uint8_t *cover;          /* gen_sky_clouds' */
    const uint8_t *overcast;       /* rain and snow: the covered sky of this colour (the horizon's); NULL: the hour's clear one */
    float drift;                   /* how far the overcast's clouds have moved, in cover texels */
    int weather;                   /* covered: race/weather.h's */
    const GenSkyDeck *deck;        /* covered: gen_sky_deck's */
    float focal;                   /* the camera lens's, in pixels */
    const GenSkyMood *mood;        /* the track's (gen_sky_mood), NULL: the hour's sky */
    const GenSkyColumn *columns;   /* gen_sky_columns', `width` of them; NULL: each row works out its own */
    const uint8_t *edge;           /* clear sky: the colour of the picture's foot, which the ground fades from; NULL: the hour's flat one */
    int foot;                      /* rows under the horizon where the picture ends; -1: no ground (a mirror's) */
} GenSkyShot;

/* the columns' directions of a shot, once a frame for all its rows */
void gen_sky_columns(const GenSkyShot *shot, GenSkyColumn *out);

/* the drift at the race's tick */
float gen_sky_drift(uint32_t tick);
/* the row the sun or moon stands on: its way's (gen_sky_sun_way) height over the horizon through the lens, the same wherever the view is turned, as the
 * clouds' rows are */
int gen_sky_body_row(int line, float focal, const int32_t way[3]);

/* the light on the world under the hour's sky, into `tint` (1, 1, 1 the CD's day); 0 and nothing written at noon and at night, the track's own */
int gen_sky_tint(GenSkyHour hour, float tint[3]);

/* rows [first, last) of `out` (width words a row, XRGB); the same words however the rows are split */
void gen_sky_paint(const GenSkyShot *shot, uint32_t *out, int first, int last);

/* the storm's lightning, far away: a bolt from the clouds to the horizon and its glow on them. `strike` (the strike's tick) is its shape and distance (the thunder's delay), `age` the
 * ticks since this flash began, `level` the flash's 0..15, `azimuth` its place on the compass in radians */
typedef struct {
    uint32_t strike;
    int age, level;
    float azimuth;
} GenSkyBolt;
/* the flash (0..15) as the generated sky takes it, weaker than the world's */
int gen_sky_flash_level(int level);
/* where a strike seen from `shot` falls: three in four within the view ahead */
float gen_sky_bolt_azimuth(const GenSkyShot *shot, uint32_t strike);
/* over the covered sky already painted in `plane`, rows [first, last), in the sky's blocks */
void gen_sky_bolt(const GenSkyShot *shot, const GenSkyBolt *bolt, uint32_t *plane, int first, int last);

/* the way to the sun (or moon) from the eye, 1 << 20 long: `azimuth` 0 toward +x and a quarter turn toward +z, `elevation` up, radians */
void gen_sky_sun_way(float azimuth, float elevation, int32_t way[3]);

/* the land's edge cleaned of the sky the picture's soft edge left in it, before the cut: in each column, a land texel one or two under the sky whose colour is
 * more than a quarter of the way from the hill's (three under the sky) to the sky's (the texel over the edge) takes the hill's index. A column whose land is
 * thinner than that stays, and the outline does not move */
void gen_sky_clean_edge(uint8_t *art, const uint8_t *land, int width, int height, const uint8_t palette[768]);

/* the sky's share of each land texel just under it, into `cover` (width x height): 60, 35 and 15 percent of 255 in the first three rows of a column's land, 0
 * elsewhere and where the land is thinner than three rows */
void gen_sky_edge_cover(const uint8_t *land, int width, int height, uint8_t *cover);

/* `art` (n texels) with the sky cut out into `out`: where `land` is 0 the marker, the highest palette index up to `ceiling` no land texel has, which is
 * returned; -1 and nothing written when the land uses them all */
int gen_sky_cut(const uint8_t *art, const uint8_t *land, size_t n, uint8_t *out, int ceiling);
/* marks a row more under the picture's `height` rows (`texels` has the room), since the fill under the picture is its last pixel, and the
 * single-colour rows at its foot, unless they reach above its `level` row (they are land then, Lost Vegas' black city): the ground fades
 * from the last row with texture */
void gen_sky_foot_row(uint8_t *texels, size_t width, size_t height, size_t level, int marker);

/* A sea horizon (the coast's): rows [top, sea) of the picture's `texels` (where the drawing hazes over between the horizon and its water) take the
 * far water just below them, with no row showing twice; then the rows from `top` lean `strength` of the way to `low`, fading to none GEN_SKY_SEA_FADE rows down, dithered
 * into the `usable` colours of `palette`. */
enum { GEN_SKY_SEA_FADE = 16 };
void gen_sky_sea(uint8_t *texels, int width, int height, int top, int sea, const uint8_t palette[768], const uint8_t usable[256],
                 const uint8_t low[3], float strength);
/* Mist over the hills' foot: the picture's land leans `strength` of the way to `low` from the `level` row (0: the last one) up to half way to
 * the highest land and down, less and less above that, dithered into the `usable` colours of `palette`; `marker` (the sky) stays */
void gen_sky_haze(uint8_t *texels, int width, int height, int level, const uint8_t palette[768], const uint8_t usable[256], int marker,
                  const uint8_t low[3], float strength);

/* the sky under the frame: where `pixels` (rows `width` apart) holds `marker`, the picture takes `sky`'s colour; `next` (NULL: none) is laid over that */
typedef struct {
    const uint8_t *pixels;
    const uint32_t *sky;
    int width, height;
    uint8_t marker;
    const PlatformOverlay *next;
    int flip;                  /* 0: straight; else a mirror's: column x takes the sky's column flip - x, kept inside the picture */
} GenSkyUnder;

/* columns [left, right] and rows [top, bottom] */
typedef struct {
    int left, right, top, bottom;
} GenSkyBox;

/* the box round the runs of 16 or more `marker` pixels, 0 without one */
int gen_sky_find(const uint8_t *pixels, int width, int height, uint8_t marker, GenSkyBox *box);

/* the frame's overlay that does it; `under` is read at each present and must live until then */
PlatformOverlay gen_sky_under(const GenSkyUnder *under);

#endif
