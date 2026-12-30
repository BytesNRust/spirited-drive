/* The light made from a track's terrain (terrain_light.h) on made-up points: the flat open case, the 16 levels, the argument checks, determinism. No game or CD data. */
#include "game/race/terrain_light.h"
#include "game/race/psx_lgt.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { NODES = 40 };

/* a flat road along z, the terrain chains going out to each side on the same plane */
static void flat(LightPos *pts)
{
    for (int n = 0; n < NODES; n++) {
        LightPos *row = pts + n * TRACK_NODE_LIGHT_POINTS;
        row[0] = (LightPos){ 0, 0, (float)n * 6 };
        for (int k = 0; k < 5; k++) {
            row[1 + k] = (LightPos){ (float)(k + 1) * 8, 0, (float)n * 6 };
            row[6 + k] = (LightPos){ -(float)(k + 1) * 8, 0, (float)n * 6 };
        }
    }
}

/* a flat road along z between two tall leaning walls: the right one on +x, the left one on -x */
static void corridor(LightPos *pts)
{
    static const float X[5] = { 4, 8, 9, 10, 11 }, Y[5] = { 0, 0, 4, 8, 12 };
    flat(pts);
    for (int n = 0; n < NODES; n++)
        for (int k = 0; k < 5; k++) {
            pts[n * TRACK_NODE_LIGHT_POINTS + 1 + k] = (LightPos){ X[k], Y[k], (float)n * 6 };
            pts[n * TRACK_NODE_LIGHT_POINTS + 6 + k] = (LightPos){ -X[k], Y[k], (float)n * 6 };
        }
}

static void test_engine_2_lights_a_wall_by_the_sky_and_the_sun(void)
{
    static LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    static uint8_t data[NODES * TRACK_NODE_LIGHT_POINTS], skip[NODES];
    corridor(pts);
    memset(data, 40, sizeof data);
    memset(skip, 0, sizeof skip);
    skip[10] = 1;
    TerrainLightSun sun;
    terrain_light_sun_shadowed(LIGHT_SYNTH_DAY, &sun);   /* toward -x */
    CHECK(terrain_light_walls(pts, NODES, 0, &sun, skip, data) > 0);
    const uint8_t *const row = data + 20 * TRACK_NODE_LIGHT_POINTS;
    const int right = row[3], left = row[8];
    CHECK(right > left + 20);   /* the right wall faces the sun */
    CHECK(left >= terrain_light_level(0.3f));   /* and the shaded one is not black */
    CHECK(row[0] == 40 && row[1] == 40 && row[6] == 40);   /* the road is not a wall */
    CHECK(row[2] == 40 && row[7] == 40);   /* nor is the flat ground beside it */
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) CHECK(data[10 * TRACK_NODE_LIGHT_POINTS + p] == 40);   /* a skipped node (a tunnel's) */

    sun.azimuth = 0.0f;   /* toward +x: the sides change over */
    CHECK(terrain_light_walls(pts, NODES, 0, &sun, NULL, data) > 0);
    CHECK(row[8] == right && row[3] == left);

    CHECK(terrain_light_walls(NULL, NODES, 0, &sun, NULL, data) == 0);
    CHECK(terrain_light_walls(pts, NODES, 0, NULL, NULL, data) == 0);
    CHECK(terrain_light_walls(pts, 1, 0, &sun, NULL, data) == 0);
}

/* the road's points (0, 1, 6) never darken; the terrain's (2..5, 7..10) do */
static int road_point(int p) { return p == 0 || p == 1 || p == 6; }

/* The same light on every system: a wall due west of a point sits on the edge between two sky sectors, where atan2f's last bit differs between C libraries (Apple's puts it a bit under pi, in the
 * sector below). With a second wall in that sector below, two sectors are shaded, not one: the point is 0.25 x 14/16 of full and, smoothed 3:1 with its open neighbour along the chain
 * (0.25), 58 of 255; with one sector shaded it is 61. The expected value is fixed here, not computed with libm. */
static void test_a_wall_due_west_shades_the_same_sector_on_every_system(void)
{
    enum { N = 3, WATCHED = 2 };   /* the same cross-section at three nodes, so the night's smoothing changes nothing */
    LightPos pts[N * TRACK_NODE_LIGHT_POINTS];
    uint8_t data[N * TRACK_NODE_LIGHT_POINTS];
    for (int i = 0; i < N * TRACK_NODE_LIGHT_POINTS; i++) pts[i] = (LightPos){ 0, -1, 0 };   /* below: they raise no horizon */
    for (int n = 0; n < N; n++) {
        LightPos *row = pts + n * TRACK_NODE_LIGHT_POINTS;
        row[WATCHED] = (LightPos){ 0, 0, 0 };
        row[3] = (LightPos){ -10, 1000, 0 };      /* due west, on the sectors' edge: the first sector */
        row[4] = (LightPos){ -10, 1000, 0.5f };   /* just short of due west: the last sector */
    }
    CHECK(terrain_light_make_rows(pts, N, 0, LIGHT_SYNTH_NIGHT, data));
    CHECK_EQ_INT(data[TRACK_NODE_LIGHT_POINTS + WATCHED], 58);
}

static void test_quantised_to_sixteen_levels(void)
{
    CHECK_EQ_INT(terrain_light_level(1.0f), 255);
    CHECK_EQ_INT(terrain_light_level(0.0f), 0);
    CHECK_EQ_INT(terrain_light_level(2.0f), 255);    /* above full: full */
    CHECK_EQ_INT(terrain_light_level(-1.0f), 0);     /* below none: none */
    for (int i = 0; i <= 100; i++) CHECK_EQ_INT(terrain_light_level((float)i / 100.0f), (int)lroundf((float)i * 2.55f));
    CHECK_EQ_INT(terrain_light_level(0.5f), 128);
}

