/* The television cameras (tv_camera.h) on made-up roads: a straight one and a right-hand curve, six metres a node. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game/race/tv_camera.h"
#include "test.h"

#define M 65536.0
#define TURN 6.28318530717958647692

typedef struct {
    int curve;    /* 14-bit heading a node turns, positive to the right */
    int tunnel;
} Road;

static TriNode road_node(const void *road, int32_t n)
{
    const Road *r = road;
    TriNode t;
    memset(&t, 0, sizeof t);
    double x = 0, z = 0;
    for (int i = 0; i < abs(n); i++) {
        const double h = (n < 0 ? -i - 1 : i) * r->curve / 16384.0 * TURN;
        x += (n < 0 ? -6 : 6) * sin(h), z += (n < 0 ? -6 : 6) * cos(h);
    }
    t.position.x = (int32_t)(x * M), t.position.z = (int32_t)(z * M);
    t.orientation = (int16_t)((n * r->curve) & 0x3fff);
    t.property = r->tunnel ? 4 : 0;
    return t;
}

static TvTarget car_on(const Road *r, int32_t node)
{
    const TriNode t = road_node(r, node);
    return (TvTarget){ t.position.x, t.position.y, t.position.z, node };
}

static TvCamera shot_of(const Road *r, TvShot shot, int32_t node, int32_t tick)
{
    return tv_camera_at(road_node, r, shot, car_on(r, node), tick);
}

/* the camera in metres from road node `node`: `side` to the right, `ahead` along it, `up` */
static void seen_from(const Road *r, const TvCamera *c, int32_t node, double *side, double *ahead, double *up)
{
    const TriNode t = road_node(r, node);
    const double h = t.orientation / 16384.0 * TURN;
    const double dx = (c->position[0] - t.position.x) / M, dz = (c->position[2] - t.position.z) / M;
    *side = dx * cos(h) - dz * sin(h);
    *ahead = dx * sin(h) + dz * cos(h);
    *up = (c->position[1] - t.position.y) / M;
}

/* the cosine between where the camera looks and where the car is, on the ground */
static double aimed(const Road *r, const TvCamera *c, int32_t node)
{
    const TvTarget car = car_on(r, node);
    const double dx = (car.x - c->position[0]) / M, dz = (car.z - c->position[2]) / M;
    const double yaw = c->yaw / 16777216.0 * TURN;
    return (dx * sin(yaw) + dz * cos(yaw)) / sqrt(dx * dx + dz * dz);
}

static void test_post_stands_outside_the_curve(void)
{
    const Road right = { 60, 0 }, left = { -60, 0 };
    double side, ahead, up;
    TvCamera c = shot_of(&right, TV_SHOT_PAN, 30, 0);
    seen_from(&right, &c, c.node, &side, &ahead, &up);
    CHECK(side < -7 && side > -12);
    CHECK(up > 1 && up <= 6);
    c = shot_of(&left, TV_SHOT_PAN, 30, 0);
    seen_from(&left, &c, c.node, &side, &ahead, &up);
    CHECK(side > 7 && side < 12);
}

static void test_post_turns_and_zooms_after_the_car(void)
{
    const Road straight = { 0, 0 };
    const TvCamera far = shot_of(&straight, TV_SHOT_PAN, 17, 0), near = shot_of(&straight, TV_SHOT_PAN, 38, 0);
    CHECK_EQ_INT(memcmp(far.position, near.position, sizeof far.position), 0);
    CHECK(far.yaw != near.yaw);
    CHECK(far.fov < near.fov);
    CHECK(far.fov >= 25 && near.fov <= 60);
    CHECK(aimed(&straight, &far, 17) > 0.999 && aimed(&straight, &near, 38) > 0.999);
    CHECK(far.pitch < 0x100000 || far.pitch > 0xf00000);
}

