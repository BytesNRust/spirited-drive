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

static double now;

static void step(LiveView *v)
{
    usleep(5000);
    now += 0.005;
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
    if (argc != 5) return TEST_REPORT();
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
        return TEST_REPORT();
    }

    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    uint8_t *const first = malloc(cap), *const moved = malloc(cap), *const other = malloc(cap);
    CHECK(first != NULL && moved != NULL && other != NULL);
    if (first == NULL || moved == NULL || other == NULL) return TEST_REPORT();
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
    CHECK(next_frame(&v, moved, cap, &w, &h));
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

    /* told while it installs: sent once the game runs */
    CHECK(live_view_start(&v, game, data, zip, p.id, 0, environ, why, sizeof why));
    CHECK(build_road_tri(&t, NULL, 0, &road, &len, why, sizeof why));
    live_view_road(&v, road, len, now);
    CHECK_EQ_INT(v.waiting, 1);
    for (int i = 0; i < 12000 && (v.stale || v.waiting) && v.state != LIVE_VIEW_FAILED; ++i) step(&v);
    CHECK_EQ_INT(v.state, LIVE_VIEW_RUNNING);
    CHECK_EQ_INT(v.waiting, 0);
    CHECK_EQ_INT(v.stale, 0);
    CHECK(next_frame(&v, other, cap, &w, &h));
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

    free(first), free(moved), free(other), free(t.points), free(t.keys), free(t.scenery);
    return TEST_REPORT();
}
