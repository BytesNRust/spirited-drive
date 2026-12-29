/* The live view's session (editor/live_view.h) on a project of its own with the generic art: its build installed, the game on it, a moved road shown,
 * the light made again on release or when still, and nothing left behind. */
#include "build.h"
#include "live/live_frame.h"
#include "live_view.h"
#include "project.h"
#include "test.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef environ
extern char **environ;
#endif

static double now, tick = 0.005;   /* the editor's clock, and how far a step moves it */

/* the picture is of the road, from a camera with no car round it: no near-black shapes in its lower half (a car seen from inside: wheels, shadow), and textured
 * road down to the last row (a view that does not fill the frame leaves a flat strip) */
static void road_to_the_edge(const uint8_t *rgb, int w, int h)
{
    size_t black = 0;
    for (size_t i = (size_t)w * (size_t)(h / 2); i < (size_t)w * (size_t)h; ++i) black += rgb[3 * i] < 40 && rgb[3 * i + 1] < 40 && rgb[3 * i + 2] < 40;
    CHECK(black < (size_t)w * (size_t)h / 500);   /* the roadside posts make a few */
    const uint8_t *const last = rgb + (size_t)w * (size_t)(h - 1) * 3;
    int changes = 0;
    for (int x = 1; x < w; ++x) changes += memcmp(last + 3 * x, last + 3 * (x - 1), 3) != 0;
    CHECK(changes > 16);   /* a flat strip changes colour a few times across; road texture, many */
}

static void step(LiveView *v)
{
    usleep(5000);
    now += tick;
    live_view_poll(v, now);
}

/* steps until a new frame is in `rgb`; 0 after 60 s or on a failure */
static int next_frame(LiveView *v, uint8_t *rgb, size_t cap, int *w, int *h)
{
    for (int t = 0; t < 12000 && v->state != LIVE_VIEW_FAILED; ++t) {
        step(v);
        if (live_client_frame(&v->client, rgb, cap, w, h)) return 1;
    }
    fprintf(stderr, "no frame: %s\n%s\n", v->why, v->client.run.log != NULL ? v->client.run.log : "");
    return 0;
}

/* the frames still on their way are taken: none for half a second */
static void quiet(LiveView *v, uint8_t *rgb, size_t cap)
{
    int w, h;
    for (int t = 0; t < 100; ++t)
        if (step(v), live_client_frame(&v->client, rgb, cap, &w, &h)) t = 0;
}

