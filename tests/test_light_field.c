/* The light engine's seam (light_field.h) on made-up rows: the engine asked for, and phase 0's promise that engine 2 answers exactly as the
 * old light does. No game or CD data. */
#include "game/race/light_field.h"
#include "game/race/headlight_pool.h"
#include "game/race/psx_lgt.h"
#include "test.h"

#include <stdlib.h>
#include <math.h>
#include <string.h>

enum { NODES = 6, TRAILER = 12, SIZE = 8 + NODES * TRACK_NODE_LIGHT_POINTS + TRAILER };

static void make_light(TrackNodeLight *light)
{
    uint8_t file[SIZE] = { NODES };
    file[5] = 1;   /* scale 256 */
    for (int n = 0; n < NODES; n++)
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) file[8 + n * TRACK_NODE_LIGHT_POINTS + p] = (uint8_t)(16 * n + 7 * p);
    memcpy(file + 8 + NODES * TRACK_NODE_LIGHT_POINTS, "CRCF", 4);
    memset(light, 0, sizeof *light);
    CHECK(psx_lgt_parse(file, SIZE, NODES, light));
}

static void test_the_engine_asked_for(void)
{
    CHECK_EQ_INT(light_field_engine(), 1);
    light_field_select(2);
    CHECK_EQ_INT(light_field_engine(), 2);
    light_field_select(7);   /* no such engine: the old light */
    CHECK_EQ_INT(light_field_engine(), 1);
}

static void test_both_engines_answer_alike(void)
{
    TrackNodeLight light;
    make_light(&light);
    for (int engine = 1; engine <= 2; engine++) {
        light_field_select(engine);
        for (uint32_t n = 0; n < NODES; n++) {
            const double xz[2] = { 3.0, 4.0 };
            float a[3] = { 1, 1, 1 }, b[3] = { 1, 1, 1 };
            for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
                CHECK_EQ_INT(light_field_byte(&light, n, p), track_node_light_byte(&light, n, p));
                CHECK_EQ_INT(light_field_at(&light, n, p), track_node_light_at(&light, n, p));
                CHECK_EQ_INT(light_field_at_xz(&light, n, p, xz), track_node_light_at_xz(&light, n, p, xz));
                CHECK_EQ_INT(light_field_vertex_class(&light, n, p), track_node_light_vertex_class(&light, n, p));
            }
            CHECK_EQ_INT(light_field_node(&light, n), track_node_light_node(&light, n));
            CHECK_EQ_INT(light_field_node_xz(&light, n, xz), track_node_light_node_xz(&light, n, xz));
            CHECK_EQ_INT(light_field_object_node(&light, n, xz), track_node_light_object_node(&light, n, xz));
            CHECK_EQ_INT(light_field_object_lamp(&light, n, 1.0, 2.0, 90), track_node_light_object_lamp(&light, n, 1.0, 2.0, 90));
            CHECK_EQ_INT(light_field_tunnel_class(&light, n), track_node_light_tunnel_class(&light, n));
            CHECK(light_field_lane(&light, n, 2.0, 5.0, 5.0) == track_node_light_lane(&light, n, 2.0, 5.0, 5.0));
            CHECK_EQ_INT(light_field_car_pool(&light, n, a), track_node_light_car_pool(&light, n, b));
            CHECK_EQ_INT(light_field_lamp_car(&light, n, 1.0, 2.0, a), track_node_light_lamp_car(&light, n, 1.0, 2.0, b));
            CHECK(memcmp(a, b, sizeof a) == 0);
        }
        const uint32_t quad[4] = { 0, 1, 2, 3 };
        int near_a[4], near_b[4];
        float rgb_a[3] = { 0 }, rgb_b[3] = { 0 };
        const int found = light_field_lamps_near(&light, quad, near_a, 4);
        CHECK_EQ_INT(found, track_node_light_lamps_near(&light, quad, near_b, 4));
        CHECK(light_field_lamp_at(&light, near_a, found, 1.0, 2.0, rgb_a) == track_node_light_lamp_at(&light, near_b, found, 1.0, 2.0, rgb_b));
        const int32_t world[2][3] = { { 0 } };
        const uint32_t node[2] = { 1, 2 };
        const uint8_t point[2] = { 3, 4 };
        uint8_t out_a[2] = { 9, 9 }, out_b[2] = { 9, 9 };
        light_field_relight_xz(&light, world, node, point, 2, out_a);
        track_node_light_relight_xz(&light, world, node, point, 2, out_b);
        CHECK(memcmp(out_a, out_b, sizeof out_a) == 0);
    }
    light_field_select(1);
    track_node_light_free(&light);
}

/* a light file's tunnel on nodes 2..3 (nodes of make_light), at 40 percent, node 2 the mouth's one gradient step, node 1 the outer one */
static void make_file_tunnel(TrackNodeLight *light)
{
    make_light(light);
    light->tunnel = calloc(NODES, 1);
    light->tone_id = calloc(NODES, 1);
    light->tone_mask = calloc(NODES, sizeof *light->tone_mask);
    light->tunnel[2] = light->tunnel[3] = 1;
    light->open_tunnel = light->look_set = 1;
    light->look_light = 40;
    light->tone[0] = (TrackNodeLightTone){ .look = 2, .blend = 50, .light = 40 };
    light->tone[1] = (TrackNodeLightTone){ .look = 3, .blend = 1, .share = 50, .light = 40 };
    light->tone_count = 2;
    light->tone_id[2] = 1;
    light->tone_id[1] = 2;
}

static void test_engine_2_gives_a_files_tunnel_its_fill(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    track_node_light_set_time_mean(1.0f);
    light_field_select(2);
    const int row = track_node_light_byte(&light, 3, 0);
    const int want = (int)((float)row * 0.4f / track_node_light_wall_gain(&light) + 0.5f);
    CHECK_EQ_INT(light_field_at(&light, 3, 0), want);
    CHECK_EQ_INT(light_field_at_xz(&light, 3, 0, NULL), want);
    CHECK(light_field_at(&light, 3, 0) < track_node_light_at(&light, 3, 0));
    CHECK_EQ_INT(light_field_at(&light, 0, 3), track_node_light_at(&light, 0, 3));   /* the open road: the old light */
    CHECK(light_field_node(&light, 3) < track_node_light_node(&light, 3));   /* what stands there takes it too */
    CHECK_EQ_INT(light_field_node(&light, 0), track_node_light_node(&light, 0));
    light_field_select(1);
    CHECK_EQ_INT(light_field_at(&light, 3, 0), track_node_light_at(&light, 3, 0));
    CHECK_EQ_INT(light_field_node(&light, 3), track_node_light_node(&light, 3));
    track_node_light_free(&light);
}