static void test_fixed_post_holds_its_frame(void)
{
    const Road straight = { 0, 0 };
    const TvCamera a = shot_of(&straight, TV_SHOT_FIXED, 17, 0), b = shot_of(&straight, TV_SHOT_FIXED, 38, 500);
    CHECK_EQ_INT(memcmp(&a, &b, sizeof a), 0);
    /* and the car is in the frame down the whole stretch, until it drives out past the camera */
    for (int32_t n = 15; n < 52; n++) {
        const TvCamera c = shot_of(&straight, TV_SHOT_FIXED, n, 0);
        CHECK_EQ_INT(memcmp(&a, &c, sizeof a), 0);
        CHECK(aimed(&straight, &c, n) > cos(c.fov / 2 * TURN / 360));
    }
}

static void test_helicopter_goes_with_the_car(void)
{
    const Road straight = { 0, 0 };
    double side, ahead, up;
    TvCamera c = shot_of(&straight, TV_SHOT_HELI_SIDE, 50, 0);
    seen_from(&straight, &c, 50, &side, &ahead, &up);
    CHECK(fabs(side) > 12 && fabs(ahead) < 6 && up > 5);
    CHECK(aimed(&straight, &c, 50) > 0.999);
    const TvCamera later = shot_of(&straight, TV_SHOT_HELI_SIDE, 51, 0);
    CHECK(fabs((later.position[2] - c.position[2]) / M - 6) < 0.01);
    c = shot_of(&straight, TV_SHOT_HELI_FRONT, 50, 0);
    seen_from(&straight, &c, 50, &side, &ahead, &up);
    CHECK(ahead > 10 && up > 4);
    CHECK(aimed(&straight, &c, 50) > 0.999);
}

static void test_in_a_tunnel_every_shot_is_a_low_post_inside(void)
{
    const Road tunnel = { 0, 1 };
    for (int s = 0; s < TV_SHOTS; s++) {
        const TvCamera c = shot_of(&tunnel, (TvShot)s, 50, 0);
        double side, ahead, up;
        seen_from(&tunnel, &c, c.node, &side, &ahead, &up);
        CHECK(fabs(side) <= 3 && up <= 3 && up > 1);
    }
}

static void test_auto_prefers_posts_on_circuits_and_the_helicopter_on_stages(void)
{
    int circuit[TV_SHOTS + 1] = { 0 }, stage[TV_SHOTS + 1] = { 0 };
    for (int32_t n = 0; n < 4000; n++) circuit[tv_camera_auto(1, n)]++, stage[tv_camera_auto(0, n)]++;
    CHECK_EQ_INT(circuit[TV_SHOTS] + stage[TV_SHOTS], 0);
    CHECK(circuit[TV_SHOT_PAN] + circuit[TV_SHOT_FIXED] > 2400);
    CHECK(stage[TV_SHOT_HELI_SIDE] + stage[TV_SHOT_HELI_FRONT] > 2400);
    for (int s = 0; s < TV_SHOTS; s++) CHECK(circuit[s] + stage[s] > 0);
    /* a shot lasts the whole stretch of its post: a cut only where the post changes */
    const Road straight = { 0, 0 };
    TvShot shot = tv_camera_auto(1, 0);
    int32_t post = shot_of(&straight, TV_SHOT_PAN, 0, 0).node;
    for (int32_t n = 1; n < 1000; n++) {
        const int32_t p = shot_of(&straight, TV_SHOT_PAN, n, 0).node;
        if (p == post) CHECK_EQ_INT(tv_camera_auto(1, n), shot);
        post = p, shot = tv_camera_auto(1, n);
    }
}

int main(void)
{
    test_post_stands_outside_the_curve();
    test_post_turns_and_zooms_after_the_car();
    test_fixed_post_holds_its_frame();
    test_helicopter_goes_with_the_car();
    test_in_a_tunnel_every_shot_is_a_low_post_inside();
    test_auto_prefers_posts_on_circuits_and_the_helicopter_on_stages();
    return TEST_REPORT();
}
