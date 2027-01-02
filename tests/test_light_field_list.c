/* port (the new light): the list of fixed point lights (light_field_list.h), from made-up lamps and lines */
#include "game/race/light_field_list.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { NODES = 40 };

static TrackLightTweaks file;
static TrackNodeLight light;

/* the light the game has after a track light file of `lines` (NULL ends), its lamps placed at x = 10 * node */
static void read_lines(const char *const *lines, int ring)
{
    memset(&file, 0, sizeof file);
    for (; *lines != NULL; lines++) CHECK(track_light_tweak_line(*lines, NODES, &file));
    int bad = 0;
    CHECK(track_light_tweaks_finish(&file, 1, &bad));
    track_node_light_free(&light);
    light.nodes = NODES;
    light.data = calloc(NODES, TRACK_NODE_LIGHT_POINTS);
    CHECK(light.data != NULL);
    track_light_apply(&file, &light, 1, ring);
    for (int i = 0; i < light.lamp_n; i++) light.lamps[i].x = 10.0f * (float)light.lamps[i].node, light.lamps[i].z = 0.0f, light.lamps[i].reach *= 10.0f;
}

static LightFieldList make(const TunnelLamp *tunnel, size_t n, int ring)
{
    const LightFieldSources s = { NODES, ring, light.lamps, light.lamp_n, light.lamp_reach_nodes, tunnel, n, &file, 3.0f };
    LightFieldList list;
    CHECK(light_field_list_make(&s, &list));
    return list;
}

static float at(const LightFieldList *list, uint32_t node, float x, float z, float base, int channel)
{
    float rgb[3] = { base, base, base };
    light_field_list_add(list, node, x, z, 1.0f, rgb);
    return rgb[channel];
}

static int near_to(float a, float b) { return a > b - 0.01f && a < b + 0.01f; }

/* a `lamp` line in the dark: full colour under it, a quarter at half its reach, nothing at its reach; over a lit point it takes only the room left */
static void test_a_lamp_line(void)
{
    static const char *const LINES[] = { "lamp 4 50 ff0000 2", NULL };
    read_lines(LINES, 0);
    LightFieldList list = make(NULL, 0, 0);
    CHECK_EQ_INT(list.count, 1);
    CHECK(near_to(list.point[0].strength, 0.5f) && near_to(list.point[0].colour[0], 1.0f) && near_to(list.point[0].reach, 20.0f));
    CHECK(near_to(at(&list, 4, 40, 0, 0.0f, 0), 0.5f));
    CHECK(near_to(at(&list, 4, 40, 0, 0.0f, 2), 0.0f));
    CHECK(near_to(at(&list, 5, 50, 0, 0.0f, 0), 0.125f));
    CHECK(near_to(at(&list, 6, 60, 0, 0.0f, 0), 0.0f));
    CHECK(near_to(at(&list, 4, 40, 0, 0.6f, 0), 0.8f));
    CHECK(near_to(at(&list, 4, 40, 0, 1.0f, 0), 1.0f));
    light_field_list_free(&list);
    CHECK_EQ_INT(list.count, 0);
}

/* a lamp in the open air reaches a tunnel's point only as far as the sky does (the mouth's fade); a tunnel's own lamp is not held back */
static void test_an_open_air_lamp_enters_by_the_mouth(void)
{
    static const char *const LINES[] = { "lamp 4 100 ff0000 2", NULL };
    read_lines(LINES, 0);
    LightFieldList list = make(NULL, 0, 0);
    float rgb[3] = { 0, 0, 0 };
    light_field_list_add(&list, 4, 40, 0, 0.5f, rgb);
    CHECK(near_to(rgb[0], 0.5f));
    rgb[0] = 0.0f;
    light_field_list_add(&list, 4, 40, 0, 0.0f, rgb);
    CHECK(near_to(rgb[0], 0.0f));
    list.point[0].tunnel = 1;
    rgb[0] = 0.0f;
    light_field_list_add(&list, 4, 40, 0, 0.0f, rgb);
    CHECK(near_to(rgb[0], 1.0f));
    light_field_list_free(&list);
}

/* a `lamp ... inside` line stands under the roof: its light is not cut at the mouth */
static void test_an_inside_lamp_is_taken_whole(void)
{
    static const char *const LINES[] = { "lamp 4 100 ff0000 2 inside", NULL };
    read_lines(LINES, 0);
    LightFieldList list = make(NULL, 0, 0);
    float rgb[3] = { 0, 0, 0 };
    light_field_list_add(&list, 4, 40, 0, 0.0f, rgb);
    CHECK(near_to(rgb[0], 1.0f));
    light_field_list_free(&list);
    memset(&file, 0, sizeof file);
    CHECK(!track_light_tweak_line("lamp 4 100 inside 8", NODES, &file));   /* the last word */
    CHECK(!track_light_tweak_line("lamp 4 100 inside inside", NODES, &file));
}

/* two lamps: the sum is the same in either order and never passes full light */
static void test_two_lamps(void)
{
    static const char *const ONE[] = { "lamp 4 50 2", "lamp 5 60 2", NULL };
    static const char *const OTHER[] = { "lamp 5 60 2", "lamp 4 50 2", NULL };
    static const char *const HOT[] = { "lamp 4 900 2", "lamp 4 900 2", NULL };
    read_lines(ONE, 0);
    LightFieldList a = make(NULL, 0, 0);
    read_lines(OTHER, 0);
    LightFieldList b = make(NULL, 0, 0);
    CHECK(near_to(at(&a, 4, 45, 0, 0.2f, 0), at(&b, 4, 45, 0, 0.2f, 0)));
    CHECK(at(&a, 4, 45, 0, 0.2f, 0) > at(&a, 4, 45, 0, 0.0f, 0));
    light_field_list_free(&a), light_field_list_free(&b);
    read_lines(HOT, 0);
    LightFieldList c = make(NULL, 0, 0);
    CHECK(near_to(at(&c, 4, 40, 0, 0.0f, 0), 1.0f));
    light_field_list_free(&c);
}