/* the fixed lamps are added to a tunnel's points by the one rule: a tunnel with no fill is lit only where a lamp stands */
static void test_engine_2_lights_a_dark_tunnel_only_at_its_lamps(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.look_light = 0;
    light.tone[0].light = light.tone[1].light = 0;
    track_node_light_set_time_mean(1.0f);
    LightFieldPoint lamp = { .node = 3, .x = 0.0f, .z = 0.0f, .strength = 1.0f, .colour = { 1, 1, 1 }, .reach = 10.0f, .tunnel = 1 };
    const LightFieldList list = { .point = &lamp, .count = 1, .nodes = NODES, .window = 2 };
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) ground[i][0] = 100.0f, ground[i][1] = 0.0f;
    ground[3 * TRACK_NODE_LIGHT_POINTS + 0][0] = 0.0f;   /* point 0 of node 3 is under the lamp */
    light_field_select(2);
    CHECK_EQ_INT(light_field_at(&light, 3, 0), 0);
    light_field_set_lamps(&list, (const float(*)[2])ground);
    CHECK(light_field_at(&light, 3, 0) > 200 / track_node_light_wall_gain(&light));
    CHECK_EQ_INT(light_field_at(&light, 3, 1), 0);
    CHECK_EQ_INT(light_field_at(&light, 0, 3), track_node_light_at(&light, 0, 3));   /* the open road: the old light (its lamps are in its rows) */
    light_field_select(1);
    CHECK_EQ_INT(light_field_at(&light, 3, 0), track_node_light_at(&light, 3, 0));
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

static void test_engine_2_draws_a_tunnel_with_one_look(void)   /* the fill and the sky are in the points' light: the tables are the whole light's, the same on every node in */
{
    TrackNodeLight light, own;
    make_file_tunnel(&light);
    light_field_select(1);
    CHECK(light_field_table_view(&light, &own) == &light);
    light_field_select(2);
    const TrackNodeLight *const view = light_field_table_view(&light, &own);
    CHECK(view->look_light == 100.0);
    CHECK_EQ_INT(view->tone[0].blend, 100);
    CHECK(view->tone[0].light == 100.0f);
    CHECK_EQ_INT(view->tone[1].blend, 1);   /* the outer step is the open road's look */
    CHECK(view->tone_id == light.tone_id);
    CHECK(light.look_light == 40.0);   /* the light itself keeps the file's numbers */
    CHECK_EQ_INT(light.tone[0].blend, 50);
    light.look_light = 150;   /* over full light the tables hold it */
    CHECK(light_field_table_view(&light, &own)->look_light == 150.0);
    light.look_set = 0;
    CHECK(light_field_table_view(&light, &own) == &light);
    light_field_select(1);
    track_node_light_free(&light);
}

/* the headlights are lights of the same sum: white, in the cone's shape, by the one rule */
static void test_a_mouths_view_leaves_the_frames_alone(void)   /* the frame's tables read one view all frame long; a mouth's corner asks for its own meanwhile */
{
    TrackNodeLight light, own, corner;
    make_file_tunnel(&light);
    light_field_select(2);
    const TrackNodeLight *const frame = light_field_table_view(&light, &own);
    TrackNodeLight room = light;
    room.look_light = 150;
    const TrackNodeLight *const mouth = light_field_table_view(&room, &corner);
    CHECK(mouth->look_light == 150.0);
    CHECK(frame->look_light == 100.0);
    light_field_select(1);
    track_node_light_free(&light);
}

static void test_engine_2_adds_the_headlights_to_the_sum(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.wall_percent = light.wall_peak = 100;
    light.tone[0].cast[0] = 1.0f, light.tone[0].cast[1] = 0.5f, light.tone[0].cast[2] = 0.0f;   /* an amber tunnel */
    light.look_cast[0] = 1.0f, light.look_cast[1] = 0.5f, light.look_cast[2] = 0.0f;
    track_node_light_set_time_mean(1.0f);
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) ground[i][0] = 0.0f, ground[i][1] = -50.0f;   /* behind the car */
    ground[3 * TRACK_NODE_LIGHT_POINTS + 0][1] = 10.0f;   /* point 0 of node 3 is 10 m ahead of it */
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    HeadlightPool pool = { .count = 1, .ring = NODES, .cone = 1 };
    pool.cone_hz[0] = 1.0;
    light_field_select(2);
    light_field_set_lamps(&none, (const float(*)[2])ground);
    const uint8_t unlit = light_field_at(&light, 3, 0), unlit_behind = light_field_at(&light, 3, 1);
    float was[3], hue[3];
    CHECK(light_field_hue(&light, 3, 0.0, 10.0, was));
    light.tunnel_pool = &pool;
    CHECK(light_field_at(&light, 3, 0) > unlit + 50);
    CHECK_EQ_INT(light_field_at(&light, 3, 1), unlit_behind);
    CHECK(light_field_hue(&light, 3, 0.0, 10.0, hue));
    CHECK(hue[2] > was[2] + 0.3f);   /* a white light whitens the amber */
    const uint8_t lit = light_field_at(&light, 3, 0);
    float by_day[3];
    light_field_set_day(1);   /* by day the beam takes half of the tunnel's colour: whiter than the tunnel, but not as white, and as strong */
    CHECK(light_field_hue(&light, 3, 0.0, 10.0, by_day));
    CHECK(by_day[2] > was[2] + 0.1f);
    CHECK(by_day[2] < hue[2] - 0.1f);
    CHECK_EQ_INT(light_field_at(&light, 3, 0), lit);
    light_field_set_day(0);
    CHECK(light_field_hue(&light, 3, 0.0, 10.0, by_day));
    CHECK(by_day[2] == hue[2]);
    pool.cone = 0;   /* no cone (no Perspective Correction): the beam stays the drawing's */
    CHECK_EQ_INT(light_field_at(&light, 3, 0), unlit);
    pool.cone = 1, pool.count = 0;
    CHECK_EQ_INT(light_field_at(&light, 3, 0), unlit);
    pool.count = 1;
    light_field_select(1);
    CHECK_EQ_INT(light_field_at(&light, 3, 0), track_node_light_at(&light, 3, 0));
    light_field_set_lamps(NULL, NULL);
    light.tunnel_pool = NULL;
    track_node_light_free(&light);
}

