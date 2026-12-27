/* The television cameras (tv_camera.h) on made-up roads: a straight one and a right-hand curve, six metres a node. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game/race/race_replay_seek.h"
#include "game/race/race_view_pick.h"
#include "game/sys/key_codes.h"
#include "game/sys/menu_key.h"
#include "game/race/replay_panel.h"
#include "game/race/tv_camera.h"
#include "game/race/tv_sight.h"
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

/* the terrain of the made-up road: its rows' points at these metres from the middle (chain 1 to the right, 2 to the left), flat but for a wall */
static const double ACROSS[5] = { 3, 7, 8, 12, 40 };

typedef struct {
    const Road *road;
    double wall_right, wall_left;   /* the height of the ground from 8 m out, each side */
} Ground;

static int ground_segment(const void *ctx, int32_t index, TrackSegment *out)
{
    const Ground *g = ctx;
    memset(out, 0, sizeof *out);
    for (int row = 0; row < TRACK_SEGMENT_ROWS; row++) {
        const TriNode t = road_node(g->road, index * TRACK_SEGMENT_ROWS + row);
        const double h = t.orientation / 16384.0 * TURN;
        for (int i = 0; i < TRACK_ROW_POINTS; i++) {
            const int right = i >= 1 && i <= 5;
            const double out_to = i == 0 ? 0 : ACROSS[(i - 1) % 5], side = right ? out_to : -out_to;
            const double up = out_to >= 8 ? (right ? g->wall_right : g->wall_left) : 0;
            out->rows[row][i] = (TrackPoint){ t.position.x + (int32_t)(cos(h) * side * M), (int32_t)(up * M),
                                              t.position.z - (int32_t)(sin(h) * side * M) };
        }
    }
    return 1;
}

static TvTarget car_on(const Road *r, int32_t node)
{
    const TriNode t = road_node(r, node);
    return (TvTarget){ t.position.x, t.position.y, t.position.z, node, 0, 0 };
}

static TvCamera shot_of(const Road *r, TvShot shot, int32_t node, int32_t tick)
{
    return tv_camera_at(road_node, r, NULL, shot, car_on(r, node), tick);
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
    CHECK(aimed(&straight, &c, 50) > 0.995);
    const TvCamera later = shot_of(&straight, TV_SHOT_HELI_SIDE, 51, 0);
    CHECK(fabs((later.position[2] - c.position[2]) / M - 6) < 0.01);
    c = shot_of(&straight, TV_SHOT_HELI_FRONT, 50, 0);
    seen_from(&straight, &c, 50, &side, &ahead, &up);
    CHECK(ahead > 10 && up > 4);
    CHECK(aimed(&straight, &c, 50) > 0.995);
}

/* how far off over the ground, how high, and which way round from the road's heading (radians) the helicopter is */
static void heli_at(const Road *r, TvShot shot, int32_t node, int32_t tick, double *away, double *up, double *round, int *fov)
{
    double side, ahead;
    const TvCamera c = shot_of(r, shot, node, tick);
    seen_from(r, &c, node, &side, &ahead, up);
    *away = sqrt(side * side + ahead * ahead);
    *round = atan2(side, ahead);
    *fov = c.fov;
}

/* each stretch has its own distance, the same all along it; far off the lens closes in and the helicopter is higher */
static void test_each_stretch_has_its_own_helicopter_distance(void)
{
    const Road straight = { 0, 0 };
    for (int front = 0; front <= 1; front++) {
        const TvShot shot = front ? TV_SHOT_HELI_FRONT : TV_SHOT_HELI_SIDE;
        const double least = front ? 17 : 15, most = front ? 35 : 26;
        double low = 1000, high = 0;
        int low_fov = 0, high_fov = 0;
        for (int k = 1; k < 100; k++) {
            const int32_t node = k * 40;   /* the post */
            double away, up, round, again, up2, round2;
            int fov, fov2;
            heli_at(&straight, shot, node, 0, &away, &up, &round, &fov);
            heli_at(&straight, shot, node + 9, 0, &again, &up2, &round2, &fov2);
            CHECK(fabs(away - again) < 0.05 && fov == fov2);
            CHECK(away > least - 0.05 && away < most + 0.05);
            CHECK(fabs((up - 0.6) / away - (front ? 6.5 / 17 : 8.0 / 15)) < 0.03);
            if (away < low) low = away, low_fov = fov;
            if (away > high) high = away, high_fov = fov;
        }
        CHECK(high - low > (most - least) * 0.8);
        CHECK(low_fov - high_fov >= 12);
        CHECK(low_fov <= 60 && high_fov >= 28);
    }
}

/* a news helicopter: it works its way round the car, breathes its zoom and is never quite steady, all of it gently */
static void test_the_helicopter_moves_like_a_news_one(void)
{
    const Road straight = { 0, 0 };
    for (int front = 0; front <= 1; front++) {
        const TvShot shot = front ? TV_SHOT_HELI_FRONT : TV_SHOT_HELI_SIDE;
        double least = 100, most = -100, last_round = 0, wobble = 0;
        int low_fov = 100, high_fov = 0, last_fov = 0, last_yaw = 0;
        for (int32_t tick = 0; tick < 64 * 120; tick++) {
            double away, up, round;
            int fov;
            heli_at(&straight, shot, 80, tick, &away, &up, &round, &fov);
            const TvCamera c = shot_of(&straight, shot, 80, tick);
            const int yaw = c.yaw;
            const int step = (int)(((uint32_t)(yaw - last_yaw) + 0x800000u) & 0xffffffu) - 0x800000;   /* round the circle */
            if (tick > 0) {
                CHECK(fabs(round - last_round) < 0.02);
                CHECK(abs(fov - last_fov) <= 1);
                CHECK(abs(step) < 46603);   /* under a degree a tick */
                const double turned = fabs(step / 46603.0);
                if (turned > wobble) wobble = turned;
            }
            last_round = round, last_fov = fov, last_yaw = yaw;
            if (round < least) least = round;
            if (round > most) most = round;
            if (fov < low_fov) low_fov = fov;
            if (fov > high_fov) high_fov = fov;
            CHECK(aimed(&straight, &c, 80) > 0.995);
        }
        CHECK(most - least > 0.6);
        CHECK(high_fov - low_fov >= 4);
        CHECK(wobble > 0.02);
    }
}

