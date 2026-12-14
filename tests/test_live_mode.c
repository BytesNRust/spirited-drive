/* port (live view): `tnfs --live` driven through its pipe as Studio drives it, on a CD track: the first frame is the headless screenshot's, the camera
 * moves to a node, the aim names the road there, and it leaves when asked. POSIX (fork and pipes); Windows' build only compiles the game. */
#include "live/live_frame.h"
#include "live/live_shm.h"
#include "live/live_wire.h"
#include "test.h"

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

enum { NODE = 200 };

static int to_game;
static FILE *from_game;

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static void command(uint8_t type, const int32_t *v, int n)
{
    uint8_t wire[5 + 24];
    put32(wire, (uint32_t)n * 4 + 1);
    wire[4] = type;
    for (int i = 0; i < n; i++) put32(wire + 5 + 4 * i, (uint32_t)v[i]);
    CHECK(write(to_game, wire, 5 + (size_t)n * 4) == (ssize_t)(5 + n * 4));
}

/* the next reply line (the game's log goes to the same pipe: passed over); 0 at its end */
static int reply(char *line, int cap)
{
    while (fgets(line, cap, from_game) != NULL)
        if (strncmp(line, "live:", 5) == 0) return 1;
    return 0;
}

static pid_t start(const char *game, const char *data, const char *user, const char *shm)
{
    int in[2], out[2];
    if (pipe(in) != 0 || pipe(out) != 0) return -1;
    const pid_t child = fork();
    if (child == 0) {
        dup2(in[0], 0), dup2(out[1], 1);
        close(in[0]), close(in[1]), close(out[0]), close(out[1]);
        execl(game, game, "--data", data, "--user", user, "--live", "AL1", shm, (char *)NULL);
        _exit(127);
    }
    close(in[0]), close(out[1]);
    to_game = in[1];
    from_game = fdopen(out[0], "r");
    return child;
}

/* the pixels of a P6 file of w x h; NULL when it is not one */
static uint8_t *screenshot(const char *path, int w, int h)
{
    FILE *const f = fopen(path, "rb");
    if (f == NULL) return NULL;
    int fw = 0, fh = 0;
    uint8_t *data = NULL;
    if (fscanf(f, "P6 %d %d 255", &fw, &fh) == 2 && fgetc(f) == '\n' && fw == w && fh == h) {
        data = malloc((size_t)w * h * 3);
        if (data != NULL && fread(data, 3, (size_t)w * h, f) != (size_t)w * h) free(data), data = NULL;
    }
    fclose(f);
    return data;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: test_live_mode TNFS DATA WORK\n");
        return 2;
    }
    const char *const game = argv[1], *const data = argv[2], *const work = argv[3];
    char exe[1024];
    snprintf(exe, sizeof exe, "%s/NFS_WIN.EXE", data);
    if (access(exe, R_OK) != 0) {
        printf("SKIP: no CD data in %s\n", data);
        return 77;
    }
    signal(SIGPIPE, SIG_IGN);   /* a game that left early fails the checks, not the test's process */
    char user[1024], shot[1024], run[4096], name[32], line[512];
    snprintf(user, sizeof user, "%s/user", work);
    snprintf(shot, sizeof shot, "%s/shot.ppm", work);
    snprintf(run, sizeof run, "mkdir -p '%s' && '%s' --data '%s' --user '%s' --drive AL1 --screenshot '%s' > /dev/null", user, game, data, user, shot);
    CHECK_EQ_INT(system(run), 0);
    snprintf(name, sizeof name, "tnfs-live-t%d", (int)getpid());
    LiveShm shm;
    CHECK(live_shm_create(&shm, name, live_frame_bytes()));
    if (shm.data == NULL) return TEST_REPORT();
    live_frame_init(shm.data);
    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    uint8_t *const rgb = malloc(cap), *const first = malloc(cap);
    uint32_t seen = 0;
    int w = 0, h = 0;
    const pid_t child = start(game, data, user, name);

    CHECK(reply(line, sizeof line));
    CHECK(strncmp(line, "live:frame ", 11) == 0);
    CHECK_EQ_INT(live_frame_read(shm.data, &seen, first, cap, &w, &h), 1);
    uint8_t *const want = screenshot(shot, w, h);
    CHECK(want != NULL);
    if (want != NULL) CHECK_MEM(first, want, (size_t)w * h * 3);
    free(want);

    command(LIVE_CHASE, (const int32_t[2]){ NODE, 0 }, 2);
    CHECK(reply(line, sizeof line));
    CHECK(strncmp(line, "live:frame ", 11) == 0);
    CHECK_EQ_INT(live_frame_read(shm.data, &seen, rgb, cap, &w, &h), 1);
    CHECK(memcmp(rgb, first, (size_t)w * h * 3) != 0);

    /* under the car, ahead of the eye: road (kind 1) a few nodes from the camera's */
    command(LIVE_PICK, (const int32_t[2]){ w / 4, h * 6 / 10 }, 2);
    int kind = -1, node = -1, column = -1, object = -1;
    while (reply(line, sizeof line) && sscanf(line, "live:pick %d %d %d %d", &kind, &node, &column, &object) != 4) {}
    CHECK_EQ_INT(kind, 1);
    CHECK(node >= NODE - 10 && node <= NODE + 40);

    command(LIVE_QUIT, NULL, 0);
    close(to_game);
    while (reply(line, sizeof line)) {}
    int status = -1;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    live_shm_close(&shm);
    free(rgb), free(first);
    return TEST_REPORT();
}