/* the share of the room left (0..1) the headlights take on node 3, `ahead` metres in front of the car, in a tunnel seen at `seen` of full light */
static float beam_share(double seen, float ahead)
{
    enum { POINT = 10 };   /* the lightest of the made-up rows: the Light stays under 100 */
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.wall_percent = light.wall_peak = 100;
    light.look_cast[0] = light.look_cast[1] = light.look_cast[2] = 1.0f;
    light.look_light = 100.0 * seen * TRACK_NODE_LIGHT_FULL / track_node_light_byte(&light, 3, POINT);
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) ground[i][0] = 0.0f, ground[i][1] = ahead;
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    HeadlightPool pool = { .count = 1, .ring = NODES, .cone = 1 };
    pool.cone_hz[0] = 1.0;
    track_node_light_set_time_mean(1.0f);
    light_field_set_lamps(&none, (const float(*)[2])ground);
    const float unlit = light_field_at(&light, 3, POINT);
    light.tunnel_pool = &pool;
    const float lit = light_field_at(&light, 3, POINT);
    light.tunnel_pool = NULL;
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
    return (lit - unlit) / ((float)TRACK_NODE_LIGHT_FULL - unlit);
}

/* in a lit tunnel the headlights' patch is smaller and weaker, so the tunnel's own colour shows; in a dark one it is whole */
static void test_engine_2_the_headlights_patch_is_smaller_in_a_lit_tunnel(void)
{
    light_field_select(2);
    const float dark = beam_share(0.02, 10.0f), dim = beam_share(0.2, 10.0f), lit = beam_share(0.4, 10.0f);
    CHECK(dark > 0.9f);
    CHECK(dim < dark - 0.05f);
    CHECK(lit < dim - 0.05f);
    CHECK(lit > 0.4f);                         /* weaker, not gone */
    CHECK(beam_share(0.02, 80.0f) > 0.08f);      /* the far end of the patch: there in the dark one, */
    CHECK(beam_share(0.4, 80.0f) < 0.02f);    /* not in the lit one: it is smaller too */
    light_field_select(1);
}

/* at night the beam is as strong in a tunnel as on the open road, which it brings to the night's own light, not the day's */
static void test_engine_2_the_headlights_at_night_are_the_open_roads(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) ground[i][0] = 0.0f, ground[i][1] = 10.0f;   /* 10 m ahead of the car */
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    HeadlightPool pool = { .count = 1, .ring = NODES, .cone = 1 };
    pool.cone_hz[0] = 1.0;
    light_field_select(2);
    light_field_set_lamps(&none, (const float(*)[2])ground);
    track_node_light_set_time_mean(1.0f);
    const int day_unlit = light_field_at(&light, 3, 0);
    light.tunnel_pool = &pool;
    const int day = light_field_at(&light, 3, 0);
    light.tunnel_pool = NULL;
    track_node_light_set_time_mean(0.5f);   /* night */
    const int unlit = light_field_at(&light, 3, 0);
    light.pool = &pool;
    const int night = light_field_at(&light, 3, 0);
    CHECK_EQ_INT(unlit, day_unlit);   /* the tunnel's own light is the same at any hour */
    CHECK(day > day_unlit + 20);
    CHECK(abs(2 * (night - unlit) - (day - day_unlit)) <= 2);
    light.pool = NULL;
    track_node_light_set_time_mean(1.0f);
    light_field_select(1);
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

/* at dawn and dusk the beam brings a tunnel no further than the open road outside it is seen at: towards full light the dark inside shone brighter than the road */
static void test_engine_2_the_headlights_at_dawn_stop_at_the_open_roads_light(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.wall_percent = light.wall_peak = 100;
    light.look_cast[0] = light.look_cast[1] = light.look_cast[2] = 1.0f;
    light.look_light = 10.0;
    light.tone_id[2] = light.tone_id[1] = 0;
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) ground[i][0] = 0.0f, ground[i][1] = 10.0f;   /* 10 m ahead of the car */
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    HeadlightPool pool = { .count = 1, .ring = NODES, .cone = 1 };
    pool.cone_hz[0] = 1.0;
    light_field_select(2);
    light_field_set_lamps(&none, (const float(*)[2])ground);
    for (int dawn = 0; dawn < 2; dawn++) {
        const float mean = dawn ? 0.5f : 1.0f;
        track_node_light_set_time_mean(mean);
        light.tunnel_pool = NULL;
        const int unlit = light_field_at(&light, 3, 0);
        light.tunnel_pool = &pool;
        const int lit = light_field_at(&light, 3, 0), road = (int)(mean * TRACK_NODE_LIGHT_FULL + 0.5f);
        const float beam = (float)headlight_pool_lift_xz(&pool, 0.0, 10.0) / 256.0f - 0.5f * (float)unlit / TRACK_NODE_LIGHT_FULL;   /* less half of the tunnel's own light */
        CHECK(lit > unlit);
        CHECK(lit <= road);
        CHECK(fabsf((float)(lit - unlit) - beam * (float)(road - unlit)) <= 2.0f);   /* the beam's share of the room left under the road's light */
    }
    light.tunnel_pool = NULL;
    track_node_light_set_time_mean(1.0f);
    light_field_select(1);
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

static float mix(const LightFieldHues *h, int corner, int k) { return h->from[k] + (h->to[k] - h->from[k]) * h->weight[corner]; }

