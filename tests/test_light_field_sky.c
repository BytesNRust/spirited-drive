/* The new light's sky layer (light_field_sky.h) on made-up rows: flat rows of 200, a tunnel on nodes 3..8 with a gradient of two nodes at each mouth. No game or CD data. */
#include "game/race/light_field_sky.h"
#include "game/race/headlight_pool.h"
#include "game/race/psx_lgt.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { NODES = 12, ROW = 200, TRAILER = 12, SIZE = 8 + NODES * TRACK_NODE_LIGHT_POINTS + TRAILER };

static void make_light(TrackNodeLight *light)
{
    uint8_t file[SIZE] = { NODES };
    file[5] = 1;
    memset(file + 8, ROW, NODES * TRACK_NODE_LIGHT_POINTS);
    memcpy(file + 8 + NODES * TRACK_NODE_LIGHT_POINTS, "CRCF", 4);
    memset(light, 0, sizeof *light);
    CHECK(psx_lgt_parse(file, SIZE, NODES, light));
    light->tunnel = calloc(NODES, 1);
    light->tone_id = calloc(NODES, 1);
    light->tone_mask = calloc(NODES, sizeof *light->tone_mask);
    for (int n = 3; n <= 8; n++) light->tunnel[n] = 1;
    light->open_tunnel = light->look_set = 1;
    light->look_light = 40;
    /* 1: the first node in (a third of the way to the tunnel), 2: the second, 3: the outer step before the mouth */
    light->tone[0] = (TrackNodeLightTone){ .look = 2, .blend = 33, .light = 40 };
    light->tone[1] = (TrackNodeLightTone){ .look = 2, .blend = 66, .light = 40 };
    light->tone[2] = (TrackNodeLightTone){ .look = 3, .blend = 1, .share = 60, .light = 40 };
    light->tone_count = 3;
    light->tone_id[3] = light->tone_id[8] = 1;
    light->tone_id[4] = light->tone_id[7] = 2;
    light->tone_id[2] = light->tone_id[9] = 3;
    for (int n = 0; n < NODES; n++) light->tone_mask[n] = 0x7ff;
}

static void near(float got, float want) { CHECK(fabsf(got - want) < 0.005f); }

static void test_the_skys_share(void)
{
    TrackNodeLight light;
    make_light(&light);
    near(light_field_sky_share(&light, 0), 1.0f);
    near(light_field_sky_share(&light, 2), 1.0f);    /* the outer step is open road */
    near(light_field_sky_share(&light, 3), 0.67f);
    near(light_field_sky_share(&light, 4), 0.34f);
    near(light_field_sky_share(&light, 5), 0.0f);
    near(light_field_sky_share(NULL, 5), 1.0f);
    track_node_light_free(&light);
}

static void test_the_open_road_is_the_old_light_at_the_times_light(void)
{
    TrackNodeLight light;
    make_light(&light);
    track_node_light_set_time_mean(0.5f);
    for (uint32_t n = 0; n <= 2; n++) near(light_field_sky(&light, n, 0), track_node_light_at(&light, n, 0) / 255.0f * 0.5f);
    track_node_light_set_time_mean(1.0f);
    track_node_light_free(&light);
}

static void test_a_made_light_is_the_old_light(void)   /* no light file: its tunnels stay as they are in this phase */
{
    TrackNodeLight light;
    make_light(&light);
    light.open_tunnel = light.look_set = 0;
    for (uint32_t n = 0; n < NODES; n++)
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) near(light_field_sky(&light, n, p), track_node_light_at(&light, n, p) / 255.0f);
    track_node_light_free(&light);
}

static void test_a_tunnel_holds_its_fill_at_any_hour(void)
{
    TrackNodeLight light;
    make_light(&light);
    for (float mean = 1.0f; mean > 0.3f; mean -= 0.5f) {
        track_node_light_set_time_mean(mean);
        near(light_field_sky(&light, 5, 0), ROW / 255.0f * 0.4f);
        near(light_field_sky(&light, 6, 4), ROW / 255.0f * 0.4f);
    }
    track_node_light_set_time_mean(1.0f);
    track_node_light_free(&light);
}

static void test_the_sky_fades_in_at_a_mouth(void)
{
    TrackNodeLight light;
    make_light(&light);
    track_node_light_set_time_mean(0.5f);   /* night: the open road is at half */
    const float open = ROW / 255.0f * 0.5f, fill = ROW / 255.0f * 0.4f;
    near(light_field_sky(&light, 3, 0), 0.67f * open + 0.33f * fill);
    near(light_field_sky(&light, 4, 0), 0.34f * open + 0.66f * fill);
    float last = light_field_sky(&light, 2, 0);
    for (uint32_t n = 3; n <= 5; n++) {   /* going in, never brighter than the node before: no pale band */
        const float here = light_field_sky(&light, n, 0);
        CHECK(here <= last + 0.001f);
        last = here;
    }
    track_node_light_set_time_mean(1.0f);
    track_node_light_free(&light);
}

/* with headlights the open road beyond their beams is drawn at the night's floor: the sky inside a mouth is held down alike, or the road was brighter inside than outside and cut on a line */
static void test_the_night_darkens_the_sky_inside_a_mouth_as_outside(void)
{
    TrackNodeLight light;
    make_light(&light);
    HeadlightPool none = { .count = 0, .ring = NODES };
    light.pool = &none;
    track_node_light_set_time_mean(0.5f);
    const float fill = ROW / 255.0f * 0.4f;
    for (int lift = 0; lift <= 128; lift += 128) {   /* the city's lifted night too */
        light.night_lift = lift;
        const float open = light_field_sky(&light, 1, 0);   /* open road, no beam on it */
        CHECK(open < ROW / 255.0f * 0.5f);
        near(light_field_sky(&light, 3, 0), 0.67f * open + 0.33f * fill);
        near(light_field_sky(&light, 4, 0), 0.34f * open + 0.66f * fill);
        near(light_field_sky(&light, 5, 0), fill);   /* deep inside nothing changes */
    }
    light.pool = NULL;
    track_node_light_set_time_mean(1.0f);
    track_node_light_free(&light);
}

/* a tunnel row's walls written 0 beyond a lit foot are no data, as the old light reads them: they hold the fill (not black), and at a mouth the foot's share of the sky, never full light */
static void test_a_wall_with_no_data_holds_the_fill_and_the_foots_sky(void)
{
    TrackNodeLight light;
    make_light(&light);
    static const int WALL[] = { 4, 5, 9, 10 };
    for (int n = 3; n <= 8; n++)
        for (size_t i = 0; i < sizeof WALL / sizeof *WALL; i++) light.data[n * TRACK_NODE_LIGHT_POINTS + WALL[i]] = 0;
    track_node_light_set_time_mean(0.5f);
    for (size_t i = 0; i < sizeof WALL / sizeof *WALL; i++) {
        near(light_field_sky(&light, 5, WALL[i]), 0.4f);
        near(light_field_sky(&light, 3, WALL[i]), 0.67f * (ROW / 255.0f * 0.5f) + 0.33f * 0.4f);
    }
    track_node_light_set_time_mean(1.0f);
    track_node_light_free(&light);
}

int main(void)
{
    test_the_skys_share();
    test_the_open_road_is_the_old_light_at_the_times_light();
    test_a_made_light_is_the_old_light();
    test_a_tunnel_holds_its_fill_at_any_hour();
    test_the_sky_fades_in_at_a_mouth();
    test_the_night_darkens_the_sky_inside_a_mouth_as_outside();
    test_a_wall_with_no_data_holds_the_fill_and_the_foots_sky();
    return TEST_REPORT();
}