/* a circuit's last node lights the first; an open road's does not */
static void test_the_start(void)
{
    static const char *const LINES[] = { "lamp 39 100 2", NULL };
    for (int ring = 0; ring < 2; ring++) {
        read_lines(LINES, ring);
        LightFieldList list = make(NULL, 0, ring);
        CHECK((at(&list, 0, 390, 0, 0.0f, 0) > 0.9f) == (ring == 1));   /* the test puts the point by the lamp */
        CHECK(at(&list, 39, 390, 0, 0.0f, 0) > 0.9f);
        light_field_list_free(&list);
    }
}

static const TunnelLamp TUNNEL[2] = { { 10, 100, 0, 6, { 1, 0 } }, { 12, 112, 0, 6, { 1, 0 } } };

/* the textures' lamps with no line: amber, 1.8 nodes across the road and 1.3 along it */
static void test_tunnel_lamps(void)
{
    static const char *const NONE[] = { NULL };
    read_lines(NONE, 0);
    LightFieldList list = make(TUNNEL, 2, 0);
    CHECK_EQ_INT(list.count, 2);
    CHECK_EQ_INT(list.point[0].tunnel, 1);
    CHECK(near_to(list.point[0].strength, 3.0f) && near_to(list.point[0].colour[1], 0.82f));
    CHECK(near_to(list.point[0].reach, 1.8f * 6) && near_to(list.point[0].reach_along, 1.3f * 6));
    CHECK(at(&list, 10, 100, 9, 0.0f, 0) > 0.0f);             /* 9 m across: in reach */
    CHECK(near_to(at(&list, 10, 91, 0, 0.0f, 0), 0.0f));      /* 9 m back along the road: past it */
    light_field_list_free(&list);
}

/* `tunnel_lamp`: Lamps % scales or drops them, its colour and Reach replace the code's */
static void test_the_tunnel_lamp_lines(void)
{
    static const char *const OFF[] = { "tunnel_lamp 0", NULL };
    static const char *const HALF[] = { "tunnel_lamp 50 0000ff 3", NULL };
    static const char *const ONE_ZONE[] = { "tunnel_lamp 12 13 0", NULL };
    read_lines(OFF, 0);
    LightFieldList off = make(TUNNEL, 2, 0);
    CHECK_EQ_INT(off.count, 0);
    read_lines(HALF, 0);
    LightFieldList half = make(TUNNEL, 2, 0);
    CHECK(half.count == 2 && near_to(half.point[0].strength, 1.5f) && near_to(half.point[0].reach, 18.0f) && near_to(half.point[0].colour[0], 0.0f) && near_to(half.point[0].colour[2], 1.0f));
    read_lines(ONE_ZONE, 0);
    LightFieldList zone = make(TUNNEL, 2, 0);
    CHECK(zone.count == 1 && zone.point[0].node == 10);
    light_field_list_free(&off), light_field_list_free(&half), light_field_list_free(&zone);
}

/* a dark tunnel (its lamps at 0) with `lamp` lines placed by hand is lit only there; the game's own list may hold tunnel entries already, which are not counted twice */
static void test_a_tunnel_lit_by_hand(void)
{
    static const char *const LINES[] = { "tunnel_lamp 0", "lamp 11 100 1", NULL };
    read_lines(LINES, 0);
    LightFieldList list = make(TUNNEL, 2, 0);
    CHECK_EQ_INT(list.count, 1);
    CHECK(at(&list, 11, 110, 0, 0.0f, 0) > 0.9f);
    CHECK(near_to(at(&list, 10, 100, 0, 0.0f, 0), 0.0f));
    light_field_list_free(&list);
    light.lamps[0].tunnel = 1;
    list = make(NULL, 0, 0);
    CHECK_EQ_INT(list.count, 0);
    light_field_list_free(&list);
}

/* both kinds in one list, by node */
static void test_one_list(void)
{
    static const char *const LINES[] = { "lamp 30 100", "lamp 11 100", NULL };
    read_lines(LINES, 0);
    LightFieldList list = make(TUNNEL, 2, 0);
    CHECK_EQ_INT(list.count, 4);
    for (int i = 1; i < list.count; i++) CHECK(list.point[i - 1].node <= list.point[i].node);
    light_field_list_free(&list);
}

/* a strong lamp is brighter, not whiter: its colour is kept however near */
static void test_a_strong_lamp_keeps_its_colour(void)
{
    LightFieldPoint amber = { .node = 1, .colour = { 1.0f, 0.5f, 0.25f }, .strength = 3.0f, .reach = 30.0f, .tunnel = 1 };
    const LightFieldList list = { .point = &amber, .count = 1, .nodes = 8, .window = 4 };
    float light[3] = { 0.0f, 0.0f, 0.0f };
    light_field_list_add(&list, 1, 0.0f, 0.0f, 1.0f, light);
    CHECK(light[0] == 1.0f && light[1] == 0.5f && light[2] == 0.25f);
}

int main(void)
{
    test_a_lamp_line();
    test_an_open_air_lamp_enters_by_the_mouth();
    test_an_inside_lamp_is_taken_whole();
    test_two_lamps();
    test_the_start();
    test_tunnel_lamps();
    test_the_tunnel_lamp_lines();
    test_a_tunnel_lit_by_hand();
    test_one_list();
    track_node_light_free(&light);
    test_a_strong_lamp_keeps_its_colour();
    return TEST_REPORT();
}