/* the road's points (0, 1, 6) are always full; the terrain's are Lambert shading (terrain_light.c's LAMBERT): flat ground at noon is full (the CD's flat ground is level 15), at dawn and dusk
 * .80 of full (level 12, 204), the CD's flat ground, not 1 */
static void test_a_flat_open_track_is_lit_as_the_cd_lights_flat_ground(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t data[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    memset(data, 7, sizeof data);
    for (int time = LIGHT_SYNTH_DAWN; time <= LIGHT_SYNTH_DUSK; time++) {
        CHECK(terrain_light_make_rows(pts, NODES, 0, time, data));
        const int expected = time == LIGHT_SYNTH_DAY ? 245 : 204;   /* flat ground by day is 0.96 */
        const int outer5[3] = { 173, 162, 142 }, outer10[3] = { 143, 166, 175 };   /* the outer points: their means */
        for (int n = 0; n < NODES; n++)
            for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++)
                CHECK_EQ_INT(data[n * TRACK_NODE_LIGHT_POINTS + p], road_point(p) ? 255 : p == 5 ? outer5[time] : p == 10 ? outer10[time] : expected);
    }
}

/* a face standing straight up beside the road (a cliff, a wall) has no upward normal: Lambert alone paints it black, over the picture it wears */
static void test_a_vertical_face_is_not_black_by_day(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t data[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    for (int n = 0; n < NODES; n++) {
        LightPos *row = pts + n * TRACK_NODE_LIGHT_POINTS;
        row[3].x = row[2].x, row[3].y = 8, row[4].x = row[2].x, row[4].y = 16;   /* a wall over point 2: 3 and 4 stand above it */
    }
    for (int time = LIGHT_SYNTH_DAWN; time <= LIGHT_SYNTH_DUSK; time++) {
        CHECK(terrain_light_make_rows(pts, NODES, 0, time, data));
        CHECK(data[TRACK_NODE_LIGHT_POINTS + 3] < 187);   /* the CD's fit alone */
        uint8_t plain[NODES * TRACK_NODE_LIGHT_POINTS];
        memcpy(plain, data, sizeof plain);
        CHECK(terrain_light_floor_standing(pts, NODES, 0, data) > 0);
        for (int n = 0; n < NODES; n++) {
            CHECK(data[n * TRACK_NODE_LIGHT_POINTS + 3] >= 187);   /* at least level 11 of 15 */
            for (int p = 7; p < TRACK_NODE_LIGHT_POINTS; p++)      /* the flat side keeps its light */
                CHECK_EQ_INT(data[n * TRACK_NODE_LIGHT_POINTS + p], plain[n * TRACK_NODE_LIGHT_POINTS + p]);
        }
    }
}

static void test_the_arguments_are_checked(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t data[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    CHECK(!terrain_light_make_rows(NULL, NODES, 0, LIGHT_SYNTH_DAY, data));
    CHECK(!terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAY, NULL));
    CHECK(!terrain_light_make_rows(pts, 1, 0, LIGHT_SYNTH_DAY, data));   /* a road of one node has no direction */
    CHECK(!terrain_light_make_rows(pts, NODES, 0, 99, data));          /* no such time of day */
}

static void test_the_same_points_give_the_same_bytes(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t a[NODES * TRACK_NODE_LIGHT_POINTS], b[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    CHECK(terrain_light_make_rows(pts, NODES, 1, LIGHT_SYNTH_DAY, a));
    CHECK(terrain_light_make_rows(pts, NODES, 1, LIGHT_SYNTH_DAY, b));
    CHECK(memcmp(a, b, sizeof a) == 0);
}

static void test_a_wall_darkens_the_terrain_under_it_not_the_road(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t open[NODES * TRACK_NODE_LIGHT_POINTS], walled[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAY, open));
    for (int n = 0; n < NODES; n++)
        for (int k = 3; k < 5; k++) pts[n * TRACK_NODE_LIGHT_POINTS + 6 + k].y = 30;   /* the far points of the left chain stand up: a cliff */
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAY, walled));
    for (int n = 0; n < NODES; n++) {
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++)
            if (road_point(p)) CHECK_EQ_INT(walled[n * TRACK_NODE_LIGHT_POINTS + p], 255);
        CHECK(walled[n * TRACK_NODE_LIGHT_POINTS + 8] < open[n * TRACK_NODE_LIGHT_POINTS + 8]);   /* under the cliff: a tilted ground */
    }
}

/* a circle of nodes: the track closes on itself, so the nodes either side of the closing node are neighbours in space */
static void circle(LightPos *pts)
{
    const float radius = 100.0f;
    for (int n = 0; n < NODES; n++) {
        const float a = 6.2831853f * (float)n / (float)NODES, c = cosf(a), s = sinf(a);
        LightPos *row = pts + n * TRACK_NODE_LIGHT_POINTS;
        row[0] = (LightPos){ radius * c, 0, radius * s };
        for (int k = 0; k < 5; k++) {
            row[1 + k] = (LightPos){ (radius + (float)(k + 1) * 8) * c, 0, (radius + (float)(k + 1) * 8) * s };
            row[6 + k] = (LightPos){ (radius - (float)(k + 1) * 8) * c, 0, (radius - (float)(k + 1) * 8) * s };
        }
    }
}

static void test_a_ring_sees_across_its_closing_node(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t open[NODES * TRACK_NODE_LIGHT_POINTS], ring[NODES * TRACK_NODE_LIGHT_POINTS];
    circle(pts);
    for (int n = NODES - 6; n < NODES; n++)
        for (int p = 8; p <= 10; p++) pts[n * TRACK_NODE_LIGHT_POINTS + p].y = 40;   /* a rise at the end, beside node 1 round the ring */
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAY, open));
    CHECK(terrain_light_make_rows(pts, NODES, 1, LIGHT_SYNTH_DAY, ring));
    CHECK(ring[0 * TRACK_NODE_LIGHT_POINTS + 8] < open[0 * TRACK_NODE_LIGHT_POINTS + 8]);   /* only the ring knows the rise is the node before the first */
    CHECK(ring[20 * TRACK_NODE_LIGHT_POINTS + 2] >= 204);                            /* the far side of the circle is flat */
}

