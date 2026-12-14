/* Studio's live view client (editor/live_client.h) against the game itself on a CD track: it starts, shows a frame, follows a node, names the road under
 * the aim, shows an edited track, and leaves when stopped. */
#include "formats/tri.h"
#include "live/live_frame.h"
#include "live_client.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

enum { NODE = 200 };

/* polls until `*counter` reaches `want`; 0 after 60 s or when the game ended first */
static int until(LiveClient *c, const unsigned *counter, unsigned want)
{
    for (int t = 0; t < 60000; t += 5) {
        const int running = live_client_poll(c);
        if (*counter >= want) return 1;
        if (!running) break;
        nap(5);
    }
    fprintf(stderr, "no reply; the game's output:\n%s\n", c->run.log != NULL ? c->run.log : "");
    return 0;
}

static uint8_t *read_all(const char *path, size_t *size)
{
    FILE *const f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    rewind(f);
    uint8_t *data = n > 0 ? malloc((size_t)n) : NULL;
    if (data != NULL && fread(data, 1, (size_t)n, f) != (size_t)n) free(data), data = NULL;
    fclose(f);
    *size = (size_t)n;
    return data;
}

/* the ground next to the road of the segments ahead of NODE raised */
static void raise_ground(uint8_t *tri_bytes, size_t size)
{
    Tri tri;
    CHECK_EQ_INT(tri_open(&tri, tri_bytes, size), TRI_OK);
    for (uint32_t seg = NODE / 4 + 2; seg < NODE / 4 + 14 && seg < tri.segment_count; seg++)
        for (int row = 0; row < 4; row++)
            for (int side = 0; side < 2; side++) {
                uint8_t *const y = tri_bytes + tri.terrain_offset + (size_t)seg * TRI_SEGMENT_SIZE + 0x18 + (size_t)row * 66 + 6 + (size_t)side * 30 + 6 + 2;
                const int16_t raised = (int16_t)((int16_t)(y[0] | y[1] << 8) + 0x400);
                y[0] = (uint8_t)raised, y[1] = (uint8_t)(raised >> 8);
            }
}

int main(int argc, char **argv)
{
    CHECK(argc == 4);
    if (argc != 4) return TEST_REPORT();
    const char *const game = argv[1], *const data = argv[2], *const work = argv[3];
    char tri_path[1024], user[1024];
    snprintf(tri_path, sizeof tri_path, "%s/SIMDATA/MISC/AL1.TRI", data);
    size_t tri_size = 0;
    uint8_t *const tri_bytes = read_all(tri_path, &tri_size);
    if (tri_bytes == NULL) {
        printf("SKIP: no CD data in %s\n", data);
        return 77;
    }
    make_folder(work);
    snprintf(user, sizeof user, "%s/user", work);
    make_folder(user);

    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    uint8_t *const first = malloc(cap), *const rgb = malloc(cap), *const other = malloc(cap);
    CHECK(first != NULL && rgb != NULL && other != NULL);
    if (first == NULL || rgb == NULL || other == NULL) return TEST_REPORT();
    const LiveClientSetup setup = { .game = game, .data = data, .user = user, .stem = "AL1" };
    LiveClient c = { 0 };
    char why[256] = "";
    int w = 0, h = 0;
    CHECK(live_client_start(&c, &setup, environ, why, sizeof why));
    if (why[0] != '\0') fprintf(stderr, "%s\n", why);

    CHECK(until(&c, &c.frames, 1));
    CHECK_EQ_INT(live_client_frame(&c, first, cap, &w, &h), 1);
    CHECK(w > 0 && h > 0);
    CHECK_EQ_INT(live_client_frame(&c, rgb, cap, &w, &h), 0);   /* taken */
    const size_t bytes = (size_t)w * (size_t)h * 3;

    CHECK(live_client_chase(&c, NODE, 0));
    CHECK(until(&c, &c.frames, 2));
    CHECK_EQ_INT(live_client_frame(&c, rgb, cap, &w, &h), 1);
    CHECK(memcmp(rgb, first, bytes) != 0);

    CHECK(live_client_pick(&c, w / 4, h * 6 / 10));
    CHECK(until(&c, &c.picks, 1));
    CHECK_EQ_INT(c.pick_kind, 1);   /* road */
    CHECK(c.pick_node >= NODE - 10 && c.pick_node <= NODE + 40);

    raise_ground(tri_bytes, tri_size);
    unsigned frames = c.frames;
    CHECK(live_client_tri(&c, tri_bytes, tri_size));
    CHECK(until(&c, &c.frames, frames + 1));
    frames = c.frames;
    CHECK(live_client_settle(&c));
    CHECK(until(&c, &c.frames, frames + 1));
    for (int t = 0; t < 2000 && live_client_busy(&c); t += 5) live_client_poll(&c), nap(5);
    CHECK_EQ_INT(live_client_busy(&c), 0);
    CHECK_EQ_INT(live_client_frame(&c, other, cap, &w, &h), 1);
    CHECK(memcmp(other, rgb, bytes) != 0);

    CHECK(live_client_tri(&c, "not a track", 11));
    CHECK(until(&c, &c.refused, 1));

    Tri tri;
    TriNode at;
    CHECK_EQ_INT(tri_open(&tri, tri_bytes, tri_size), TRI_OK);
    CHECK_EQ_INT(tri_node(&tri, NODE, &at), TRI_OK);
    frames = c.frames;
    CHECK(live_client_cam(&c, at.position.x, at.position.y + (8 << 16), at.position.z, (int32_t)at.orientation * 0x400, 0));
    CHECK(until(&c, &c.frames, frames + 1));
    CHECK_EQ_INT(live_client_frame(&c, rgb, cap, &w, &h), 1);
    CHECK(memcmp(rgb, other, bytes) != 0);

    live_client_stop(&c);
    CHECK_EQ_INT(c.run.running, 0);
    CHECK(!live_client_chase(&c, 0, 0));

    /* a second start on the same struct; a track that is not there: the game ends and says so */
    LiveClientSetup missing = setup;
    missing.stem = "ZZ9";
    CHECK(live_client_start(&c, &missing, environ, why, sizeof why));
    CHECK(!until(&c, &c.frames, 1));
    CHECK_EQ_INT(c.run.finished, 1);
    CHECK(c.run.exit_code != 0);
    live_client_stop(&c);

    free(first), free(rgb), free(other), free(tri_bytes);
    return TEST_REPORT();
}