/* at dusk the sky and the beam have the open road's own colour in a tunnel, as its tables (which give the hour's hue back) show it: in white a mouth was a grey band on an orange road */
static void test_engine_2_the_dusk_comes_into_a_tunnel_in_its_colour(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.look_cast[0] = light.look_cast[1] = light.look_cast[2] = 1.0f;
    light.look_light = 10.0;
    light.tone_id[2] = light.tone_id[1] = 0;
    const float dusk[3] = { 0.8f, 0.5f, 0.35f }, day[3] = { 1.0f, 1.0f, 1.0f };
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    HeadlightPool pool = { .count = 1, .ring = NODES, .cone = 1 };
    pool.cone_hz[0] = 1.0;
    light_field_select(2);
    light_field_set_lamps(&none, NULL);
    track_node_light_set_time_tint(dusk, 0);
    light.tunnel_pool = &pool;
    float hue[3];
    CHECK(light_field_hue(&light, 3, 0.0, 10.0, hue));   /* under the whole beam: the road's colour */
    for (int k = 0; k < 3; k++) CHECK(fabsf(hue[k] - dusk[k] / dusk[0]) < 0.02f);
    LightFieldHues two;
    const uint32_t nodes[4] = { 3, 3, 3, 3 };
    CHECK(light_field_polygon_hues(&light, 0, nodes, (const double[4][2]){ { 0, 10 }, { 0, 10 }, { 0, -50 }, { 0, -50 } }, &two));
    for (int k = 0; k < 3; k++) CHECK(fabsf(mix(&two, 0, k) - dusk[k] / dusk[0]) < 0.02f);   /* and drawn so, not in white */
    light.tunnel_pool = NULL;
    light.tone_count = 1, light.tone_id[3] = 1;
    light.tone[0] = (TrackNodeLightTone){ .look = 2, .blend = 0, .cast = { 1.0f, 1.0f, 1.0f }, .light = (float)light.look_light };
    CHECK(light_field_hue(&light, 3, 0.0, 10.0, hue));   /* all sky */
    for (int k = 0; k < 3; k++) CHECK(fabsf(hue[k] - dusk[k] / dusk[0]) < 0.02f);
    light.tone_id[3] = 0;
    track_node_light_set_time_tint(day, 0);
    light_field_select(1);
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

/* a mouth's steps take the tunnel's colour in by as much as the sky goes out: in the tunnel's whole colour at the road's own light the first ones were a yellow band */
static void test_engine_2_a_mouths_steps_fade_into_the_tunnels_colour(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.tunnel[1] = light.tunnel[4] = light.tunnel[5] = 1;   /* node 3 is not the one by the open road */
    track_node_light_set_time_mean(1.0f);
    light.look_cast[0] = 1.0f, light.look_cast[1] = 0.8f, light.look_cast[2] = 0.2f;
    light_field_select(2);
    light_field_set_lamps(NULL, NULL);
    const uint32_t nodes[4] = { 3, 3, 3, 3 };
    const double xz[4][2] = { { 0, 0 }, { 10, 0 }, { 10, 4 }, { 0, 4 } };
    light.tone_count = 1, light.tone_id[3] = 1;
    light.tone[0] = (TrackNodeLightTone){ .look = 2, .cast = { 1.0f, 0.8f, 0.2f }, .light = (float)light.look_light };
    float last = 1.0f, hue[3];
    for (int blend = 25; blend <= 100; blend += 25) {
        light.tone[0].blend = (uint8_t)blend;
        CHECK(light_field_polygon_hue(&light, 1, nodes, xz, hue));
        CHECK(hue[0] == 1.0f);
        CHECK(hue[2] < last - 0.05f);
        last = hue[2];
        if (blend == 25) CHECK(hue[2] > 0.7f);   /* the step by the open road is nearly the road's colour */
    }
    CHECK(fabsf(last - 0.2f) < 0.01f);
    light.tone[0].look = 3;   /* the step outside the mouth is the open road's */
    CHECK(!light_field_polygon_hue(&light, 1, nodes, xz, hue));
    light.tone_id[3] = 0;
    light_field_select(1);
    track_node_light_free(&light);
}

/* the open road's pieces have none of the tunnel's colour, so the step that touches them has none either: the colour comes in from there, with no line across the road */
static void test_engine_2_a_mouths_first_node_has_the_open_roads_colour(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);   /* node 2 is the first of a tunnel, node 1 the open road */
    light.tunnel[4] = light.tunnel[5] = light.tunnel[0] = 1;
    light.tone_id[3] = light.tone_id[4] = 1;
    track_node_light_set_time_mean(1.0f);
    light.look_cast[0] = 1.0f, light.look_cast[1] = 0.8f, light.look_cast[2] = 0.2f;
    memcpy(light.tone[0].cast, light.look_cast, sizeof light.look_cast);
    light_field_select(2);
    light_field_set_lamps(NULL, NULL);
    float hue[3];
    CHECK(light_field_hue(&light, 2, 0.0, 0.0, hue));
    for (int k = 0; k < 3; k++) CHECK(fabsf(hue[k] - 1.0f) < 0.01f);
    CHECK(light_field_hue(&light, 3, 0.0, 0.0, hue));   /* and it comes in over the next ones */
    const float second = hue[2];
    CHECK(second < 0.97f);
    CHECK(light_field_hue(&light, 4, 0.0, 0.0, hue));
    CHECK(hue[2] < second - 0.05f);
    light.tone_id[2] = 0;   /* a tunnel with no gradient is cut straight, its colour too */
    CHECK(light_field_hue(&light, 2, 0.0, 0.0, hue));
    CHECK(hue[2] < 0.3f);
    light_field_select(1);
    track_node_light_free(&light);
}

/* the pool is in any dark place, as strong as the place is dark: by day, dawn and dusk a shaded point of the open road takes the beam's share of
 * the room left, a fully lit one has no room, and the night's pools stay the old light's */
static void test_engine_2_lights_the_shade_of_the_open_road(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    track_node_light_set_time_mean(1.0f);
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) ground[i][0] = 0.0f, ground[i][1] = 10.0f;   /* 10 m ahead of the car */
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    HeadlightPool pool = { .count = 1, .ring = NODES, .cone = 1 };
    pool.cone_hz[0] = 1.0;
    light_field_select(2);
    light_field_set_lamps(&none, (const float(*)[2])ground);
    light.data[0 * TRACK_NODE_LIGHT_POINTS + 0] = 100;   /* shade */
    light.data[0 * TRACK_NODE_LIGHT_POINTS + 1] = 200;
    light.data[0 * TRACK_NODE_LIGHT_POINTS + 2] = 255;   /* full light */
    light.tunnel_pool = &pool;
    const uint8_t dark = light_field_at(&light, 0, 0), dim = light_field_at(&light, 0, 1);
    CHECK(dark > 150);
    CHECK(dim > 200);
    CHECK(dark - 100 > dim - 200);   /* stronger where darker */
    CHECK_EQ_INT(light_field_at(&light, 0, 2), 255);
    pool.count = 0;
    CHECK_EQ_INT(light_field_at(&light, 0, 0), 100);   /* the lamps off: no pool */
    pool.count = 1;
    light.tunnel_pool = NULL;
    light.pool = &pool;   /* the night's pools: the old light's own */
    CHECK_EQ_INT(light_field_at(&light, 0, 0), track_node_light_at(&light, 0, 0));
    light.pool = NULL;
    light_field_select(1);
    light.tunnel_pool = &pool;
    CHECK_EQ_INT(light_field_at(&light, 0, 0), track_node_light_at(&light, 0, 0));
    light.tunnel_pool = NULL;
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

/* a building beside the road at a tunnel's node is not under its roof: the old light's */
static void test_engine_2_leaves_what_stands_outside_the_road_in_the_old_light(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.wall_percent = light.wall_peak = 100;
    track_node_light_set_time_mean(1.0f);
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    memset(ground, 0, sizeof ground);
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) ground[3 * TRACK_NODE_LIGHT_POINTS + p][0] = p < 6 ? (float)(2 * p) : -(float)(2 * (p - 5));   /* the row: up to 10 m a side */
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    light_field_select(2);
    light_field_set_lamps(&none, (const float(*)[2])ground);
    const uint8_t old = track_node_light_object_node(&light, 3, NULL);
    CHECK_EQ_INT(light_field_standing(&light, 3, NULL, 0.0, 63.0, 7), old);   /* 63 m off */
    CHECK_EQ_INT(light_field_standing(&light, 3, NULL, 9.0, 0.0, 7), 7);   /* between the walls */
    CHECK_EQ_INT(light_field_standing(&light, 0, NULL, 0.0, 63.0, 7), 7);   /* the open road: as it was */
    light_field_select(1);
    CHECK_EQ_INT(light_field_standing(&light, 3, NULL, 0.0, 63.0, 7), 7);
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