/* the CD's sun is fixed along the track's x axis: at dawn it is at -x, at dusk at +x. A slope rising toward +x faces -x: dawn's light, brighter than dusk's there */
static void test_a_slope_facing_the_dawn_is_lighter_than_at_dusk(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t dawn[NODES * TRACK_NODE_LIGHT_POINTS], dusk[NODES * TRACK_NODE_LIGHT_POINTS], day[NODES * TRACK_NODE_LIGHT_POINTS], level[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAY, level));
    for (int n = 0; n < NODES; n++)
        for (int k = 0; k < 5; k++) pts[n * TRACK_NODE_LIGHT_POINTS + 1 + k].y = (float)(k + 1) * 8 * 0.5f;   /* the right side rises toward +x, 27 degrees */
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAWN, dawn));
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DUSK, dusk));
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAY, day));
    CHECK(dawn[20 * TRACK_NODE_LIGHT_POINTS + 4] > dusk[20 * TRACK_NODE_LIGHT_POINTS + 4]);
    CHECK(day[20 * TRACK_NODE_LIGHT_POINTS + 4] < level[20 * TRACK_NODE_LIGHT_POINTS + 4]);   /* a slope is darker than level ground at noon (the sun is overhead) */
    CHECK_EQ_INT(dusk[20 * TRACK_NODE_LIGHT_POINTS + 0], 255);                          /* the road is lit whatever the time */
}

static void test_each_time_has_a_sun(void)
{
    TerrainLightSun dawn, day, dusk;
    terrain_light_sun_default(LIGHT_SYNTH_DAWN, &dawn), terrain_light_sun_default(LIGHT_SYNTH_DAY, &day), terrain_light_sun_default(LIGHT_SYNTH_DUSK, &dusk);
    CHECK(day.elevation > dawn.elevation && day.elevation > dusk.elevation);   /* the day's sun is the highest */
    CHECK(dawn.elevation > 0.05f && dusk.elevation > 0.05f);                   /* none is under the horizon */
}

/* smoothing: 1-2-1 along the nodes and along each chain, the road's points left out */
static void test_smoothing_spreads_a_spike_and_keeps_the_road(void)
{
    float light[NODES * TRACK_NODE_LIGHT_POINTS];
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) light[i] = 1.0f;
    light[20 * TRACK_NODE_LIGHT_POINTS + 4] = 0.0f;   /* one dark terrain point in a lit field */
    terrain_light_smooth(light, NODES, 0);
    CHECK(fabsf(light[20 * TRACK_NODE_LIGHT_POINTS + 4] - 0.75f) < 1e-4f);   /* the spike is lifted (1-2-1 both ways: a quarter of the dark stays) ... */
    CHECK(light[19 * TRACK_NODE_LIGHT_POINTS + 4] < 1.0f && light[21 * TRACK_NODE_LIGHT_POINTS + 4] < 1.0f);   /* ... its neighbours along the road taken down */
    CHECK(light[20 * TRACK_NODE_LIGHT_POINTS + 3] < 1.0f && light[20 * TRACK_NODE_LIGHT_POINTS + 5] < 1.0f);   /* ... and along the chain */
    CHECK(light[20 * TRACK_NODE_LIGHT_POINTS + 9] == 1.0f && light[15 * TRACK_NODE_LIGHT_POINTS + 4] == 1.0f);  /* the far and the other side are as they were */
    for (int n = 0; n < NODES; n++)
        for (int p = 0; p < 7; p += (p == 0 ? 1 : p == 1 ? 5 : 1))
            if (p == 0 || p == 1 || p == 6) CHECK(light[n * TRACK_NODE_LIGHT_POINTS + p] == 1.0f);   /* the road never darkens */
    float sum = 0;
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) sum += light[i];
    CHECK(fabsf(sum - ((float)NODES * TRACK_NODE_LIGHT_POINTS - 1.0f)) < 1e-3f);   /* the dark is spread, not lost */
}

static void test_smoothing_wraps_a_ring(void)
{
    float open[NODES * TRACK_NODE_LIGHT_POINTS], ring[NODES * TRACK_NODE_LIGHT_POINTS];
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) open[i] = ring[i] = 1.0f;
    open[(NODES - 1) * TRACK_NODE_LIGHT_POINTS + 4] = ring[(NODES - 1) * TRACK_NODE_LIGHT_POINTS + 4] = 0.0f;
    terrain_light_smooth(open, NODES, 0);
    terrain_light_smooth(ring, NODES, 1);
    CHECK(open[0 * TRACK_NODE_LIGHT_POINTS + 4] == 1.0f);   /* the end of a stage does not meet its start */
    CHECK(ring[0 * TRACK_NODE_LIGHT_POINTS + 4] < 1.0f);    /* a ring does */
}

/* the night: moonlight on the terrain, the lamps' pools the light that does the work */
static void test_the_night_is_dark_on_the_terrain_and_lit_on_the_road(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t day[NODES * TRACK_NODE_LIGHT_POINTS], night[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAY, day));
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_NIGHT, night));
    for (int n = 0; n < NODES; n++)
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
            if (road_point(p)) CHECK_EQ_INT(night[n * TRACK_NODE_LIGHT_POINTS + p], 255);   /* the road is the pools' to darken, not the light's */
            else CHECK(night[n * TRACK_NODE_LIGHT_POINTS + p] > 0 && night[n * TRACK_NODE_LIGHT_POINTS + p] <= 90);   /* a dark night, not black */
        }
}