/* the car `metres` along the road from node 0, between two nodes as it is drawn between two race steps */
static TvTarget driven(const Road *r, double metres)
{
    const int32_t n = (int32_t)(metres / 6);
    const double f = metres / 6 - n;
    const TriNode a = road_node(r, n), b = road_node(r, n + 1);
    return (TvTarget){ a.position.x + (int32_t)((b.position.x - a.position.x) * f), 0, a.position.z + (int32_t)((b.position.z - a.position.z) * f), n, 0, 0 };
}

/* a screen of 60 frames a second against a race of 30 steps: the eye and the car's place in the picture move evenly, not one step held and the next doubled */
static void test_the_helicopter_does_not_shake_between_steps(void)
{
    const Road roads[] = { { 0, 0 }, { 100, 0 } };
    static const TvShot shots[] = { TV_SHOT_HELI_SIDE, TV_SHOT_HELI_FRONT };
    for (int r = 0; r < 2; r++)
        for (int s = 0; s < 2; s++) {
            double eye[2][2] = { { 0 } }, off[2] = { 0 }, worst_eye = 0, worst_car = 0;
            for (int frame = 0; frame < 60; frame++) {
                const double tick = 300 + frame / 2.0;
                const TvTarget car = driven(&roads[r], 490 + 1.333 * frame / 2.0);   /* 40 m/s, inside one post's stretch */
                const TvCamera c = tv_camera_at(road_node, &roads[r], NULL, shots[s], car, tick);
                const double x = c.position[0] / M, z = c.position[2] / M;
                const double yaw = c.yaw / 16777216.0 * TURN;
                const double aim = remainder(atan2(car.x / M - x, car.z / M - z) - yaw, TURN) * 360 / TURN;
                if (frame >= 2) {
                    worst_eye = fmax(worst_eye, hypot(x - 2 * eye[0][0] + eye[1][0], z - 2 * eye[0][1] + eye[1][1]));
                    worst_car = fmax(worst_car, fabs(aim - 2 * off[0] + off[1]));
                }
                eye[1][0] = eye[0][0], eye[1][1] = eye[0][1], eye[0][0] = x, eye[0][1] = z;
                off[1] = off[0], off[0] = aim;
            }
            CHECK(worst_eye < 0.05);   /* metres a frame it speeds up or slows */
            CHECK(worst_car < 0.05);   /* degrees: about a pixel at 1280 */
        }
}

/* a car near the watched one opens the lens to take it in; one far off changes nothing */
static void test_the_lens_opens_for_company(void)
{
    const Road straight = { 0, 0 };
    for (int k = 1; k < 20; k++) {
        TvTarget car = car_on(&straight, k * 40);
        const TvCamera alone = tv_camera_at(road_node, &straight, NULL, TV_SHOT_HELI_SIDE, car, 0);
        car.company = (int32_t)(18 * M);
        const TvCamera two = tv_camera_at(road_node, &straight, NULL, TV_SHOT_HELI_SIDE, car, 0);
        car.company = (int32_t)(200 * M);
        const TvCamera far = tv_camera_at(road_node, &straight, NULL, TV_SHOT_HELI_SIDE, car, 0);
        CHECK(two.fov >= alone.fov && two.fov <= 60);
        CHECK(two.fov >= 55 || two.fov > alone.fov);
        CHECK_EQ_INT(far.fov, alone.fov);
    }
}

