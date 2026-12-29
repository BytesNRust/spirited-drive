/* The light engine's seam (light_field.h) on made-up rows: the engine asked for, and phase 0's promise that engine 2 answers exactly as the
 * old light does. No game or CD data. */
#include "game/race/light_field.h"
#include "game/race/psx_lgt.h"
#include "test.h"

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

int main(void)
{
    test_the_engine_asked_for();
    test_both_engines_answer_alike();
    return TEST_REPORT();
}
