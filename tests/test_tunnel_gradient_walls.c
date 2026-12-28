/* A tunnel mouth's gradient on a file tunnel's walls (track_node_light.h): the walls' share over the road grades with the step like the light, so a wall on a
 * step is never lighter than the open wall just outside and never brightens going in; the tunnel's own nodes keep the whole share. No game or CD data. */
#include "game/race/track_node_light.h"
#include "test.h"

#include <string.h>

enum { N = 24, FIRST = 4, ROW = 250, WALL_POINT = 3, ROAD_POINT = 0 };

static uint8_t rows[N * TRACK_NODE_LIGHT_POINTS];
static uint8_t marks[N], ids[N];
static uint16_t mask[N];

/* a file's tunnel from node FIRST to the end with `steps` gradient steps at its first mouth, every row byte ROW */
static TrackNodeLight tunnel_with_gradient(int steps, int walls_word)
{
    memset(rows, ROW, sizeof rows);
    memset(marks, 0, sizeof marks);
    memset(ids, 0, sizeof ids);
    for (int n = FIRST; n < N; n++) marks[n] = 1;
    for (int n = 0; n < N; n++) mask[n] = 0x7ff;
    TrackNodeLight light = { .data = rows, .nodes = N, .tunnel = marks, .tone_id = ids, .tone_mask = mask, .tone_count = steps, .open_tunnel = 1, .wall_percent = walls_word };
    for (int d = 0; d < steps; d++) {
        light.tone[d].look = 2;
        light.tone[d].blend = (uint8_t)((d + 1) * 100 / (steps + 1));
        ids[FIRST + d] = (uint8_t)(d + 1);
    }
    return light;
}

/* what a surface shows over the same surface outside: its byte over the row's, times the light of the look (part of the way on a step, as the step's tables) and the gain the tables give back */
static float shown(const TrackNodeLight *light, int node, int point, float look)
{
    const int id = light->tone_id[node];
    const float f = id > 0 ? (float)light->tone[id - 1].blend / 100.0f : 1.0f;
    return (float)track_node_light_at(light, (uint32_t)node, point) / (float)ROW * (1.0f + (look - 1.0f) * f) * track_node_light_wall_gain(light);
}

static const float ROUNDING = 1.5f / 250.0f * 1.3f;   /* a byte and a half */

/* looks up to 70 %, the default walls (128 %): never over the wall outside, never brighter going in */
static void test_the_walls_never_brighten_going_in(void)
{
    for (int percent = 30; percent <= 70; percent += 5)
        for (int steps = 1; steps <= 8; steps++) {
            const float look = (float)percent / 100.0f;
            const TrackNodeLight light = tunnel_with_gradient(steps, 0);
            float before = 1.0f;
            for (int node = FIRST; node <= FIRST + steps; node++) {
                const float wall = shown(&light, node, WALL_POINT, look);
                CHECK(wall <= before + ROUNDING);
                before = wall;
            }
        }
}

/* any look: a step's walls lie between the open wall's light and the tunnel's own */
static void test_the_walls_on_a_step_stay_between_outside_and_the_tunnel(void)
{
    for (int percent = 30; percent <= 100; percent += 5)
        for (int steps = 1; steps <= 8; steps++) {
            const float look = (float)percent / 100.0f;
            const TrackNodeLight light = tunnel_with_gradient(steps, 0);
            const float inside = shown(&light, N - 2, WALL_POINT, look);
            const float top = inside > 1.0f ? inside : 1.0f;
            for (int node = FIRST; node < FIRST + steps; node++) CHECK(shown(&light, node, WALL_POINT, look) <= top + ROUNDING);
        }
}

/* the road grades as before, and a tunnel's own nodes show the look's light (the walls word is given to the wall polygons as they are drawn, not to the bytes) */
static void test_the_road_and_the_tunnels_own_nodes_are_untouched(void)
{
    for (int steps = 1; steps <= 8; steps++) {
        const TrackNodeLight light = tunnel_with_gradient(steps, 0);
        for (int node = FIRST; node <= FIRST + steps; node++) {
            const int id = light.tone_id[node];
            const float f = id > 0 ? (float)light.tone[id - 1].blend / 100.0f : 1.0f;
            const float road = shown(&light, node, ROAD_POINT, 0.5f);
            CHECK(road > 1.0f - 0.5f * f - ROUNDING && road < 1.0f - 0.5f * f + ROUNDING);
        }
        const float inside = shown(&light, N - 2, WALL_POINT, 1.0f);
        CHECK(inside > 1.0f - ROUNDING && inside < 1.0f + ROUNDING);
    }
}

int main(void)
{
    test_the_walls_never_brighten_going_in();
    test_the_walls_on_a_step_stay_between_outside_and_the_tunnel();
    test_the_road_and_the_tunnels_own_nodes_are_untouched();
    return TEST_REPORT();
}