/* a lamp out in the open reaches at least 2 nodes into a mouth, also with no gradient: two thirds at the first tunnel node, one third at the next, nothing further in */
static void test_engine_2_an_open_air_lamp_reaches_two_nodes_in(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.tunnel[1] = light.tunnel[2] = light.tunnel[3] = 1;
    light.tunnel[4] = light.tunnel[5] = 1;   /* to the track's last node: an open road's end is no mouth */
    light.tone_id[1] = light.tone_id[2] = 0;
    light.look_light = 0;
    light.tone_count = 0;
    track_node_light_set_time_mean(1.0f);
    LightFieldPoint lamp = { .node = 2, .x = 0.0f, .z = 0.0f, .strength = 1.0f, .colour = { 1, 1, 1 }, .reach = 10.0f };
    const LightFieldList list = { .point = &lamp, .count = 1, .nodes = NODES, .window = 8 };
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];   /* every point is under the lamp */
    light_field_select(2);
    light_field_set_lamps(&list, (const float(*)[2])ground);
    const float full = (float)TRACK_NODE_LIGHT_FULL / track_node_light_wall_gain(&light);
    CHECK(fabsf((float)light_field_at(&light, 1, 0) - full * 2.0f / 3.0f) <= 1.0f);
    CHECK(fabsf((float)light_field_at(&light, 2, 0) - full / 3.0f) <= 1.0f);
    CHECK_EQ_INT(light_field_at(&light, 3, 0), 0);
    CHECK_EQ_INT(light_field_at(&light, 4, 0), 0);
    CHECK_EQ_INT(light_field_at(&light, 5, 0), 0);
    light_field_set_lamps(NULL, NULL);
    light_field_select(1);
    track_node_light_free(&light);
}