static void test_the_night_has_no_sun_to_cast_shadows(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t a[NODES * TRACK_NODE_LIGHT_POINTS], b[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    const TerrainLightSun east = { 0.0f, 0.3f, 1.0f, 0.0f }, west = { 3.14159265f, 0.3f, 1.0f, 0.0f };
    CHECK(terrain_light_make_rows_sun(pts, NODES, 0, LIGHT_SYNTH_NIGHT, &east, a));
    CHECK(terrain_light_make_rows_sun(pts, NODES, 0, LIGHT_SYNTH_NIGHT, &west, b));
    CHECK(memcmp(a, b, sizeof a) == 0);
}

/* the same flat track with the right chain's far end raised: (x, y) of point 5 on every node */
static void ridge(LightPos *pts, float x, float y)
{
    flat(pts);
    for (int n = 0; n < NODES; n++) pts[n * TRACK_NODE_LIGHT_POINTS + 5] = (LightPos){ x, y, (float)n * 6 };
}

static void test_the_sun_casts_a_shadow_from_a_ridge_toward_it(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t lit[NODES * TRACK_NODE_LIGHT_POINTS], shaded[NODES * TRACK_NODE_LIGHT_POINTS], other[NODES * TRACK_NODE_LIGHT_POINTS];
    ridge(pts, 60.0f, 30.0f);   /* a ridge toward +x, 27 degrees up from the road */
    TerrainLightSun sun;
    terrain_light_sun_shadowed(LIGHT_SYNTH_DAWN, &sun);
    sun.azimuth = 0.0f;   /* 15 degrees, toward the ridge (the dawn's own default azimuth is another: test_the_default_suns_stand_on_their_own_sides) */
    CHECK(sun.shadow < 1.0f && sun.reach > 80.0f);
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAWN, lit));
    CHECK(terrain_light_make_rows_sun(pts, NODES, 0, LIGHT_SYNTH_DAWN, &sun, shaded));
    for (int n = 5; n < NODES - 5; n++)
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
            if (p == 5) continue;
            CHECK(shaded[n * TRACK_NODE_LIGHT_POINTS + p] < lit[n * TRACK_NODE_LIGHT_POINTS + p]);   /* every point, the road's too */
        }
    CHECK_EQ_INT(shaded[20 * TRACK_NODE_LIGHT_POINTS + 0], terrain_light_level(sun.shadow));   /* the road in full shadow: the strength */
    sun.azimuth = 3.14159265f;   /* the sun on the other side: the ridge is behind it */
    CHECK(terrain_light_make_rows_sun(pts, NODES, 0, LIGHT_SYNTH_DAWN, &sun, other));
    CHECK(memcmp(other, lit, sizeof lit) == 0);
}

/* a light file without a `sun` line: the dawn's, the day's and the dusk's suns stand at their own places (the shadow's side), dawn and dusk on opposite sides, the day's between and high */
static void test_the_default_suns_stand_on_their_own_sides(void)
{
    TerrainLightSun dawn, day, dusk, night;
    terrain_light_sun_shadowed(LIGHT_SYNTH_DAWN, &dawn), terrain_light_sun_shadowed(LIGHT_SYNTH_DAY, &day), terrain_light_sun_shadowed(LIGHT_SYNTH_DUSK, &dusk);
    terrain_light_sun_shadowed(LIGHT_SYNTH_NIGHT, &night);
    const float pi = 3.14159265f;
    {   /* the numbers the Studio's panel says for "auto" (editor/light_track.c light_track_sun_auto, held against these by tests/test_editor_light_track.c): degrees, height, shadow strength in percent */
        static const double DEG = 180.0 / 3.14159265358979;
        const TerrainLightSun *const suns[4] = { &dawn, &day, &dusk, &night };
        static const double AZIMUTH[4] = { 90, 180, 270, 0 }, HEIGHT[4] = { 15, 50, 12, 12 }, SHADOW[4] = { 55, 55, 55, 100 };
        for (int k = 0; k < 4; ++k)
            CHECK(fabs(suns[k]->azimuth * DEG - AZIMUTH[k]) < 0.5 && fabs(suns[k]->elevation * DEG - HEIGHT[k]) < 0.5 && fabs(suns[k]->shadow * 100.0 - SHADOW[k]) < 0.5);
    }
    CHECK(fabsf(dawn.azimuth - 0.5f * pi) < 1e-4f && fabsf(dusk.azimuth - 1.5f * pi) < 1e-4f);   /* 90 and 270 degrees: opposite sides */
    CHECK(fabsf(fabsf(dawn.azimuth - dusk.azimuth) - pi) < 1e-4f);
    CHECK(fabsf(day.azimuth - pi) < 1e-4f && day.azimuth != dawn.azimuth && day.azimuth != dusk.azimuth);
    CHECK(day.elevation > dawn.elevation && day.elevation > dusk.elevation);
    TerrainLightSun plain;
    terrain_light_sun_default(LIGHT_SYNTH_DAWN, &plain);
    CHECK(plain.azimuth == 0.0f);   /* the fit's own sun (terrain_light_features, no shadow) is not moved */
}

static void test_a_sun_without_shadow_or_reach_changes_nothing(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t lit[NODES * TRACK_NODE_LIGHT_POINTS], same[NODES * TRACK_NODE_LIGHT_POINTS];
    ridge(pts, 60.0f, 30.0f);
    for (int time = LIGHT_SYNTH_DAWN; time <= LIGHT_SYNTH_DUSK; time++) {
        TerrainLightSun sun;
        terrain_light_sun_default(time, &sun);
        CHECK(sun.shadow == 1.0f && sun.reach == 0.0f);
        CHECK(terrain_light_make_rows(pts, NODES, 0, time, lit));
        sun.azimuth = 0.0f;
        CHECK(terrain_light_make_rows_sun(pts, NODES, 0, time, &sun, same));
        CHECK(memcmp(same, lit, sizeof lit) == 0);   /* the default sun: today's bytes */
        sun.shadow = 0.5f;   /* a strength but no reach */
        CHECK(terrain_light_make_rows_sun(pts, NODES, 0, time, &sun, same));
        CHECK(memcmp(same, lit, sizeof lit) == 0);
    }
}