int main(int argc, char **argv)
{
    CHECK(argc == 5);
    if (argc != 5) return TEST_REPORT_GATE("editor_live_view");
    const char *const game = argv[1], *const data = argv[2], *const art = argv[3], *const work = argv[4];
    char path[1200];
    snprintf(path, sizeof path, "%s/SIMDATA/MISC/AL1.TRI", data);
    if (access(path, R_OK) != 0) {
        printf("SKIP: no CD data in %s\n", data);
        return 77;
    }
    mkdir(work, 0777);
    CHECK(chdir(work) == 0);
    char why[512] = "", zip[1024] = "";
    CHECK(system("rm -rf live-view-proj") == 0);
    CHECK(project_create("live-view-proj", "live-view-test", art, why, sizeof why));
    Project p;
    Trace t;
    CHECK(project_open("live-view-proj", &p, &t, why, sizeof why));
    if (!build_project("live-view-proj", &p, &t, zip, sizeof zip, why, sizeof why)) {
        fprintf(stderr, "%s\n", why);
        CHECK(0);
        return TEST_REPORT_GATE("editor_live_view");
    }

    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    uint8_t *const first = malloc(cap), *const moved = malloc(cap), *const other = malloc(cap), *const car0 = malloc(cap);
    CHECK(first != NULL && moved != NULL && other != NULL && car0 != NULL);
    if (first == NULL || moved == NULL || other == NULL || car0 == NULL) return TEST_REPORT_GATE("editor_live_view");
    LiveView v = { 0 };
    live_view_stop(&v);   /* one that never ran: nothing of the program's is closed */
    CHECK(fcntl(0, F_GETFD) != -1);
    int w = 0, h = 0;
    CHECK(live_view_start(&v, game, data, zip, p.id, 0, environ, why, sizeof why));
    CHECK_EQ_INT(v.state, LIVE_VIEW_INSTALLING);
    char temp[1024];
    snprintf(temp, sizeof temp, "%s", v.temp);
    CHECK(next_frame(&v, first, cap, &w, &h));
    CHECK_EQ_INT(v.state, LIVE_VIEW_RUNNING);
    quiet(&v, other, cap);
    const size_t bytes = (size_t)w * (size_t)h * 3;
    road_to_the_edge(first, w, h);

    /* the road's first node, where there is no road behind the camera */
    CHECK(live_client_chase(&v.client, 0, 0));
    CHECK(next_frame(&v, other, cap, &w, &h));
    road_to_the_edge(other, w, h);
    quiet(&v, other, cap);
    CHECK(live_client_chase(&v.client, 40, 0));
    CHECK(next_frame(&v, first, cap, &w, &h));
    road_to_the_edge(first, w, h);
    quiet(&v, other, cap);
    /* a free camera just behind and over the followed node, where the player's car stands: the picture is of the track */
    CHECK(live_client_cam(&v.client, 0, 1 << 16, 39 * (6 << 16) - (2 << 16), 0, 0));
    CHECK(next_frame(&v, first, cap, &w, &h));
    road_to_the_edge(first, w, h);
    CHECK(live_client_chase(&v.client, 40, 0));
    CHECK(next_frame(&v, first, cap, &w, &h));
    quiet(&v, other, cap);

    /* another camera (from outside the car) shows another picture; the car hidden, another still; the first camera again, the first picture */
    CHECK(live_client_look(&v.client, 2, 0, 0));
    CHECK(next_frame(&v, other, cap, &w, &h));
    CHECK(memcmp(other, first, bytes) != 0);
    CHECK(live_client_look(&v.client, 2, 1, 0));
    CHECK(next_frame(&v, moved, cap, &w, &h));
    CHECK(memcmp(moved, other, bytes) != 0);
    memcpy(car0, moved, bytes);
    CHECK(live_client_look(&v.client, 0, 0, 0));
    CHECK(next_frame(&v, other, cap, &w, &h));
    CHECK_MEM(other, first, bytes);
    quiet(&v, other, cap);

    /* the time of day: shown at once, and back to day is the picture as it was */
    live_view_time(&v, 2);
    CHECK(next_frame(&v, other, cap, &w, &h));
    CHECK(memcmp(other, first, bytes) != 0);
    live_view_time(&v, 0);
    CHECK(next_frame(&v, other, cap, &w, &h));
    CHECK_MEM(other, first, bytes);

    uint8_t *road = NULL;
    size_t len = 0;
    /* dragged: the road is shown at once, the light waits */
    for (int i = 1; i < t.count; ++i) t.points[i].h += 4.0 * i / t.count;
    CHECK(build_road_tri(&t, NULL, 0, &road, &len, why, sizeof why));
    live_view_hold(&v, 1);
    live_view_road(&v, road, len, now);
    CHECK_EQ_INT(v.stale, 1);
    tick = 0;   /* the clock stands until the picture is here: on a loaded computer it takes over 0.3 s, and the road held still that long has its light made again */
    CHECK(next_frame(&v, moved, cap, &w, &h));
    tick = 0.005;
    CHECK(memcmp(moved, first, bytes) != 0);
    CHECK_EQ_INT(v.stale, 1);
    /* released: the light is made again, at once */
    live_view_hold(&v, 0);
    step(&v);
    CHECK_EQ_INT(v.stale, 0);
    CHECK(next_frame(&v, other, cap, &w, &h));

    /* held but still for 0.3 s: the same */
    for (int i = 1; i < t.count; ++i) t.points[i].h += 4.0 * i / t.count;
    CHECK(build_road_tri(&t, NULL, 0, &road, &len, why, sizeof why));
    live_view_hold(&v, 1);
    live_view_road(&v, road, len, now);
    const double edited = now;
    while (v.stale && now < edited + 2.0) step(&v);
    CHECK_EQ_INT(v.stale, 0);
    CHECK(now - edited >= 0.3);
    live_view_hold(&v, 0);

    /* the same road told again: nothing to send */
    CHECK(build_road_tri(&t, NULL, 0, &road, &len, why, sizeof why));
    live_view_road(&v, road, len, now);
    CHECK_EQ_INT(v.stale, 0);
    CHECK_EQ_INT(v.waiting, 0);

    live_view_stop(&v);
    CHECK_EQ_INT(v.state, LIVE_VIEW_OFF);
    CHECK(access(temp, F_OK) != 0);

    /* told while it installs: sent once the game runs; a Rally asked for is dropped, the track has no rally art */
    CHECK(live_view_start(&v, game, data, zip, p.id, 0, environ, why, sizeof why));
    v.conditions.rally = 1;
    CHECK(build_road_tri(&t, NULL, 0, &road, &len, why, sizeof why));
    live_view_road(&v, road, len, now);
    CHECK_EQ_INT(v.waiting, 1);
    for (int i = 0; i < 12000 && (v.stale || v.waiting) && v.state != LIVE_VIEW_FAILED; ++i) step(&v);
    CHECK_EQ_INT(v.state, LIVE_VIEW_RUNNING);
    CHECK_EQ_INT(v.waiting, 0);
    CHECK_EQ_INT(v.stale, 0);
    CHECK_EQ_INT(v.rally_art, 0);
    CHECK_EQ_INT(v.conditions.rally, 0);
    CHECK(next_frame(&v, other, cap, &w, &h));
    live_view_stop(&v);

    /* another car: from the same camera, another picture */
    CHECK(live_view_start(&v, game, data, zip, p.id, 0, environ, why, sizeof why));
    v.car = 1;
    CHECK(next_frame(&v, other, cap, &w, &h));
    quiet(&v, other, cap);
    CHECK(live_client_look(&v.client, 2, 1, 0));
    CHECK(next_frame(&v, other, cap, &w, &h));
    CHECK(memcmp(other, car0, bytes) != 0);
    live_view_stop(&v);

    /* a zip that is not there: it says so */
    CHECK(live_view_start(&v, game, data, "no-such.zip", p.id, 0, environ, why, sizeof why));
    CHECK(build_road_tri(&t, NULL, 0, &road, &len, why, sizeof why));
    live_view_road(&v, road, len, now);   /* told while installing: pending */
    for (int i = 0; i < 12000 && v.state == LIVE_VIEW_INSTALLING; ++i) step(&v);
    CHECK_EQ_INT(v.state, LIVE_VIEW_FAILED);
    CHECK(v.why[0] != '\0');
    CHECK_EQ_INT(v.waiting, 0);   /* nothing is on its way to a view that failed: the editor rests */
    CHECK_EQ_INT(v.stale, 0);
    t.points[1].x += 1;
    CHECK(build_road_tri(&t, NULL, 0, &road, &len, why, sizeof why));
    live_view_road(&v, road, len, now);   /* an edit after the failure */
    CHECK_EQ_INT(v.waiting, 0);
    CHECK_EQ_INT(v.stale, 0);
    live_view_stop(&v);

    free(first), free(moved), free(other), free(car0), free(t.points), free(t.keys), free(t.scenery);
    return TEST_REPORT_GATE("editor_live_view");
}