/* a polygon's two colours and each corner's weight between them: two polygons that share an edge have the same colour along it */
static void test_engine_2_says_a_polygons_two_colours(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    track_node_light_set_time_mean(1.0f);
    light.look_cast[0] = 1.0f, light.look_cast[1] = 0.5f, light.look_cast[2] = 0.25f;
    light.tone_id[2] = light.tone_id[1] = 0;
    LightFieldPoint white = { .node = 3, .x = 0.0f, .z = 0.0f, .colour = { 1.0f, 1.0f, 1.0f }, .strength = 1.0f, .reach = 30.0f, .tunnel = 1 };
    const LightFieldList list = { .point = &white, .count = 1, .nodes = NODES, .window = 4 };
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    light_field_select(2);
    light_field_set_lamps(&list, (const float(*)[2])ground);
    const uint32_t nodes[4] = { 3, 3, 3, 3 };
    /* a row of polygons going away from the lamp: each one's corners 1 and 2 are the next one's 0 and 3 */
    LightFieldHues one, next;
    float at[3];
    for (int i = 0; i < 4; i++) {
        const double x = 10.0 * i;
        CHECK(light_field_polygon_hues(&light, 0, nodes, (const double[4][2]){ { x, 0 }, { x + 10, 0 }, { x + 10, 4 }, { x, 4 } }, &one));
        CHECK(light_field_polygon_hues(&light, 0, nodes, (const double[4][2]){ { x + 10, 0 }, { x + 20, 0 }, { x + 20, 4 }, { x + 10, 4 } }, &next));
        CHECK(light_field_hue(&light, 3, x + 10, 0, at));
        for (int k = 0; k < 3; k++) {
            CHECK(fabsf(mix(&one, 1, k) - at[k]) < 0.02f);   /* the corner's own colour, not the polygon's mean */
            CHECK(fabsf(mix(&one, 1, k) - mix(&next, 0, k)) < 0.02f && fabsf(mix(&one, 2, k) - mix(&next, 3, k)) < 0.02f);
        }
        /* both drawn in the same two colours, the tunnel's own and white: two tables of in-between colours round to other palette hues, and the edge showed */
        CHECK(memcmp(one.from, next.from, sizeof one.from) == 0 && memcmp(one.to, next.to, sizeof one.to) == 0);
        CHECK(one.from[1] == 0.5f && one.from[2] == 0.25f && one.to[1] == 1.0f && one.to[2] == 1.0f);
    }
    /* far from the lamp: the tunnel's own colour, no weight */
    CHECK(light_field_polygon_hues(&light, 0, nodes, (const double[4][2]){ { 500, 0 }, { 510, 0 }, { 510, 4 }, { 500, 4 } }, &one));
    for (int k = 0; k < 3; k++) CHECK(fabsf(one.from[k] - light.look_cast[k]) < 0.01f);
    for (int i = 0; i < 4; i++) CHECK(one.weight[i] < 0.001f);
    /* a lamp of a colour off that line: the polygon's own two ends, so it keeps its colour */
    white.colour[0] = white.colour[1] = 0.0f;
    CHECK(light_field_polygon_hues(&light, 0, nodes, (const double[4][2]){ { 0, 0 }, { 20, 0 }, { 20, 4 }, { 0, 4 } }, &one));
    CHECK(light_field_hue(&light, 3, 0, 0, at));
    CHECK(at[2] == 1.0f && at[0] < 0.7f);
    for (int k = 0; k < 3; k++) CHECK(fabsf(mix(&one, 0, k) - at[k]) < 0.05f);
    white.colour[0] = white.colour[1] = 1.0f;
    /* a corner on the open road has no colour of its own: the others' mean */
    const uint32_t part[4] = { 3, 3, 0, 0 }, open[4] = { 0, 0, 0, 0 };
    CHECK(light_field_polygon_hues(&light, 0, part, (const double[4][2]){ { 500, 0 }, { 510, 0 }, { 510, 4 }, { 500, 4 } }, &one));
    CHECK(fabsf(mix(&one, 2, 2) - light.look_cast[2]) < 0.01f);
    CHECK(!light_field_polygon_hues(&light, 0, open, (const double[4][2]){ { 0, 0 }, { 10, 0 }, { 10, 4 }, { 0, 4 } }, &one));
    light_field_select(1);
    CHECK(!light_field_polygon_hues(&light, 0, nodes, (const double[4][2]){ { 0, 0 }, { 10, 0 }, { 10, 4 }, { 0, 4 } }, &one));
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

/* the hue of the light at a place of a tunnel: the fill's colour, a lamp's where the lamp gives more, the sky's white where the sky reaches */
static void test_engine_2_says_the_hue_of_a_tunnels_light(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    track_node_light_set_time_mean(1.0f);
    light.look_cast[0] = 1.0f, light.look_cast[1] = 0.5f, light.look_cast[2] = 0.25f;
    light.tone_id[2] = light.tone_id[1] = 0;
    LightFieldPoint blue = { .node = 3, .x = 100.0f, .z = 100.0f, .colour = { 0.0f, 0.0f, 1.0f }, .strength = 1.0f, .reach = 30.0f, .tunnel = 1 };
    LightFieldList list = { .point = &blue, .count = 1, .nodes = NODES, .window = 4 };
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    light_field_select(2);
    light_field_set_lamps(&list, (const float(*)[2])ground);
    float hue[3] = { 9, 9, 9 };
    CHECK(light_field_hue(&light, 3, -500.0, -500.0, hue));   /* no lamp near: the fill's colour */
    CHECK(hue[0] == 1.0f && fabsf(hue[1] - 0.5f) < 0.01f && fabsf(hue[2] - 0.25f) < 0.01f);
    CHECK(light_field_hue(&light, 3, 100.0, 100.0, hue));   /* under the blue lamp */
    CHECK(hue[2] == 1.0f && hue[0] < 0.6f);
    CHECK(!light_field_hue(&light, 0, 0.0, 0.0, hue));   /* the open road: the old light's */
    const uint32_t nodes[4] = { 3, 3, 0, 0 };
    const double xz[4][2] = { { -500, -500 }, { -500, -500 }, { -500, -500 }, { -500, -500 } };
    CHECK(light_field_polygon_hue(&light, 0, nodes, xz, hue));   /* the corners in the tunnel say it, the open ones do not */
    CHECK(hue[0] == 1.0f && fabsf(hue[1] - 0.5f) < 0.01f);
    const uint32_t open[4] = { 0, 0, 0, 0 };
    CHECK(!light_field_polygon_hue(&light, 0, open, xz, hue));
    const TrackNodeLightTone kept = light.tone[0];
    const int count = light.tone_count;
    light.tone[0].look = 3, light.tone_count = 1;   /* a mouth's step outside it: the open road's, its own tables */
    CHECK(!light_field_polygon_hue(&light, 1, nodes, xz, hue));
    light.tone[0].look = 1;   /* a zone's own look is the tunnel's */
    CHECK(light_field_polygon_hue(&light, 1, nodes, xz, hue));
    light.tone[0] = kept, light.tone_count = count;
    light_field_set_lamps(NULL, NULL);
    light.reversed = 1;   /* the zones are written as the file runs: a race node asks at its old place */
    light.tone_id[2] = 1, light.tone_count = 1;
    light.tone[0] = (TrackNodeLightTone){ .look = 1, .cast = { 0.0f, 0.0f, 1.0f }, .light = 40 };
    CHECK(light_field_hue(&light, NODES - 2, 0.0, 0.0, hue));   /* file node 2 */
    CHECK(hue[2] == 1.0f && hue[0] < 0.6f);
    light.reversed = 0, light.tone_id[2] = 0;
    light.tone[0] = kept, light.tone_count = count;
    light_field_select(1);
    CHECK(!light_field_hue(&light, 3, 0.0, 0.0, hue));
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

/* a quad's camera-space corners for an eye at `eye`, turned by `yaw`, pitched down by `pitch` and rolled by `roll` (radians) */
static void seen(const int32_t world[4][3], const double eye[3], double yaw, double pitch, double roll, int32_t cam[4][3])
{
    for (int i = 0; i < 4; i++) {
        const double x = world[i][0] - eye[0] * 65536.0, y = world[i][1] - eye[1] * 65536.0, z = world[i][2] - eye[2] * 65536.0;
        const double xa = x * cos(yaw) - z * sin(yaw), za = x * sin(yaw) + z * cos(yaw);
        const double yb = y * cos(pitch) + za * sin(pitch), zb = za * cos(pitch) - y * sin(pitch);
        cam[i][0] = (int32_t)(xa * cos(roll) - yb * sin(roll));
        cam[i][1] = (int32_t)(xa * sin(roll) + yb * cos(roll));
        cam[i][2] = (int32_t)zb;
    }
}

/* port (walls word): road or wall is said by the polygon's place in the world, not by where it lands in the picture */
static void test_engine_2_says_road_or_wall_by_the_world(void)
{
    enum { M = 65536 };
    static const int32_t ROAD[4][3] = { { -5 * M, 0, 40 * M }, { 5 * M, 0, 40 * M }, { 5 * M, 0, 46 * M }, { -5 * M, 0, 46 * M } };
    static const int32_t ROOF[4][3] = { { -5 * M, 5 * M, 40 * M }, { 5 * M, 5 * M, 40 * M }, { 5 * M, 5 * M, 46 * M }, { -5 * M, 5 * M, 46 * M } };
    static const int32_t SIDE[4][3] = { { -5 * M, 0, 40 * M }, { -5 * M, 5 * M, 40 * M }, { -5 * M, 5 * M, 46 * M }, { -5 * M, 0, 46 * M } };
    static const double EYE[3] = { 0.0, 2.0, 0.0 };
    static const double VIEW[][3] = { { 0.0, 0.0, 0.0 }, { 0.0, 0.5, 0.0 }, { 0.3, 0.5, 0.4 }, { 0.0, -0.2, 0.0 } };   /* level; looking down; turned, down and rolled; up */
    TrackNodeLight light;
    make_file_tunnel(&light);
    int32_t cam[4][3], turned[4][3], other[4][3];
    const int32_t *at[4] = { cam[0], cam[1], cam[2], cam[3] };
    light_field_select(2);
    for (size_t v = 0; v < sizeof VIEW / sizeof *VIEW; v++) {
        seen(ROAD, EYE, VIEW[v][0], VIEW[v][1], VIEW[v][2], cam);
        CHECK_EQ_INT(light_field_road(&light, ROAD, at), 1);
        for (int i = 0; i < 4; i++) memcpy(turned[i], ROAD[3 - i], sizeof turned[i]);   /* the corners the other way round */
        seen(turned, EYE, VIEW[v][0], VIEW[v][1], VIEW[v][2], other);
        CHECK_EQ_INT(light_field_road(&light, turned, (const int32_t *[4]){ other[0], other[1], other[2], other[3] }), 1);
        seen(ROOF, EYE, VIEW[v][0], VIEW[v][1], VIEW[v][2], cam);
        CHECK_EQ_INT(light_field_road(&light, ROOF, at), 0);
        seen(SIDE, EYE, VIEW[v][0], VIEW[v][1], VIEW[v][2], cam);
        CHECK_EQ_INT(light_field_road(&light, SIDE, at), 0);
    }
    light_field_select(1);
    CHECK_EQ_INT(light_field_road(&light, SIDE, at), -1);   /* the old light keeps its own rule */
    track_node_light_free(&light);
}

/* walls over 100 take every tunnel byte down for headroom the tunnel's tables give back: what stands is drawn with the road's, so it gets it back here */
static void test_engine_2_walls_over_100_leave_what_stands_alone(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.wall_percent = light.wall_peak = 100;
    track_node_light_set_time_mean(1.0f);
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    memset(ground, 0, sizeof ground);
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) ground[3 * TRACK_NODE_LIGHT_POINTS + p][0] = p < 6 ? (float)(2 * p) : -(float)(2 * (p - 5));
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    light_field_select(2);
    light_field_set_lamps(&none, (const float(*)[2])ground);
    const uint8_t inside = light_field_standing(&light, 3, NULL, 9.0, 0.0, light_field_object_node(&light, 3, NULL));
    const uint8_t beside = light_field_standing(&light, 3, NULL, 0.0, 63.0, light_field_object_node(&light, 3, NULL));
    light.wall_percent = 150;
    const uint8_t inside_at = light_field_standing(&light, 3, NULL, 9.0, 0.0, light_field_object_node(&light, 3, NULL));
    const uint8_t beside_at = light_field_standing(&light, 3, NULL, 0.0, 63.0, light_field_object_node(&light, 3, NULL));
    CHECK(inside > 0 && beside > 0);
    CHECK_EQ_INT(inside_at, inside);
    CHECK_EQ_INT(beside_at, beside);
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

/* a mouth's piece with an open end is drawn with the road's tables: its corners on the tunnel's node are read without the headroom the tunnel's bytes keep */
static void test_engine_2_walls_over_100_leave_an_open_piece_alone(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.wall_percent = light.wall_peak = 100;
    track_node_light_set_time_mean(1.0f);
    light_field_select(2);
    uint8_t at_100[TRACK_NODE_LIGHT_POINTS];
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) at_100[p] = light_field_at_xz(&light, 3, p, NULL);
    light.wall_percent = light.wall_peak = 150;
    CHECK(light_field_at_xz(&light, 3, 3, NULL) < at_100[3]);   /* the tunnel's own polygons: down, their tables give it back */
    TrackNodeLight plain;
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) CHECK_EQ_INT(light_field_at_xz(light_field_open_view(&light, &plain), 3, p, NULL), at_100[p]);
    CHECK(light.wall_percent == 150);
    track_node_light_free(&light);
}

