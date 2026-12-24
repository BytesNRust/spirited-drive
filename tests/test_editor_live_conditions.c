/* What the live view shows a track in (LiveConditions), by the game's own pictures of a CD track: day and clear whatever the player folder says, and the
 * dusk, the rain, the mirror and the rally when asked for. */
#include "live/live_frame.h"
#include "live_client.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define make_folder(p) _mkdir(p)
static void nap(int ms) { Sleep((DWORD)ms); }
#else
#include <unistd.h>
#define make_folder(p) mkdir(p, 0777)
static void nap(int ms) { usleep((useconds_t)ms * 1000); }
#endif

#ifndef environ   /* MinGW's is a macro of <stdlib.h> */
extern char **environ;
#endif

enum { NODE = 200, SHOTS = 6 };
enum { PLAIN, OWN_SETTINGS, DUSK, RAIN, MIRROR, RALLY };

static int until_frames(LiveClient *c, unsigned want)
{
    for (int t = 0; t < 60000; t += 5) {
        const int running = live_client_poll(c);
        if (c->frames >= want) return 1;
        if (!running) break;
        nap(5);
    }
    fprintf(stderr, "no picture; the game's output:\n%s\n", c->run.log != NULL ? c->run.log : "");
    return 0;
}

/* the picture at NODE */
static int shot(const LiveClientSetup *setup, uint8_t *rgb, size_t cap, int *w, int *h)
{
    LiveClient c = { 0 };
    char why[256] = "";
    int ok = live_client_start(&c, setup, environ, why, sizeof why) && until_frames(&c, 1) && live_client_frame(&c, rgb, cap, w, h);
    const unsigned frames = c.frames;
    ok = ok && live_client_chase(&c, NODE, 0) && until_frames(&c, frames + 1) && live_client_frame(&c, rgb, cap, w, h);
    if (why[0] != '\0') fprintf(stderr, "%s\n", why);
    live_client_stop(&c);
    return ok;
}

/* the mean difference of a byte, b turned left to right when `flipped` */
static double apart(const uint8_t *a, const uint8_t *b, int w, int h, int flipped)
{
    double sum = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            for (int k = 0; k < 3; k++) sum += abs(a[(y * w + x) * 3 + k] - b[(y * w + (flipped ? w - 1 - x : x)) * 3 + k]);
    return sum / ((double)w * h * 3);
}

int main(int argc, char **argv)
{
    CHECK(argc == 4);
    if (argc != 4) return TEST_REPORT();
    char path[1024], user[1024], own[1024];
    snprintf(path, sizeof path, "%s/SIMDATA/MISC/AL1.TRI", argv[2]);
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        printf("SKIP: no CD data in %s\n", argv[2]);
        return 77;
    }
    fclose(f);
    make_folder(argv[3]);
    snprintf(user, sizeof user, "%s/user", argv[3]);
    snprintf(own, sizeof own, "%s/own", argv[3]);
    make_folder(user);
    make_folder(own);
    for (int i = 0; i < 2; i++) {   /* the live view's folder is a Restomod one: the other modes have no time of day */
        snprintf(path, sizeof path, "%s/port.cfg", i == OWN_SETTINGS ? own : user);
        f = fopen(path, "w");
        CHECK(f != NULL);
        if (f == NULL) return TEST_REPORT();
        fputs(i == OWN_SETTINGS ? "profile=restomod\nlight_time=dawn\nweather=fog\n" : "profile=restomod\n", f);
        fclose(f);
    }

    static const LiveConditions IN[SHOTS] = { [DUSK] = { .time = 2 }, [RAIN] = { .weather = 2 }, [MIRROR] = { .mirror = 1 }, [RALLY] = { .rally = 1 } };
    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    uint8_t *rgb[SHOTS];
    int w = 0, h = 0, all = 1;
    for (int i = 0; i < SHOTS; i++) {
        const LiveClientSetup setup = { .game = argv[1], .data = argv[2], .user = i == OWN_SETTINGS ? own : user, .stem = "AL1", .conditions = IN[i] };
        rgb[i] = malloc(cap);
        all = all && rgb[i] != NULL && shot(&setup, rgb[i], cap, &w, &h);
    }
    CHECK(all);
    if (all) {
        double off[SHOTS];
        for (int i = 0; i < SHOTS; i++) off[i] = apart(rgb[PLAIN], rgb[i], w, h, 0);
        const double turned = apart(rgb[PLAIN], rgb[MIRROR], w, h, 1);
        fprintf(stderr, "from plain: own settings %.2f, dusk %.2f, rain %.2f, mirror %.2f (turned back %.2f), rally %.2f\n", off[OWN_SETTINGS], off[DUSK], off[RAIN], off[MIRROR],
                turned, off[RALLY]);
        CHECK(off[OWN_SETTINGS] < 0.5);
        CHECK(off[DUSK] > 2.0);
        CHECK(off[RAIN] > 2.0);
        CHECK(off[RALLY] > 2.0);
        CHECK(off[MIRROR] > 2.0 && turned < off[MIRROR] / 2);
    }
    for (int i = 0; i < SHOTS; i++) free(rgb[i]);
    return TEST_REPORT();
}