static void test_the_shadow_reaches_further_than_the_sky(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t lit[NODES * TRACK_NODE_LIGHT_POINTS], far_[NODES * TRACK_NODE_LIGHT_POINTS], near_[NODES * TRACK_NODE_LIGHT_POINTS];
    ridge(pts, 300.0f, 150.0f);   /* 300 units out: past the sky's 80, inside the sun's reach */
    TerrainLightSun sun;
    terrain_light_sun_shadowed(LIGHT_SYNTH_DAWN, &sun);
    sun.azimuth = 0.0f;
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_DAWN, lit));
    CHECK(terrain_light_make_rows_sun(pts, NODES, 0, LIGHT_SYNTH_DAWN, &sun, far_));
    CHECK(far_[20 * TRACK_NODE_LIGHT_POINTS + 0] < lit[20 * TRACK_NODE_LIGHT_POINTS + 0]);
    sun.reach = 250.0f;
    CHECK(terrain_light_make_rows_sun(pts, NODES, 0, LIGHT_SYNTH_DAWN, &sun, near_));
    CHECK(memcmp(near_, lit, sizeof lit) == 0);   /* a ridge past the reach shades nothing */
}

static void test_the_nights_sun_is_the_moon_and_casts_no_shadow(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t lit[NODES * TRACK_NODE_LIGHT_POINTS], same[NODES * TRACK_NODE_LIGHT_POINTS];
    ridge(pts, 60.0f, 30.0f);
    TerrainLightSun sun;
    terrain_light_sun_shadowed(LIGHT_SYNTH_NIGHT, &sun);
    CHECK(sun.shadow == 1.0f);
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_NIGHT, lit));
    sun.shadow = 0.3f, sun.reach = 400.0f;   /* even a shadow asked for at night is not cast */
    CHECK(terrain_light_make_rows_sun(pts, NODES, 0, LIGHT_SYNTH_NIGHT, &sun, same));
    CHECK(memcmp(same, lit, sizeof lit) == 0);
}

static void test_a_lamp_pools_light_on_the_terrain_near_it(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t dark[NODES * TRACK_NODE_LIGHT_POINTS], lit[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_NIGHT, dark));
    memcpy(lit, dark, sizeof lit);
    const uint32_t lamps[] = { 20 };
    terrain_light_add_lamps(lit, NODES, 0, lamps, 1);
    CHECK(lit[20 * TRACK_NODE_LIGHT_POINTS + 3] > dark[20 * TRACK_NODE_LIGHT_POINTS + 3] + 50);   /* under the lamp: well lit */
    CHECK(lit[22 * TRACK_NODE_LIGHT_POINTS + 3] > dark[22 * TRACK_NODE_LIGHT_POINTS + 3]);        /* two nodes off: still lifted */
    CHECK(lit[22 * TRACK_NODE_LIGHT_POINTS + 3] < lit[20 * TRACK_NODE_LIGHT_POINTS + 3]);         /* ... less */
    CHECK_EQ_INT(lit[34 * TRACK_NODE_LIGHT_POINTS + 3], dark[34 * TRACK_NODE_LIGHT_POINTS + 3]);  /* far off: as it was */
    CHECK_EQ_INT(lit[20 * TRACK_NODE_LIGHT_POINTS + 0], 255);                              /* the road is as it was */
}

static void test_a_lamp_beside_the_closing_node_lights_across_it_on_a_ring(void)
{
    LightPos pts[NODES * TRACK_NODE_LIGHT_POINTS];
    uint8_t ring[NODES * TRACK_NODE_LIGHT_POINTS], open[NODES * TRACK_NODE_LIGHT_POINTS], base[NODES * TRACK_NODE_LIGHT_POINTS];
    flat(pts);
    CHECK(terrain_light_make_rows(pts, NODES, 0, LIGHT_SYNTH_NIGHT, base));
    memcpy(ring, base, sizeof ring), memcpy(open, base, sizeof open);
    const uint32_t lamps[] = { NODES - 1 };
    terrain_light_add_lamps(ring, NODES, 1, lamps, 1);
    terrain_light_add_lamps(open, NODES, 0, lamps, 1);
    CHECK(ring[1 * TRACK_NODE_LIGHT_POINTS + 3] > base[1 * TRACK_NODE_LIGHT_POINTS + 3]);
    CHECK_EQ_INT(open[1 * TRACK_NODE_LIGHT_POINTS + 3], base[1 * TRACK_NODE_LIGHT_POINTS + 3]);
    const uint32_t beyond[] = { 5000 };   /* a placement past the nodes wraps on a ring and is dropped on a stage */
    memcpy(open, base, sizeof open);
    terrain_light_add_lamps(open, NODES, 0, beyond, 1);
    CHECK(memcmp(open, base, sizeof open) == 0);
}