/* over full light a tunnel's bytes are down by what its tables hold; a mouth's open piece has the road's tables, so its corners on the tunnel's node are read whole, or it ends darker than the tunnel's piece it meets */
static void test_engine_2_over_full_light_an_open_piece_meets_the_tunnels(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    light.look_light = 150;
    light.tone[0].light = 150;
    light.wall_percent = light.wall_peak = 100;
    track_node_light_set_time_mean(1.0f);
    light_field_select(2);
    TrackNodeLight plain;
    const TrackNodeLight *const open = light_field_open_view(&light, &plain);
    int below_full = 0;
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
        const int tunnel = light_field_at_xz(&light, 3, p, NULL), road = light_field_at_xz(open, 3, p, NULL);
        const int want = tunnel * 3 / 2 > 255 ? 255 : tunnel * 3 / 2;
        CHECK(road >= want - 1 && road <= want + 1);
        below_full += tunnel > 0 && road < 255;
    }
    CHECK(below_full > 0);
    CHECK(light.look_light == 150.0);
    track_node_light_free(&light);
}

/* a mouth's half-open piece: its corners on the tunnel's node already hold the lamps in engine 2's sum, so the street lamps' pool must not add them there again */
static void test_engine_2_takes_no_pool_where_the_sum_holds_the_lamps(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    memset(ground, 0, sizeof ground);
    const LightFieldList list = { .count = 0, .nodes = NODES, .window = 2 };
    const uint32_t node[4] = { 0, 3, 3, 0 };   /* two corners in the open, two on a tunnel's node */
    float heat[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    light_field_select(2);
    light_field_pool_heat(&light, node, heat);
    CHECK(heat[1] == 0.5f && heat[2] == 0.5f);   /* no list of lamps: the sum has none */
    light_field_set_lamps(&list, (const float(*)[2])ground);
    light_field_pool_heat(&light, node, heat);
    CHECK(heat[0] == 0.5f && heat[3] == 0.5f);   /* the open road: the pool is its only lamp light */
    CHECK(heat[1] == 0.0f && heat[2] == 0.0f);
    float old[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    light_field_select(1);
    light_field_pool_heat(&light, node, old);
    CHECK(old[0] == 0.5f && old[1] == 0.5f && old[2] == 0.5f && old[3] == 0.5f);
    light_field_set_lamps(NULL, NULL);
    track_node_light_free(&light);
}

/* engine 2: the car reads the row where it stands, as the road is drawn: either side alike, past the road's edge too, and from one node to the next with no step */
static void test_engine_2_shades_a_car_by_its_place(void)
{
    TrackNodeLight light;
    make_file_tunnel(&light);
    static float ground[NODES * TRACK_NODE_LIGHT_POINTS][2];
    static const float ACROSS[TRACK_NODE_LIGHT_POINTS] = { 0, 5, 12, 12, 12, 42, -5, -12, -12, -12, -60 };   /* the edges at 5 m, the walls' feet at 12 m */
    for (int i = 0; i < NODES * TRACK_NODE_LIGHT_POINTS; i++) ground[i][0] = ACROSS[i % TRACK_NODE_LIGHT_POINTS], ground[i][1] = 6.0f * (float)(i / TRACK_NODE_LIGHT_POINTS);
    LightFieldList none = { .count = 0, .nodes = NODES, .window = 4 };
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) light.data[0 * TRACK_NODE_LIGHT_POINTS + p] = light.data[1 * TRACK_NODE_LIGHT_POINTS + p] = light.data[2 * TRACK_NODE_LIGHT_POINTS + p] = 255;
    uint8_t *const row = light.data + 1 * TRACK_NODE_LIGHT_POINTS;
    float lane = -1.0f;
    light.car_row = 1;
    light_field_set_lamps(&none, (const float(*)[2])ground);
    light_field_select(1);
    CHECK_EQ_INT(light_field_car_lane(&light, 1, (double[]){ 0, 6 }, &lane), 0);   /* the old light: as it was */
    CHECK(lane == -1.0f);
    light_field_select(2);
    for (int side = -1; side <= 1; side += 2) {
        const int edge = side > 0 ? 1 : 6, foot = side > 0 ? 2 : 7;
        row[edge] = 100;
        CHECK_EQ_INT(light_field_car_lane(&light, 1, (double[]){ side * 5.0, 6 }, &lane), 1);
        CHECK(fabsf(lane - 100.0f / 255.0f) < 1e-3f);   /* on the edge: the edge's shade, left and right */
        CHECK(light_field_car_lane(&light, 0, (double[]){ side * 5.0, 3 }, &lane) && fabsf(lane - 177.5f / 255.0f) < 1e-3f);   /* half way to the next node: half way to its light */
        CHECK(light_field_car_lane(&light, 1, (double[]){ side * 5.0, 9 }, &lane) && fabsf(lane - 100.0f / 255.0f) < 1e-3f);   /* the next is a tunnel's: its row is not mixed in */
        CHECK(light_field_car_lane(&light, 1, (double[]){ side * 5.0, 3 }, &lane) && fabsf(lane - 177.5f / 255.0f) < 1e-3f);   /* and behind the node */
        CHECK(light_field_car_lane(&light, 1, (double[]){ 0, 6 }, &lane) && lane == 1.0f);
        row[edge] = 255, row[foot] = 135;   /* a wall's shade on the ground beside the road */
        CHECK(light_field_car_lane(&light, 1, (double[]){ side * 8.5, 6 }, &lane) && fabsf(lane - 195.0f / 255.0f) < 1e-3f);
        CHECK(light_field_car_lane(&light, 1, (double[]){ side * 20.0, 6 }, &lane) && fabsf(lane - 135.0f / 255.0f) < 1e-3f);   /* past the foot: the foot's */
        row[foot] = 255;
    }
    CHECK_EQ_INT(light_field_car_lane(&light, 3, (double[]){ 0, 18 }, &lane), 1);   /* a file's tunnel: its row */
    light.open_tunnel = 0;   /* a made tunnel (an imported track): its look has the road's mean in it, so the lane is the difference across alone, which light_field_lane gives */
    lane = -1.0f;
    CHECK_EQ_INT(light_field_car_lane(&light, 3, (double[]){ 0, 18 }, &lane), 0);
    CHECK(lane == -1.0f);
    CHECK_EQ_INT(light_field_car_lane(&light, 0, (double[]){ 0, 0 }, &lane), 1);   /* its open road: by place */
    light.open_tunnel = 1;
    light_field_set_lamps(NULL, NULL);
    CHECK_EQ_INT(light_field_car_lane(&light, 1, (double[]){ 0, 6 }, &lane), 0);   /* places not known */
    light_field_select(1);
    track_node_light_free(&light);
}

/* a tunnel's lamps stand over the road: where the walls are far apart their place (the middle of the lit strips) is out of a car's reach, and engine 2 still
 * gives the car their light as it passes each one; the road's own pools, a street lamp and engine 1 go by the true distance */
static void test_engine_2_lights_a_car_under_a_wide_tunnels_lamps(void)
{
    TrackNodeLight light;
    make_light(&light);
    TrackNodeLightLamp lamp = { .node = 2, .x = 18.0f, .z = 0.0f, .reach = 12.0f, .rgb = { 1, 1, 1 }, .tunnel = 1, .along = { 0.0f, 1.0f }, .reach_along = 8.0f };
    light.lamps = &lamp, light.lamp_n = 1, light.lamp_reach_nodes = 4, light.lamp_placed = 1;
    float beside[3] = { 0.5f, 0.5f, 0.5f }, between[3] = { 0.5f, 0.5f, 0.5f }, old[3] = { 0.5f, 0.5f, 0.5f };
    light_field_select(1);
    CHECK(!light_field_lamp_car(&light, 2, 0.0, 0.0, old) && old[0] == 0.5f);
    light_field_select(2);
    CHECK(light_field_lamp_car(&light, 2, 0.0, 0.0, beside) && beside[0] > 0.5f);   /* level with the lamp */
    light_field_lamp_car(&light, 2, 0.0, 7.0, between);
    CHECK(between[0] < beside[0]);   /* past it: the light comes and goes */
    float rgb[3];
    const int only[1] = { 0 };
    CHECK(light_field_lamp_at(&light, only, 1, 0.0, 0.0, rgb) == 0.0f);   /* the road's pool is not wider */
    /* a lamp already near: as with the old light */
    lamp.x = 5.0f;
    float near_2[3] = { 0.5f, 0.5f, 0.5f }, near_1[3] = { 0.5f, 0.5f, 0.5f };
    light_field_lamp_car(&light, 2, 0.0, 2.0, near_2);
    light_field_select(1);
    light_field_lamp_car(&light, 2, 0.0, 2.0, near_1);
    CHECK(near_1[0] > 0.5f && memcmp(near_1, near_2, sizeof near_1) == 0);
    /* a street lamp as far off gives nothing */
    light_field_select(2);
    lamp.x = 18.0f, lamp.tunnel = 0;
    float street[3] = { 0.5f, 0.5f, 0.5f };
    CHECK(!light_field_lamp_car(&light, 2, 0.0, 0.0, street) && street[0] == 0.5f);
    light_field_select(1);
    light.lamps = NULL, light.lamp_n = 0;
    track_node_light_free(&light);
}

int main(void)
{
    test_the_engine_asked_for();
    test_both_engines_answer_alike();
    test_engine_2_lights_a_car_under_a_wide_tunnels_lamps();
    test_engine_2_gives_a_files_tunnel_its_fill();
    test_engine_2_lights_a_dark_tunnel_only_at_its_lamps();
    test_engine_2_draws_a_tunnel_with_one_look();
    test_a_mouths_view_leaves_the_frames_alone();
    test_engine_2_an_open_air_lamp_reaches_two_nodes_in();
    test_engine_2_says_the_hue_of_a_tunnels_light();
    test_engine_2_adds_the_headlights_to_the_sum();
    test_engine_2_says_a_polygons_two_colours();
    test_engine_2_the_headlights_patch_is_smaller_in_a_lit_tunnel();
    test_engine_2_the_headlights_at_night_are_the_open_roads();
    test_engine_2_the_headlights_at_dawn_stop_at_the_open_roads_light();
    test_engine_2_the_dusk_comes_into_a_tunnel_in_its_colour();
    test_engine_2_a_mouths_steps_fade_into_the_tunnels_colour();
    test_engine_2_a_mouths_first_node_has_the_open_roads_colour();
    test_engine_2_lights_the_shade_of_the_open_road();
    test_engine_2_shades_a_car_by_its_place();
    test_engine_2_leaves_what_stands_outside_the_road_in_the_old_light();
    test_engine_2_says_road_or_wall_by_the_world();
    test_engine_2_walls_over_100_leave_what_stands_alone();
    test_engine_2_walls_over_100_leave_an_open_piece_alone();
    test_engine_2_takes_no_pool_where_the_sum_holds_the_lamps();
    test_engine_2_over_full_light_an_open_piece_meets_the_tunnels();
    return TEST_REPORT();
}