/* the company the lens opens for: the nearest of the other racers over the ground */
static void test_company_is_the_nearest_other_racer(void)
{
    static Car self, near, far;
    self.x = (int32_t)(100 * M), self.z = (int32_t)(100 * M);
    near.x = self.x + (int32_t)(3 * M), near.z = self.z + (int32_t)(4 * M), near.y = (int32_t)(50 * M);
    far.x = self.x + (int32_t)(30 * M), far.z = self.z;
    const Car *const cars[] = { &far, &self, NULL, &near };
    CHECK(llabs(tv_company_of(cars, 4, &self) - (int64_t)(5 * M)) < 4);
    CHECK(llabs(tv_company_of(cars, 1, &self) - (int64_t)(30 * M)) < 4);
    CHECK_EQ_INT(tv_company_of(cars + 1, 2, &self), 0);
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
    int circuit[TV_SHOTS_ALL + 1] = { 0 }, stage[TV_SHOTS_ALL + 1] = { 0 };
    for (int32_t n = 0; n < 4000; n++) circuit[tv_camera_auto(1, n)]++, stage[tv_camera_auto(0, n)]++;
    CHECK_EQ_INT(circuit[TV_SHOTS_ALL] + stage[TV_SHOTS_ALL], 0);
    CHECK(circuit[TV_SHOT_PAN] + circuit[TV_SHOT_FIXED] > 2000);
    CHECK(stage[TV_SHOT_HELI_SIDE] + stage[TV_SHOT_HELI_FRONT] > 2000);
    for (int s = 0; s < TV_SHOTS_ALL; s++) CHECK(circuit[s] + stage[s] > 0);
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

/* about one stretch in five is one of the original's views, never two stretches running, and each view has its turn */
static void test_auto_mixes_in_the_originals_views(void)
{
    enum { STRETCH = 40, STRETCHES = 500 };
    for (int circuit = 0; circuit <= 1; circuit++) {
        int classic = 0, was = 0, seen[TV_SHOTS_ALL] = { 0 };
        for (int k = 0; k < STRETCHES; k++) {
            const TvShot s = tv_camera_auto(circuit, k * STRETCH + 20);
            const int is = s >= TV_SHOTS;
            CHECK(!(is && was));
            classic += is, was = is, seen[s]++;
        }
        CHECK(classic > STRETCHES * 17 / 100 && classic < STRETCHES * 23 / 100);
        for (int s = TV_SHOTS; s < TV_SHOTS_ALL; s++) CHECK(seen[s] > 0);
    }
}

/* the replay opens on the helicopter ahead: the start's stretch is neither one of the original's nor a post's */
static void test_auto_opens_with_the_helicopter_ahead(void)
{
    for (int circuit = 0; circuit <= 1; circuit++)
        for (int32_t n = 0; n < 55; n++) CHECK_EQ_INT(tv_camera_auto(circuit, n), TV_SHOT_HELI_FRONT);
}

/* no helicopter shot twice running, the start's apart */
static void test_auto_does_not_repeat_a_helicopter(void)
{
    enum { STRETCH = 40 };
    for (int circuit = 0; circuit <= 1; circuit++)
        for (int k = 3; k < 500; k++) {
            const TvShot was = tv_camera_auto(circuit, (k - 1) * STRETCH + 20), is = tv_camera_auto(circuit, k * STRETCH + 20);
            CHECK(!(is == was && (is == TV_SHOT_HELI_SIDE || is == TV_SHOT_HELI_FRONT)));
        }
}

/* a patrol in the chase is kept in the helicopter's frame even with another racer closer than it */
static void test_the_lens_opens_for_the_patrol_too(void)
{
    const Road straight = { 0, 0 };
    for (int k = 1; k < 20; k++) {
        TvTarget car = car_on(&straight, k * 40);
        car.company = (int32_t)(18 * M);
        const TvCamera racer = tv_camera_at(road_node, &straight, NULL, TV_SHOT_HELI_SIDE, car, 0);
        car.company = (int32_t)(2 * M), car.patrol = (int32_t)(18 * M);
        const TvCamera both = tv_camera_at(road_node, &straight, NULL, TV_SHOT_HELI_SIDE, car, 0);
        CHECK_EQ_INT(both.fov, racer.fov);
    }
}

/* while a patrol chases, AUTO shows it: every other stretch looks back from ahead at the car and what follows it */
static void test_auto_shows_the_chase(void)
{
    enum { STRETCH = 40 };
    const Road straight = { 0, 0 };
    const Ground flat = { &straight, 0, 0 };
    const TvGround open = { ground_segment, &flat, NULL, 0 };
    int shown = 0;
    for (int circuit = 0; circuit <= 1; circuit++) {
        TvShot was = TV_SHOTS_ALL;
        for (int k = 3; k < 135; k++) {      /* the made-up road's metres still fit 16.16 */
            const int32_t n = k * STRETCH + 20;
            const TvShot planned = tv_camera_auto(circuit, n);
            tv_camera_forget();
            const TvShot is = tv_camera_director(road_node, &straight, &open, circuit, n, 1);
            if (is != planned) {
                CHECK_EQ_INT(is, TV_SHOT_HELI_FRONT);
                CHECK(planned < TV_SHOTS);
                shown++;
            }
            CHECK(!(is == was && is == TV_SHOT_HELI_FRONT));
            was = is;
        }
    }
    CHECK(shown > 60);
}

/* a canyon 3 m each side of the middle, 30 m deep: nothing outside it sees into it */
static int canyon_segment(const void *ctx, int32_t index, TrackSegment *out)
{
    ground_segment(ctx, index, out);
    for (int row = 0; row < TRACK_SEGMENT_ROWS; row++)
        for (int i = 1; i < TRACK_ROW_POINTS; i++) out->rows[row][i].y += 30 * M;
    return 1;
}

static void test_the_director_leaves_a_hidden_shot(void)
{
    const Road straight = { 0, 0 };
    const Ground flat = { &straight, 0, 0 };
    const TvGround open = { ground_segment, &flat, NULL, 0 }, shut = { canyon_segment, &flat, NULL, 0 };
    int chased = 0;
    for (int circuit = 0; circuit <= 1; circuit++)
        for (int32_t n = 100; n < 900; n += 40) {
            const TvShot planned = tv_camera_auto(circuit, n);
            tv_camera_forget();
            CHECK_EQ_INT(tv_camera_director(road_node, &straight, &open, circuit, n, 0), planned);
            tv_camera_forget();
            const TvShot instead = tv_camera_director(road_node, &straight, &shut, circuit, n, 0);
            if (planned >= TV_SHOTS) CHECK_EQ_INT(instead, planned);   /* the original's views follow the road: kept */
            else {
                CHECK_EQ_INT(instead, TV_SHOT_CHASE);
                chased++;
            }
        }
    CHECK(chased > 20);
}

/* a shot that is hidden gives way to the helicopter ahead when that one sees, to the chase view when it does not or when
 * the helicopter ahead is the shot just before or after */
static void test_what_takes_a_hidden_shots_place(void)
{
    CHECK_EQ_INT(tv_camera_instead(TV_SHOT_PAN, 8, 10, TV_SHOT_PAN, TV_SHOT_PAN), TV_SHOT_PAN);
    CHECK_EQ_INT(tv_camera_instead(TV_SHOT_PAN, 7, 8, TV_SHOT_PAN, TV_SHOT_PAN), TV_SHOT_HELI_FRONT);
    CHECK_EQ_INT(tv_camera_instead(TV_SHOT_PAN, 7, 7, TV_SHOT_PAN, TV_SHOT_PAN), TV_SHOT_CHASE);
    CHECK_EQ_INT(tv_camera_instead(TV_SHOT_PAN, 0, 10, TV_SHOT_HELI_FRONT, TV_SHOT_PAN), TV_SHOT_CHASE);
    CHECK_EQ_INT(tv_camera_instead(TV_SHOT_PAN, 0, 10, TV_SHOT_PAN, TV_SHOT_HELI_FRONT), TV_SHOT_CHASE);
}

/* from the far end of its stretch the fixed post's car is small: the director's choice of it takes a longer lens */
static void test_the_directors_fixed_post_has_a_longer_lens(void)
{
    const TvCamera outside = { .fov = 55 }, inside = { .fov = 58, .walls = 1 };
    const int lens = tv_camera_auto_lens(TV_SHOT_FIXED, &outside);
    CHECK(lens >= 35 && lens <= 40);
    CHECK_EQ_INT(tv_camera_auto_lens(TV_SHOT_PAN, &outside), 55);
    CHECK_EQ_INT(tv_camera_auto_lens(TV_SHOT_HELI_SIDE, &outside), 55);
    /* a tunnel's stretch planned as the fixed post is seen from inside the walls, close to the car */
    CHECK_EQ_INT(tv_camera_auto_lens(TV_SHOT_FIXED, &inside), 58);
    static const Road tunnel = { .tunnel = 1 };
    tv_camera_forget();
    CHECK(tv_camera_at(road_node, &tunnel, NULL, TV_SHOT_FIXED, car_on(&tunnel, 200), 0).walls);
    static const Road open_road = { 0 };
    tv_camera_forget();
    CHECK(!tv_camera_at(road_node, &open_road, NULL, TV_SHOT_FIXED, car_on(&open_road, 200), 0).walls);
}

/* a camera over the ground `g`, and what it sees of the car's whole stretch */
static TvCamera shot_over(const Ground *g, TvShot shot, int32_t node)
{
    const TvGround ground = { ground_segment, g, NULL, 0 };
    tv_camera_forget();
    return tv_camera_at(road_node, g->road, &ground, shot, car_on(g->road, node), 0);
}

static int samples_seen(const Ground *g, const TvCamera *c, int32_t from, int32_t to)
{
    const TvGround ground = { ground_segment, g, NULL, 0 };
    int seen = 0;
    for (int32_t n = from; n < to; n += 4) {
        const TvTarget car = car_on(g->road, n);
        const double eye[3] = { c->position[0] / M, c->position[1] / M, c->position[2] / M };
        const double at[3] = { car.x / M, car.y / M + 0.6, car.z / M };
        seen += tv_sight_clear(&ground, eye, c->node, at, n);
    }
    return seen;
}

static void test_the_terrain_hides_what_is_behind_a_wall(void)
{
    const Road straight = { 0, 0 };
    const Ground flat = { &straight, 0, 0 }, wall = { &straight, 6, 6 };
    const TvGround open = { ground_segment, &flat, NULL, 0 }, shut = { ground_segment, &wall, NULL, 0 };
    const double eye[3] = { 9, 3, 90 }, car[3] = { 0, 0.6, 30 };
    CHECK_EQ_INT(tv_sight_clear(&open, eye, 15, car, 5), 1);
    CHECK_EQ_INT(tv_sight_clear(&shut, eye, 15, car, 5), 0);
    CHECK(fabs(tv_sight_ground(&shut, 9, 90, 15) - 6) < 0.01);
    CHECK(fabs(tv_sight_ground(&shut, 5, 90, 15)) < 0.01);
}

/* an open stage has no segment behind its start: what there is still counts */
static int stage_segment(const void *ctx, int32_t index, TrackSegment *out)
{
    return index >= 0 && ground_segment(ctx, index, out);
}

static void test_the_terrain_counts_at_a_stages_start(void)
{
    const Road straight = { 0, 0 };
    const Ground wall = { &straight, 6, 6 };
    const TvGround stage = { stage_segment, &wall, NULL, 0 };
    const double eye[3] = { 9, 3, 30 }, car[3] = { 0, 0.6, 6 };
    CHECK_EQ_INT(tv_sight_clear(&stage, eye, 5, car, 1), 0);
    CHECK(fabs(tv_sight_ground(&stage, 9, 6, 1) - 6) < 0.01);
}

static void test_a_post_stays_where_it_sees_the_car(void)
{
    const Road straight = { 0, 0 };
    const Ground flat = { &straight, 0, 0 };
    for (int s = TV_SHOT_PAN; s <= TV_SHOT_FIXED; s++) {
        const TvCamera before = shot_of(&straight, (TvShot)s, 50, 0), over = shot_over(&flat, (TvShot)s, 50);
        CHECK_EQ_INT(memcmp(before.position, over.position, sizeof before.position), 0);
    }
}

static void test_a_post_moves_to_where_it_sees_the_car(void)
{
    const Road straight = { 0, 0 };
    /* a wall 8 m out on both sides: from 9 m the posts see nothing of the road behind it, from 6 m all of it */
    const Ground walled = { &straight, 30, 30 };
    const TvCamera c = shot_over(&walled, TV_SHOT_PAN, 50);
    double side, ahead, up;
    seen_from(&straight, &c, c.node, &side, &ahead, &up);
    CHECK(fabs(side) > 5 && fabs(side) < 7);
    CHECK(samples_seen(&walled, &c, 40 - 25, 40 + 15) >= 9);
}

static void test_a_post_changes_sides(void)
{
    const Road straight = { 0, 0 };
    /* the post of the stretch at node 40 stands on the left (index 1, straight road): wall it off */
    const Ground left = { &straight, 0, 30 };
    const TvCamera c = shot_over(&left, TV_SHOT_PAN, 50);
    double side, ahead, up;
    seen_from(&straight, &c, c.node, &side, &ahead, &up);
    CHECK(side > -7);
    CHECK(samples_seen(&left, &c, 40 - 25, 40 + 15) >= 9);
}

/* a road's ground with scenery on it: the ground comes first, so one context serves both */
typedef struct {
    Ground ground;
    TrackObject tree[128];
    int count;
} Wooded;

static int tree_at(const void *ctx, uint32_t index, TrackObject *out)
{
    const Wooded *w = ctx;
    if (index >= (uint32_t)w->count) return 0;
    *out = w->tree[index];
    return 1;
}

static TrackPoint point(double x, double y, double z)
{
    return (TrackPoint){ (int32_t)(x * M), (int32_t)(y * M), (int32_t)(z * M) };
}

/* a billboard 8 m high standing on the line from x0, z0 to x1, z1 */
static TrackObject billboard(double x0, double z0, double x1, double z1)
{
    TrackObject o = { .corner_count = TRACK_OBJECT_BILLBOARD };
    o.corners[0] = point(x0, 8, z0);
    o.corners[1] = point(x1, 8, z1);
    o.corners[2] = point(x1, 0, z1);
    o.corners[3] = point(x0, 0, z0);
    return o;
}

static void test_a_tree_hides_what_is_behind_it(void)
{
    const Road straight = { 0, 0 };
    Wooded w = { .ground = { &straight, 0, 0 }, .count = 1 };
    const TvGround wood = { ground_segment, &w, tree_at, 0 };
    /* the sight line passes x 4.5 at z 60 */
    const double eye[3] = { 9, 3, 90 }, car[3] = { 0, 0.6, 30 };
    w.tree[0] = billboard(3, 60, 6, 60);
    CHECK_EQ_INT(tv_sight_clear(&wood, eye, 15, car, 5), 0);
    /* beside the tree */
    w.tree[0] = billboard(6, 60, 9, 60);
    CHECK_EQ_INT(tv_sight_clear(&wood, eye, 15, car, 5), 1);
    /* a billboard's edges are see-through: the sight line crosses the outer tenth */
    w.tree[0] = billboard(4.2, 60, 7.2, 60);
    CHECK_EQ_INT(tv_sight_clear(&wood, eye, 15, car, 5), 1);
}

static void test_a_two_sided_trees_second_face_hides_too(void)
{
    const Road straight = { 0, 0 };
    Wooded w = { .ground = { &straight, 0, 0 }, .count = 1 };
    const TvGround wood = { ground_segment, &w, tree_at, 0 };
    const double eye[3] = { 9, 3, 90 }, car[3] = { 0, 0.6, 30 };
    /* the first face stands clear of the sight line; the second runs from its right edge across it */
    TrackObject o = billboard(10, 60, 9, 60);
    o.corner_count = TRACK_OBJECT_TWO_SIDED;
    o.corners[4] = point(0, 8, 60);
    o.corners[5] = point(0, 0, 60);
    w.tree[0] = o;
    CHECK_EQ_INT(tv_sight_clear(&wood, eye, 15, car, 5), 0);
}

static void test_a_post_moves_out_from_behind_trees(void)
{
    const Road straight = { 0, 0 };
    Wooded w = { .ground = { &straight, 0, 0 } };
    const TvGround wood = { ground_segment, &w, tree_at, 0 };
    /* a row of trees 8 m left of the road, where the stretch's post would stand behind it */
    for (w.count = 0; w.count < 128; w.count++) w.tree[w.count] = billboard(-8, w.count * 5.0, -8, w.count * 5.0 + 10);
    tv_camera_forget();
    const TvCamera c = tv_camera_at(road_node, &straight, &wood, TV_SHOT_PAN, car_on(&straight, 50), 0);
    double side, ahead, up;
    seen_from(&straight, &c, c.node, &side, &ahead, &up);
    CHECK(side > -8);
}

/* trees both sides of a straight road: the helicopter keeps the car in sight all through its turns, without jumping */
static void test_the_helicopter_keeps_a_clear_line_among_trees(void)
{
    const Road straight = { 0, 0 };
    Wooded w = { .ground = { &straight, 0, 0 } };
    const TvGround wood = { ground_segment, &w, tree_at, 0 };
    for (double z = 100; w.count + 2 <= 128; z += 22) {
        w.tree[w.count++] = billboard(-11, z, -11, z + 9);
        w.tree[w.count++] = billboard(11, z + 11, 11, z + 20);
    }
    for (int front = 0; front <= 1; front++) {
        const TvShot shot = front ? TV_SHOT_HELI_FRONT : TV_SHOT_HELI_SIDE;
        int hidden = 0, frames = 0;
        double jump = 0;
        tv_camera_forget();
        for (int run = 0; run < 6; run++) {
            const int stretch = 2 + run / 2;
            const double lane = run & 1 ? 4 : -4;   /* a car is seldom in the middle */
            double last[3] = { 0 };
            for (int32_t tick = 0; tick < 900; tick++, frames++) {
                const double z = (stretch * 40 - 25) * 6.0 + tick * 0.26;
                const TvTarget car = { (int32_t)(lane * M), 0, (int32_t)(z * M), (int32_t)(z / 6), 0, 0 };
                const TvCamera c = tv_camera_at(road_node, &straight, &wood, shot, car, tick);
                const double eye[3] = { c.position[0] / M, c.position[1] / M, c.position[2] / M }, at[3] = { lane, 0.6, z };
                hidden += !tv_sight_clear(&wood, eye, (int32_t)(eye[2] / 6), at, car.node);
                const double now[3] = { eye[0] - lane, eye[1], eye[2] - z };
                if (tick > 0) jump = fmax(jump, sqrt(pow(now[0] - last[0], 2) + pow(now[1] - last[1], 2) + pow(now[2] - last[2], 2)));
                memcpy(last, now, sizeof last);
            }
        }
        CHECK(hidden * 100 < frames * 3);
        CHECK(jump < 1.2);
    }
}

/* scenery that stands still is read once, and seen the same */
static int reads;
static int counted_tree_at(const void *ctx, uint32_t index, TrackObject *out) { reads++; return tree_at(ctx, index, out); }

static void test_still_scenery_is_read_once_and_seen_the_same(void)
{
    const Road straight = { 0, 0 };
    Wooded w = { .ground = { &straight, 0, 0 } };
    for (double z = 100; w.count + 2 <= 64; z += 22) {
        w.tree[w.count++] = billboard(-11, z, -11, z + 9);
        w.tree[w.count++] = billboard(11, z + 11, 11, z + 20);
    }
    const TvGround fresh = { ground_segment, &w, counted_tree_at, 0 }, still = { ground_segment, &w, counted_tree_at, 1 };
    tv_camera_forget();
    int blocked = 0, first = 0;
    reads = 0;
    for (int i = 0; i < 400; i++) {
        const double z = 100 + i, eye[3] = { i & 1 ? 30 : -30, 2 + i % 7, z - 20 }, car[3] = { i % 9 - 4, 0.6, z };
        const int was = tv_sight_clear(&fresh, eye, (int32_t)((z - 20) / 6), car, (int32_t)(z / 6));
        const int before = reads;
        CHECK_EQ_INT(tv_sight_clear(&still, eye, (int32_t)((z - 20) / 6), car, (int32_t)(z / 6)), was);
        if (i == 0) first = reads - before;
        else CHECK_EQ_INT(reads - before, 0);
        blocked += !was;
    }
    CHECK(blocked > 20 && blocked < 380);
    CHECK(first > 0);
    /* another road: read again */
    tv_camera_forget();
    const double eye[3] = { 30, 5, 100 }, car[3] = { 0, 0.6, 130 };
    reads = 0;
    tv_sight_clear(&still, eye, 16, car, 21);
    CHECK(reads > 0);
}

/* made ready a little ahead, the helicopter's search does not land on one frame, and the picture is the same */
static int looked;
static int counted_segment(const void *ctx, int32_t index, TrackSegment *out) { looked++; return ground_segment(ctx, index, out); }

static void test_the_helicopter_is_made_ready_ahead(void)
{
    const Road straight = { 0, 0 };
    Wooded w = { .ground = { &straight, 0, 0 } };
    for (double z = 100; w.count + 2 <= 128; z += 22) {
        w.tree[w.count++] = billboard(-11, z, -11, z + 9);
        w.tree[w.count++] = billboard(11, z + 11, 11, z + 20);
    }
    const TvGround wood = { counted_segment, &w, tree_at, 0 };
    static TvCamera plain[2000];
    int most[2] = { 0, 0 };
    for (int ready = 0; ready <= 1; ready++) {
        tv_camera_forget();
        for (int frame = 0; frame < 2000; frame++) {
            const double z = 400 + frame * 0.65;   /* some 40 m/s at 60 frames a second, over three stretches */
            const double tick = frame * 0.5;
            const TvTarget car = { 0, 0, (int32_t)(z * M), (int32_t)(z / 6), 0, 0 };
            looked = 0;
            const TvCamera c = tv_camera_at(road_node, &straight, &wood, TV_SHOT_HELI_SIDE, car, tick);
            if (ready) tv_camera_prepare(road_node, &straight, &wood, TV_SHOT_HELI_SIDE, car, tick);
            if (frame > 60 && looked > most[ready]) most[ready] = looked;
            if (!ready) plain[frame] = c;
            else CHECK_EQ_INT(memcmp(&c, &plain[frame], sizeof c), 0);
        }
    }
    CHECK(most[1] * 3 < most[0]);
}

static void test_no_eye_is_under_the_ground(void)
{
    const Road straight = { 0, 0 };
    const Ground hills = { &straight, 12, 12 };
    const TvGround ground = { ground_segment, &hills, NULL, 0 };
    for (int s = 0; s < TV_SHOTS; s++) {
        const TvCamera c = shot_over(&hills, (TvShot)s, 50);
        CHECK(c.position[1] / M >= tv_sight_ground(&ground, c.position[0] / M, c.position[2] / M, c.node) + 0.999);
    }
}

static void test_the_helicopter_goes_farther_and_picks_its_side(void)
{
    const Road straight = { 0, 0 };
    const Ground flat = { &straight, 0, 0 }, right = { &straight, 40, 0 }, left = { &straight, 0, 40 };
    double side, ahead, up;
    TvCamera c = shot_over(&flat, TV_SHOT_HELI_SIDE, 50);
    seen_from(&straight, &c, 50, &side, &ahead, &up);
    const double flat_side = sqrt(side * side + ahead * ahead);
    const TvCamera open = shot_of(&straight, TV_SHOT_HELI_SIDE, 50, 0);   /* no ground to hide anything */
    seen_from(&straight, &open, 50, &side, &ahead, &up);
    CHECK(fabs(flat_side - sqrt(side * side + ahead * ahead)) < 0.1);   /* flat ground keeps the stretch's own distance */
    c = shot_over(&right, TV_SHOT_HELI_SIDE, 50);
    seen_from(&straight, &c, 50, &side, &ahead, &up);
    CHECK(side < 0);
    c = shot_over(&left, TV_SHOT_HELI_SIDE, 50);
    seen_from(&straight, &c, 50, &side, &ahead, &up);
    CHECK(side > 0);
}

/* the helicopter takes turns: close on the car, then far off with the car small in a lot of scenery, going from one to the other
 * smoothly; far off the side one has swung round behind the car and both look flatter; the ground that would hide the car from
 * far off keeps it close */
static void test_the_helicopter_alternates_close_and_wide(void)
{
    const Road straight = { 0, 0 };
    const Ground walls = { &straight, 40, 40 };
    for (int front = 0; front <= 1; front++) {
        const TvShot shot = front ? TV_SHOT_HELI_FRONT : TV_SHOT_HELI_SIDE;
        double small = 1e9, big = 0, farthest = 0, behind = 0, ahead_most = 0, off = 0, last[3] = { 0 };
        for (int32_t tick = 0; tick < 30 * 30; tick++) {
            const TvCamera c = shot_of(&straight, shot, 80, tick);
            double side, ahead, up, x = c.position[0] / M, y = c.position[1] / M, z = c.position[2] / M;
            seen_from(&straight, &c, 80, &side, &ahead, &up);
            const double away = sqrt(side * side + ahead * ahead);
            const double width = 2 * sqrt(away * away + up * up) * tan(c.fov * TURN / 720);   /* metres across the picture at the car */
            if (width < small) small = width;
            if (width > big) big = width;
            if (away > farthest) farthest = away, behind = ahead, ahead_most = up / away, off = fabs(side);
            if (tick > 0) CHECK(sqrt((x - last[0]) * (x - last[0]) + (y - last[1]) * (y - last[1]) + (z - last[2]) * (z - last[2])) < 1.0);
            last[0] = x, last[1] = y, last[2] = z;
            CHECK(aimed(&straight, &c, 80) > 0.995);
        }
        CHECK(big > 2.2 * small);
        CHECK(farthest > 40);
        CHECK(ahead_most < 0.42);   /* a flatter look: the horizon is in */
        CHECK(front ? behind > 35 : behind < -35);
        CHECK(off < 14);   /* over the road: the trees beside it do not stand between */

        double walled = 0;
        for (int32_t tick = 0; tick < 30 * 30; tick += 5) {
            const TvGround ground = { ground_segment, &walls, NULL, 0 };
            tv_camera_forget();
            const TvCamera c = tv_camera_at(road_node, &straight, &ground, shot, car_on(&straight, 80), tick);
            double side, ahead, up;
            seen_from(&straight, &c, 80, &side, &ahead, &up);
            walled = fmax(walled, sqrt(side * side + ahead * ahead));
        }
        /* walls beside the road hide the car from the side; straight down the road they do not */
        CHECK(front ? walled > 40 : walled < 36);
    }
}

static void test_the_button_goes_round(void)
{
    TvButton b = { 0 };
    const TvChoice own[] = { TV_CHOICE_PAN, TV_CHOICE_FIXED, TV_CHOICE_HELI_SIDE, TV_CHOICE_HELI_FRONT };
    for (int i = 0; i < 4; i++) {
        CHECK_EQ_INT(tv_button_press(&b), 1);
        CHECK_EQ_INT(b.choice, own[i]);
    }
    /* then the original's cameras, each press the original's own */
    for (int i = 0; i < TV_CLASSIC_VIEWS; i++) {
        CHECK_EQ_INT(tv_button_press(&b), 0);
        CHECK_EQ_INT(b.choice, TV_CHOICE_CLASSIC);
    }
    CHECK_EQ_INT(tv_button_press(&b), 1);
    CHECK_EQ_INT(b.choice, TV_CHOICE_AUTO);
    CHECK_EQ_INT(tv_button_press(&b), 1);
    CHECK_EQ_INT(b.choice, TV_CHOICE_PAN);
}

static int inside_the_camera_button(void *ctx, int16_t left, int16_t right, int16_t top, int16_t bottom)
{
    (void)ctx, (void)right, (void)top, (void)bottom;
    return left == REPLAY_PANEL_CAMERA_VIEW;
}

static void no_range(void *ctx, int32_t l, int32_t t, int32_t r, int32_t b) { (void)ctx, (void)l, (void)t, (void)r, (void)b; }
static int16_t pressed(void *ctx) { (void)ctx; return 1; }

/* a click on the panel's camera button with a rival shown: nothing in the original, taken with the television */
static void test_the_button_takes_a_rival(void)
{
    DashRect box[REPLAY_BUTTONS] = { 0 };
    for (int i = 0; i < REPLAY_BUTTONS; i++) box[i].left = i;
    const ReplayPanelMouseOps ops = { NULL, no_range, pressed, inside_the_camera_button };
    for (int any = 0; any <= 1; any++) {
        ReplayPanel panel = { 0 };
        ReplayPanelMouse mouse = { .present = 1 };
        const ReplayPanelMouseInputs in = { 1, 1, 1, 4, 1, 2, 1, any };
        CHECK_EQ_INT(replay_panel_mouse(&panel, box, &mouse, &in, &ops), any);
    }
}

/* and the keys' cursor reaches it */
static void test_the_keys_reach_the_button_with_a_rival(void)
{
    uint8_t flags[KEY_FLAGS] = { 0 };
    flags[key_code(0x4d00)] = 1;   /* the right arrow */
    JoyState joy = { 0 };
    for (int any = 0; any <= 1; any++) {
        RaceViewPick pick = { .cursor = 11 };
        const RaceViewPickInputs in = { 4, 1, 2, 1, 0, 0, any };
        CHECK_EQ_INT(race_view_pick(&pick, flags, &joy, NULL, &in), 1);
        CHECK_EQ_INT(pick.cursor, any ? REPLAY_PANEL_CAMERA_VIEW : 1);
    }
}

static int cycled;
static void count_cycle(void *ctx) { (void)ctx, cycled++; }
static void nothing(void *ctx) { (void)ctx; }
static RaceReplayDirector director;
static void press_view(void *ctx) { (void)ctx, director.button = 10; }
static int view_own(void *ctx) { return *(const int *)ctx; }

/* the camera button in a replay: the television's own press leaves the race's director running */
static void test_the_button_leaves_the_race_alone(void)
{
    static RaceState race;
    for (int own = 0; own <= 1; own++) {
        memset(&race, 0, sizeof race), memset(&director, 0, sizeof director);
        cycled = 0;
        race.phase = 2, race.unknown_51371c = 1;
        const RaceReplayKeysOps ops = { .ctx = &own, .panel_draw = nothing, .panel_input = press_view, .cycle_view = count_cycle, .view_own = view_own };
        race_replay_keys(&race, &director, &ops);
        CHECK_EQ_INT(cycled, own ? 0 : 1);
        CHECK_EQ_INT(race.unknown_51371c, own);
    }
}

/* the patrol after a chase: only a police car with its lights on counts, and only near enough to be part of the picture */
static void test_the_patrol_of_a_chase(void)
{
    static RaceState race;
    static Car player, rival, cop, far_cop;
    player.index = 0, rival.index = 1, cop.index = 2, far_cop.index = 3;
    cop.flags_51a = far_cop.flags_51a = 4, cop.flags_175 = far_cop.flags_175 = 4;
    rival.x = 5 * 65536, cop.x = 30 * 65536, far_cop.x = 20 * 65536, far_cop.flags_175 = 0;
    race.unknown_4fbab8 = 1;
    race.cars[0] = &player, race.cars[1] = &rival, race.cars[2] = &cop, race.cars[3] = &far_cop;
    CHECK_EQ_INT(tv_patrol_of(&race, &player), 30 * 65536);   /* the lit one, not the nearer cars */
    cop.x = 140 * 65536;
    CHECK_EQ_INT(tv_patrol_of(&race, &player), 140 * 65536);
    cop.x = 200 * 65536;
    CHECK_EQ_INT(tv_patrol_of(&race, &player), 0);            /* out of the picture: no chase to show */
    cop.x = 30 * 65536, cop.flags_175 = 0;
    CHECK_EQ_INT(tv_patrol_of(&race, &player), 0);            /* lights off */
    CHECK_EQ_INT(tv_patrol_of(&race, &cop), 0);
}

int main(void)
{
    test_post_stands_outside_the_curve();
    test_post_turns_and_zooms_after_the_car();
    test_fixed_post_holds_its_frame();
    test_helicopter_goes_with_the_car();
    test_each_stretch_has_its_own_helicopter_distance();
    test_the_helicopter_moves_like_a_news_one();
    test_the_helicopter_alternates_close_and_wide();
    test_the_helicopter_does_not_shake_between_steps();
    test_the_lens_opens_for_company();
    test_the_lens_opens_for_the_patrol_too();
    test_auto_shows_the_chase();
    test_the_patrol_of_a_chase();
    test_company_is_the_nearest_other_racer();
    test_in_a_tunnel_every_shot_is_a_low_post_inside();
    test_auto_prefers_posts_on_circuits_and_the_helicopter_on_stages();
    test_auto_mixes_in_the_originals_views();
    test_auto_opens_with_the_helicopter_ahead();
    test_auto_does_not_repeat_a_helicopter();
    test_the_director_leaves_a_hidden_shot();
    test_what_takes_a_hidden_shots_place();
    test_the_directors_fixed_post_has_a_longer_lens();
    test_the_terrain_hides_what_is_behind_a_wall();
    test_the_terrain_counts_at_a_stages_start();
    test_a_post_stays_where_it_sees_the_car();
    test_a_post_moves_to_where_it_sees_the_car();
    test_a_post_changes_sides();
    test_a_tree_hides_what_is_behind_it();
    test_a_two_sided_trees_second_face_hides_too();
    test_a_post_moves_out_from_behind_trees();
    test_still_scenery_is_read_once_and_seen_the_same();
    test_the_helicopter_is_made_ready_ahead();
    test_the_helicopter_keeps_a_clear_line_among_trees();
    test_no_eye_is_under_the_ground();
    test_the_helicopter_goes_farther_and_picks_its_side();
    test_the_button_goes_round();
    test_the_button_takes_a_rival();
    test_the_keys_reach_the_button_with_a_rival();
    test_the_button_leaves_the_race_alone();
    return TEST_REPORT();
}