/* lamp_pool_tint: the class of a node is how strong its lamp's pool is, 4 under the lamp down to 0 beyond the reach, the strongest of two lamps, ring and stage as the pools' */
static void test_lamp_classes_follow_the_pool(void)
{
    uint8_t c[NODES];
    const uint32_t lamps[] = { 20, 24 };
    terrain_light_lamp_classes(c, NODES, 0, lamps, 2);
    CHECK_EQ_INT(c[20], 4);
    CHECK(c[23] >= c[21] || c[22] >= c[21]);          /* between two lamps the nearer one's class */
    CHECK(c[17] < c[20] && c[17] > 0);                /* fading off */
    CHECK_EQ_INT(c[5], 0);                            /* far off: none */
    const uint32_t edge[] = { NODES - 1 };
    terrain_light_lamp_classes(c, NODES, 1, edge, 1);
    CHECK(c[1] > 0);                                  /* a ring wraps */
    terrain_light_lamp_classes(c, NODES, 0, edge, 1);
    CHECK_EQ_INT(c[1], 0);                            /* a stage does not */
    TrackNodeLight light = { 0 };
    light.nodes = NODES;
    light.pool_class = c;
    c[7] = 3;
    CHECK_EQ_INT(track_node_light_tunnel_class(&light, 7), 4);   /* a pool: class + 1 */
    CHECK_EQ_INT(track_node_light_tunnel_class(&light, 8), 0);
    light.pool_class = NULL;
}

/* the override file: `node_from node_to point_from point_to value` lines, # comments, applied last */
static void test_the_override_text_is_read(void)
{
    TerrainLightRule rules[8];
    const char *text = "# a shaded cutting\n"
                       "100 120 2 5 40   # the right side\n"
                       "\n"
                       "  7 7 0 10 255\r\n"
                       "bad line\n"
                       "5 4 0 0 10\n"        /* from after to: dropped */
                       "1 2 3 11 10\n"       /* a point past 10: dropped */
                       "1 2 3 4 300\n"       /* a value past 255: dropped */
                       "-1 2 3 4 10\n";      /* a negative node: dropped */
    CHECK_EQ_INT(terrain_light_rules_parse(text, strlen(text), rules, 8), 2);
    CHECK_EQ_INT(rules[0].node_from, 100); CHECK_EQ_INT(rules[0].node_to, 120);
    CHECK_EQ_INT(rules[0].point_from, 2); CHECK_EQ_INT(rules[0].point_to, 5); CHECK_EQ_INT(rules[0].value, 40);
    CHECK_EQ_INT(rules[1].node_from, 7); CHECK_EQ_INT(rules[1].value, 255);
    CHECK_EQ_INT(terrain_light_rules_parse(text, strlen(text), rules, 1), 1);   /* the room given is not passed */
    CHECK_EQ_INT(terrain_light_rules_parse("", 0, rules, 8), 0);
    CHECK_EQ_INT(terrain_light_rules_parse(NULL, 0, rules, 8), 0);
}

static void test_the_rules_set_their_points_in_the_levels(void)
{
    uint8_t data[NODES * TRACK_NODE_LIGHT_POINTS];
    memset(data, 255, sizeof data);
    const TerrainLightRule rules[] = { { 10, 12, 2, 4, 100 }, { NODES + 5, NODES + 6, 0, 0, 0 } };
    terrain_light_apply_rules(data, NODES, rules, 2);
    for (int n = 0; n < NODES; n++)
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
            const int inside = n >= 10 && n <= 12 && p >= 2 && p <= 4;
            if (inside) CHECK_EQ_INT(data[n * TRACK_NODE_LIGHT_POINTS + p], terrain_light_level(100.0f / 255.0f));
            else CHECK_EQ_INT(data[n * TRACK_NODE_LIGHT_POINTS + p], 255);
        }
}

enum { FOREST_NODES = 100 };

static void test_a_forest_alternates_two_dark_tones_and_lets_the_open_road_be(void)
{
    uint8_t data[FOREST_NODES * TRACK_NODE_LIGHT_POINTS];
    memset(data, 255, sizeof data);
    terrain_light_forest(data, FOREST_NODES, 20, 60, 8);
    const int hi = data[(20 + 12) * TRACK_NODE_LIGHT_POINTS + 0], lo = data[(20 + 4) * TRACK_NODE_LIGHT_POINTS + 0];   /* past the ramp: the bands' own tones */
    CHECK(hi < 255 && lo < hi && lo > 0);                                                              /* dark, and darker */
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {                                                       /* the road's points too: the whole row */
        CHECK_EQ_INT(data[(20 + 12) * TRACK_NODE_LIGHT_POINTS + p], hi);
        CHECK_EQ_INT(data[(20 + 4) * TRACK_NODE_LIGHT_POINTS + p], lo);
        CHECK_EQ_INT(data[(20 + 20) * TRACK_NODE_LIGHT_POINTS + p], lo);                                       /* the alternation goes on, two bands a period */
        CHECK_EQ_INT(data[19 * TRACK_NODE_LIGHT_POINTS + p], 255);                                             /* outside the range: untouched */
        CHECK_EQ_INT(data[61 * TRACK_NODE_LIGHT_POINTS + p], 255);
    }
    CHECK(data[20 * TRACK_NODE_LIGHT_POINTS] > lo);   /* the entry is eased, not a step */
    terrain_light_forest(NULL, FOREST_NODES, 20, 60, 8);                                                          /* the arguments are checked */
    terrain_light_forest(data, FOREST_NODES, 60, 20, 8);
    terrain_light_forest(data, FOREST_NODES, 20, FOREST_NODES + 40, 0);
}

static void test_a_forest_darkens_what_is_already_dark_less_than_a_proportion(void)
{
    uint8_t data[FOREST_NODES * TRACK_NODE_LIGHT_POINTS];
    memset(data, 0, sizeof data);
    data[30 * TRACK_NODE_LIGHT_POINTS + 3] = 100;
    terrain_light_forest(data, FOREST_NODES, 20, 60, 8);
    CHECK(data[30 * TRACK_NODE_LIGHT_POINTS + 3] < 100);   /* a multiple: what the made light shaded stays shaded more */
    CHECK_EQ_INT(data[30 * TRACK_NODE_LIGHT_POINTS + 4], 0);
}

static void test_the_forest_is_vertigo_ridges_only(void)
{
    uint32_t from = 0, to = 0;
    CHECK(terrain_light_forest_range("TR3", &from, &to));
    CHECK(from < to && to < 1024);
    CHECK(terrain_light_forest_range("tr3", &from, &to));
    CHECK(!terrain_light_forest_range("TR1", &from, &to));
    CHECK(!terrain_light_forest_range(NULL, &from, &to));
}

static void test_the_forest_goes_over_a_loaded_light_in_its_own_node_order(void)
{
    uint32_t from = 0, to = 0;
    CHECK(terrain_light_forest_range("TR3", &from, &to));
    TrackNodeLight cd = { 0 };   /* stands in for a CD's: 1024 nodes of rows, all full */
    cd.nodes = 1024;
    cd.data = malloc((size_t)cd.nodes * TRACK_NODE_LIGHT_POINTS);
    CHECK(cd.data != NULL);
    memset(cd.data, 255, (size_t)cd.nodes * TRACK_NODE_LIGHT_POINTS);
    CHECK(!terrain_light_forest_apply(&cd, "TR1"));
    CHECK_EQ_INT(cd.data[(from + 4) * TRACK_NODE_LIGHT_POINTS], 255);   /* another track: untouched */
    CHECK(terrain_light_forest_apply(&cd, "TR3"));
    CHECK(cd.data[(from + 4) * TRACK_NODE_LIGHT_POINTS] < cd.data[(from + 12) * TRACK_NODE_LIGHT_POINTS]);   /* the darker band, then the dark one */
    CHECK(cd.data[(from + 12) * TRACK_NODE_LIGHT_POINTS] < 255);
    CHECK_EQ_INT(cd.data[(from - 1) * TRACK_NODE_LIGHT_POINTS], 255);
    CHECK_EQ_INT(cd.data[(to + 1) * TRACK_NODE_LIGHT_POINTS], 255);
    cd.nodes = 500;   /* a light that does not reach the forest: nothing */
    CHECK(!terrain_light_forest_apply(&cd, "TR3"));
    CHECK(!terrain_light_forest_apply(NULL, "TR3"));
    free(cd.data);
}

static void test_the_forest_road_range_is_vertigo_ridges_only(void)
{
    uint32_t from = 0, to = 0;
    CHECK(terrain_light_forest_road_range("TR3", &from, &to));
    CHECK(from == 852 && to == 943);   /* the forest band, and the rows' tunnel run (860..943) it lies in */
    CHECK(!terrain_light_forest_road_range("TR1", &from, &to) && !terrain_light_forest_road_range(NULL, &from, &to));
}

static void test_pools_go_over_a_light_the_cd_gave(void)
{
    /* a CD night as the file holds it: 8 header bytes (the node count first), every point at 40 */
    uint8_t file[8 + NODES * TRACK_NODE_LIGHT_POINTS];
    memset(file, 40, sizeof file);
    memset(file, 0, 8);
    file[0] = (uint8_t)NODES;
    TrackNodeLight cd = { 0 };
    CHECK(psx_lgt_parse(file, sizeof file, NODES, &cd));
    const uint32_t lamps[] = { 20 };
    CHECK_EQ_INT(terrain_light_add_pools(&cd, 0, lamps, 1, 1, 1, 1), 1);
    CHECK(cd.data[20 * TRACK_NODE_LIGHT_POINTS + 3] > 40 + 50);                 /* the ground under the lamp is lit */
    CHECK(cd.data[22 * TRACK_NODE_LIGHT_POINTS + 3] > 40);                      /* and fades with the distance */
    CHECK(cd.data[22 * TRACK_NODE_LIGHT_POINTS + 3] < cd.data[20 * TRACK_NODE_LIGHT_POINTS + 3]);
    CHECK_EQ_INT(cd.data[34 * TRACK_NODE_LIGHT_POINTS + 3], 40);                /* far off: the CD's own */
    CHECK_EQ_INT(cd.data[20 * TRACK_NODE_LIGHT_POINTS + 0], 40);                /* the road's rows are left to the pool's tint */
    CHECK(cd.pool_class != NULL && cd.pool_class[20] == 4 && cd.pool_class[34] == 0);
    const uint8_t after = cd.data[20 * TRACK_NODE_LIGHT_POINTS + 3];
    CHECK_EQ_INT(terrain_light_add_pools(&cd, 0, lamps, 1, 1, 1, 1), 0);           /* once: a second call adds nothing */
    CHECK_EQ_INT(cd.data[20 * TRACK_NODE_LIGHT_POINTS + 3], after);
    TrackNodeLight none = { 0 };
    CHECK_EQ_INT(terrain_light_add_pools(&none, 0, lamps, 1, 1, 1, 1), 0);         /* no light, no pools */
    track_node_light_free(&cd);
    CHECK_EQ_INT(cd.pooled, 0);
}

static void test_car_shade_follows_the_pool(void)
{
    uint8_t file[8 + NODES * TRACK_NODE_LIGHT_POINTS];
    memset(file, 40, sizeof file);
    memset(file, 0, 8);
    file[0] = (uint8_t)NODES;
    TrackNodeLight cd = { 0 };
    CHECK(psx_lgt_parse(file, sizeof file, NODES, &cd));
    float dark[3] = { 0.2f, 0.2f, 0.2f }, out[3];
    memcpy(out, dark, sizeof out);
    CHECK_EQ_INT(track_node_light_car_pool(&cd, 20, out), 0);   /* no pools yet: nothing changes */
    const uint32_t lamps[] = { 20 };
    CHECK_EQ_INT(terrain_light_add_pools(&cd, 0, lamps, 1, 1, 0, 1), 1);
    CHECK(cd.pool_class == NULL && cd.car_pool != NULL);   /* the road's tint was not asked for */
    memcpy(out, dark, sizeof out);
    CHECK_EQ_INT(track_node_light_car_pool(&cd, 20, out), 1);
    CHECK(out[0] > 0.5f && out[1] > 0.47f && out[2] > 0.35f);    /* under the lamp the car is lit by it */
    CHECK(out[0] > out[2]);                                       /* and warm */
    float near[3] = { 0.2f, 0.2f, 0.2f };
    CHECK_EQ_INT(track_node_light_car_pool(&cd, 24, near), 1);
    CHECK(near[0] > 0.2f && near[0] < out[0]);                    /* it fades with the distance */
    float far[3] = { 0.2f, 0.2f, 0.2f };
    CHECK_EQ_INT(track_node_light_car_pool(&cd, 34, far), 0);
    CHECK(far[0] == 0.2f);
    float bright[3] = { 1.9f, 2.5f, 1.0f };
    CHECK_EQ_INT(track_node_light_car_pool(&cd, 20, bright), 1);
    CHECK(bright[0] >= 1.9f && bright[0] <= 2.0f && bright[1] == 2.5f && bright[2] > 1.0f);   /* never darkened, at most 2 */
    track_node_light_free(&cd);
    CHECK(cd.car_pool == NULL);
}

static void test_pools_on_a_reversed_track_sit_where_the_lamps_are_now(void)
{
    uint8_t file[8 + NODES * TRACK_NODE_LIGHT_POINTS];
    memset(file, 40, sizeof file);
    memset(file, 0, 8);
    file[0] = (uint8_t)NODES;
    TrackNodeLight cd = { 0 };
    CHECK(psx_lgt_parse(file, sizeof file, NODES, &cd));
    track_node_light_set_reversed(&cd, 1);   /* the file's node j is now node NODES - j */
    const uint32_t lamps[] = { NODES - 10 };   /* a lamp at the new node NODES - 10 stands at the file's node 10 */
    CHECK_EQ_INT(terrain_light_add_pools(&cd, 0, lamps, 1, 1, 1, 1), 1);
    CHECK(cd.data[10 * TRACK_NODE_LIGHT_POINTS + 3] > 40 + 50);         /* the rows are the file's */
    CHECK_EQ_INT(cd.data[(NODES - 10) * TRACK_NODE_LIGHT_POINTS + 3], 40);
    CHECK(cd.pool_class[NODES - 10] == 4 && cd.pool_class[10] == 0);   /* the classes are asked by the new node */
    CHECK(cd.car_pool[NODES - 10] == 4);
    track_node_light_free(&cd);
}

/* a lamp's strip stands at the mean place of its points: the road's centre for point 0, the left chain's points on the left; no strip, the centre */
static void test_a_strip_centre_is_the_mean_of_its_points(void)
{
    LightPos pts[TRACK_NODE_LIGHT_POINTS];
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) pts[p] = (LightPos){ p == 0 ? 0.0f : p <= 5 ? (float)p * 2.0f : -(float)(p - 5) * 2.0f, 0.0f, 100.0f };
    float x = 99.0f, z = 99.0f;
    terrain_light_strip_centre(pts, 0, &x, &z);
    CHECK(x == 0.0f && z == 100.0f);   /* no strip: the centre */
    terrain_light_strip_centre(pts, 1u << 3, &x, &z);
    CHECK(x == 6.0f && z == 100.0f);
    terrain_light_strip_centre(pts, 0x03e, &x, &z);   /* right: points 1..5, x 2 4 6 8 10 */
    CHECK(x == 6.0f);
    terrain_light_strip_centre(pts, 0x7c0, &x, &z);   /* left: points 6..10 */
    CHECK(x == -6.0f);
    terrain_light_strip_centre(pts, 0x043, &x, &z);   /* road: p0 p1 p6 = 0, 2, -2 */
    CHECK(x == 0.0f);
}

int main(void)
{
    test_a_strip_centre_is_the_mean_of_its_points();
    test_car_shade_follows_the_pool();
    test_pools_on_a_reversed_track_sit_where_the_lamps_are_now();
    test_pools_go_over_a_light_the_cd_gave();
    test_lamp_classes_follow_the_pool();
    test_the_forest_goes_over_a_loaded_light_in_its_own_node_order();
    test_a_forest_alternates_two_dark_tones_and_lets_the_open_road_be();
    test_a_forest_darkens_what_is_already_dark_less_than_a_proportion();
    test_the_forest_is_vertigo_ridges_only();
    test_the_forest_road_range_is_vertigo_ridges_only();
    test_the_override_text_is_read();
    test_the_rules_set_their_points_in_the_levels();
    test_the_night_is_dark_on_the_terrain_and_lit_on_the_road();
    test_the_night_has_no_sun_to_cast_shadows();
    test_the_sun_casts_a_shadow_from_a_ridge_toward_it();
    test_the_default_suns_stand_on_their_own_sides();
    test_a_sun_without_shadow_or_reach_changes_nothing();
    test_the_shadow_reaches_further_than_the_sky();
    test_the_nights_sun_is_the_moon_and_casts_no_shadow();
    test_a_lamp_pools_light_on_the_terrain_near_it();
    test_a_lamp_beside_the_closing_node_lights_across_it_on_a_ring();
    test_smoothing_spreads_a_spike_and_keeps_the_road();
    test_smoothing_wraps_a_ring();
    test_a_slope_facing_the_dawn_is_lighter_than_at_dusk();
    test_each_time_has_a_sun();
    test_a_wall_darkens_the_terrain_under_it_not_the_road();
    test_a_ring_sees_across_its_closing_node();
    test_a_wall_due_west_shades_the_same_sector_on_every_system();
    test_quantised_to_sixteen_levels();
    test_a_flat_open_track_is_lit_as_the_cd_lights_flat_ground();
    test_a_vertical_face_is_not_black_by_day();
    test_engine_2_lights_a_wall_by_the_sky_and_the_sun();
    test_the_arguments_are_checked();
    test_the_same_points_give_the_same_bytes();
    return TEST_REPORT();
}
