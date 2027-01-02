/* port (live view): `tnfs --live` driven through its pipe as Studio drives it, on a CD track: the first frame is a 16:9 picture of the track (no HUD, no car), the camera
 * moves to a node, the aim names the road there, and it leaves when asked. POSIX (fork and pipes); Windows' build only compiles the game. */
#include "formats/tri.h"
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

static void command_data(uint8_t type, const uint8_t *data, size_t size)
{
    uint8_t head[5];
    put32(head, (uint32_t)size + 1);
    head[4] = type;
    CHECK(write(to_game, head, 5) == 5);
    for (size_t at = 0; at < size;) {
        const ssize_t n = write(to_game, data + at, size - at);
        CHECK(n > 0);
        if (n <= 0) return;
        at += (size_t)n;
    }
}

/* the track's node count, as the view says it before its first picture */
static unsigned track_nodes;

/* the next reply line (the game's log goes to the same pipe: passed over, as the car on the road is, and the node count kept); 0 at its end */
static int reply(char *line, int cap)
{
    while (fgets(line, cap, from_game) != NULL)
        if (strncmp(line, "live:", 5) == 0 && strncmp(line, "live:car ", 9) != 0 && sscanf(line, "live:nodes %u", &track_nodes) != 1) return 1;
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

/* the ground of the segments ahead of NODE raised: the right and left points next to the road */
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

/* the file with its last segment cut off (a different node count) */
static uint8_t *shorter(const uint8_t *tri_bytes, size_t size, size_t *out_size)
{
    Tri tri;
    TriParts parts;
    if (tri_open(&tri, tri_bytes, size) != TRI_OK || tri_parts(&tri, &parts) != TRI_OK) return NULL;
    parts.segment_count--;
    const size_t cap = tri_write_size(&parts);
    uint8_t *const out = malloc(cap);
    if (out != NULL && tri_write(&parts, out, cap, out_size) != TRI_OK) return free(out), NULL;
    return out;
}

/* one command and its frame, read into rgb */
static void frame_of(uint8_t type, const int32_t *v, int n, const uint8_t *data, size_t size, const LiveShm *shm, uint32_t *seen, uint8_t *rgb, size_t cap, int *w, int *h)
{
    char line[512];
    if (data != NULL) command_data(type, data, size);
    else command(type, v, n);
    CHECK(reply(line, sizeof line));
    CHECK(strncmp(line, "live:frame ", 11) == 0);
    CHECK_EQ_INT(live_frame_read(shm->data, seen, rgb, cap, w, h), 1);
}

/* mods NULL: the game's own choice */
static pid_t start(const char *game, const char *data, const char *user, const char *mods, const char *shm)
{
    int in[2], out[2];
    if (pipe(in) != 0 || pipe(out) != 0) return -1;
    const pid_t child = fork();
    if (child == 0) {
        dup2(in[0], 0), dup2(out[1], 1);
        close(in[0]), close(in[1]), close(out[0]), close(out[1]);
        if (mods != NULL) execl(game, game, "--data", data, "--user", user, "--mods", mods, "--live", "AL1", shm, (char *)NULL);
        else execl(game, game, "--data", data, "--user", user, "--live", "AL1", shm, (char *)NULL);
        _exit(127);
    }
    close(in[0]), close(out[1]);
    to_game = in[1];
    from_game = fdopen(out[0], "r");
    return child;
}

/* some pixel of the bytes is not black */
static int drawn(const uint8_t *rgb, size_t bytes)
{
    for (size_t i = 0; i < bytes; i++)
        if (rgb[i] != 0) return 1;
    return 0;
}

/* The four places between a race's five start lights, at the top of an 854x480 picture: no race starts
 * here, so none of them may be painted over the 3D. */
static void top_is_clear(const uint8_t *rgb, int w)
{
    const int s = w / 854;
    for (int i = 0; i < 4; i++) {
        int seen = 0;
        for (int y = 0; y < 16 * s; y++)
            seen |= drawn(rgb + ((size_t)y * w + (size_t)(i * (854 - 120) / 4 + 120) * s) * 3, (size_t)60 * s * 3);
        CHECK(seen);
    }
}

/* a player folder work/tag holding `cfg` as its port.cfg and, with `light`, mods/track_light/AL1.txt */
static void player(char *user, size_t cap, const char *work, const char *tag, const char *cfg, const char *light)
{
    char path[1400], run[1200];
    snprintf(user, cap, "%s/user-%s", work, tag);
    snprintf(run, sizeof run, "rm -rf '%s' && mkdir -p '%s/mods/track_light'", user, user);
    CHECK_EQ_INT(system(run), 0);
    const char *const files[2] = { "port.cfg", "mods/track_light/AL1.txt" }, *const texts[2] = { cfg, light };
    for (int i = 0; i < 2; i++) {
        if (texts[i] == NULL) continue;
        snprintf(path, sizeof path, "%s/%s", user, files[i]);
        FILE *const f = fopen(path, "wb");
        CHECK(f != NULL);
        if (f == NULL) continue;
        fputs(texts[i], f);
        fclose(f);
    }
}

/* the rows of a frame the race's window draws too (32..416 of 480): two views of the same road are compared there */
static int same_window(const uint8_t *a, const uint8_t *b, int w, int h)
{
    const size_t row = (size_t)w * 3, scale = (size_t)h / 480;
    return memcmp(a + 32 * scale * row, b + 32 * scale * row, (416 - 32) * scale * row) == 0;
}

/* the first picture of a view started with such a folder; NULL when it gave none */
static uint8_t *started_with(const char *game, const char *data, const char *work, const char *tag, const char *cfg, const char *light,
                             const char *name, const LiveShm *shm, size_t cap)
{
    char user[1100], mods[1200], line[512] = "";
    player(user, sizeof user, work, tag, cfg, light);
    snprintf(mods, sizeof mods, "%s/mods", user);
    live_frame_init(shm->data);
    const pid_t child = start(game, data, user, mods, name);
    uint8_t *rgb = malloc(cap);
    uint32_t seen = 0;
    int w = 0, h = 0;
    if (rgb != NULL && !(reply(line, sizeof line) && strncmp(line, "live:frame ", 11) == 0 && live_frame_read(shm->data, &seen, rgb, cap, &w, &h) == 1))
        free(rgb), rgb = NULL;
    command(LIVE_QUIT, NULL, 0);
    close(to_game);
    while (reply(line, sizeof line)) {}
    fclose(from_game);
    CHECK(waitpid(child, NULL, 0) == child);
    return rgb;
}

/* the time of day and the track's light file, told to a running view: each picture is the one a race started so draws. The light effects are on for both */
static void light_commands(const char *game, const char *data, const char *work, const char *name, const LiveShm *shm)
{
    static const char CFG[] = "render_scale=1\n", DUSK[] = "render_scale=1\nlight_time=dusk\n";
    char user[1100];
    player(user, sizeof user, work, "live", CFG, NULL);
    static const char LIGHT[] = "track AL1\ntime B\n  brightness 0 1000 40 all\n";
    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    uint8_t *const rgb = malloc(cap), *const day = malloc(cap);
    char line[512];
    uint32_t seen = 0;
    int w = 0, h = 0;
    CHECK_EQ_INT(setenv("TNFS_LIGHT_EFFECTS", "1", 1), 0);
    uint8_t *const dusk = started_with(game, data, work, "dusk", DUSK, NULL, name, shm, cap);
    uint8_t *const ruled = started_with(game, data, work, "ruled", CFG, LIGHT, name, shm, cap);
    live_frame_init(shm->data);
    const pid_t child = start(game, data, user, NULL, name);
    CHECK(child > 0);
    CHECK(reply(line, sizeof line));
    CHECK(strncmp(line, "live:frame ", 11) == 0);
    CHECK_EQ_INT(live_frame_read(shm->data, &seen, day, cap, &w, &h), 1);
    const size_t bytes = (size_t)w * h * 3;
    CHECK(dusk != NULL && !same_window(dusk, day, w, h));
    CHECK(ruled != NULL && !same_window(ruled, day, w, h));
    if (dusk != NULL && ruled != NULL) {
        frame_of(LIVE_TOD, (const int32_t[1]){ 2 }, 1, NULL, 0, shm, &seen, rgb, cap, &w, &h);
        CHECK(same_window(rgb, dusk, w, h));
        frame_of(LIVE_TOD, (const int32_t[1]){ 0 }, 1, NULL, 0, shm, &seen, rgb, cap, &w, &h);
        CHECK_MEM(rgb, day, bytes);
        frame_of(LIVE_LIGHT, NULL, 0, (const uint8_t *)LIGHT, strlen(LIGHT), shm, &seen, rgb, cap, &w, &h);
        CHECK(same_window(rgb, ruled, w, h));
        /* the text given stays over a change of time */
        frame_of(LIVE_TOD, (const int32_t[1]){ 2 }, 1, NULL, 0, shm, &seen, rgb, cap, &w, &h);
        frame_of(LIVE_TOD, (const int32_t[1]){ 0 }, 1, NULL, 0, shm, &seen, rgb, cap, &w, &h);
        CHECK(same_window(rgb, ruled, w, h));
        frame_of(LIVE_LIGHT, NULL, 0, (const uint8_t *)"", 0, shm, &seen, rgb, cap, &w, &h);
        CHECK_MEM(rgb, day, bytes);
        command_data(LIVE_LIGHT, (const uint8_t *)"not a light", 11);
        CHECK(reply(line, sizeof line));
        CHECK(strncmp(line, "live:error light", 16) == 0);
    }
    command(LIVE_QUIT, NULL, 0);
    close(to_game);
    while (reply(line, sizeof line)) {}
    fclose(from_game);
    int status = -1;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK_EQ_INT(unsetenv("TNFS_LIGHT_EFFECTS"), 0);
    free(dusk), free(ruled), free(rgb), free(day);
}

/* the same rows of two frames, as the mean difference of a channel (0..255) */
static double window_distance(const uint8_t *a, const uint8_t *b, int w, int h)
{
    const size_t row = (size_t)w * 3, scale = (size_t)h / 480, from = 32 * scale * row, to = 416 * scale * row;
    double sum = 0;
    for (size_t i = from; i < to; i++) sum += a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
    return to > from ? sum / (double)(to - from) : 0;
}

/* the picture of the road at `node` in a view started with such a folder (the light text is the second engine's file); `cfg` says the time */
static void road_at_start(const char *game, const char *data, const char *user, const char *mods, const char *name, const LiveShm *shm, int32_t node, uint8_t *rgb, size_t cap, int *w, int *h)
{
    char line[512] = "";
    uint32_t seen = 0;
    live_frame_init(shm->data);
    const pid_t child = start(game, data, user, mods, name);
    CHECK(reply(line, sizeof line));
    CHECK_EQ_INT(live_frame_read(shm->data, &seen, rgb, cap, w, h), 1);
    frame_of(LIVE_CHASE, (const int32_t[2]){ node, 0 }, 2, NULL, 0, shm, &seen, rgb, cap, w, h);
    command(LIVE_QUIT, NULL, 0);
    close(to_game);
    while (reply(line, sizeof line)) {}
    fclose(from_game);
    CHECK(waitpid(child, NULL, 0) == child);
}

/* the second light engine: a tunnel's lighter textures follow the time told, the light text given and a track sent again */
static void texture_gains(const char *game, const char *data, const char *work, const char *name, const LiveShm *shm)
{
    enum { IN_TUNNEL = 1838, CASES = 3 };
    static const char GAINS[] = "track AL1\ntunnel 1836 1847 gradient 1\ntexture_gain 21 6 night\ntexture_gain 22 6 night\ntexture_gain 23 6 night\ntexture_gain 25 6 night\ntexture_gain 27 6 night\n"
                                "time A\n  tunnel_look 60\ntime N\n  tunnel_look 60\n";
    static const char MORE[] = "track AL1\ntunnel 1836 1847 gradient 1\ntexture_gain 21 6\ntexture_gain 22 6\ntexture_gain 23 6\ntexture_gain 25 6\ntexture_gain 27 6\n"
                               "time A\n  tunnel_look 60\ntime N\n  tunnel_look 60\n";
    static const struct { const char *tag, *cfg, *light; } OF[CASES] = {
        { "gain-day", "render_scale=1\nlight_engine=2\nlight_time=day\n", GAINS },
        { "gain-night", "render_scale=1\nlight_engine=2\nlight_time=night\n", GAINS },
        { "gain-more", "render_scale=1\nlight_engine=2\nlight_time=day\n", MORE },
    };
    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    uint8_t *want[CASES], *const rgb = malloc(cap);
    char user[CASES][1100], mods[1200], line[512];
    int w = 0, h = 0;
    CHECK_EQ_INT(setenv("TNFS_LIGHT_EFFECTS", "1", 1), 0);
    for (int i = 0; i < CASES; i++) {
        char from[1400], to[1400];
        player(user[i], sizeof user[i], work, OF[i].tag, OF[i].cfg, OF[i].light);
        snprintf(mods, sizeof mods, "%s/mods", user[i]);
        snprintf(from, sizeof from, "%s/track_light/AL1.txt", mods);
        snprintf(to, sizeof to, "%s/track_light/AL1.engine2.txt", mods);
        CHECK_EQ_INT(rename(from, to), 0);
        want[i] = malloc(cap);
        road_at_start(game, data, user[i], mods, name, shm, IN_TUNNEL, want[i], cap, &w, &h);
    }
    CHECK(window_distance(want[0], want[1], w, h) > 10);
    CHECK(!same_window(want[0], want[2], w, h));   /* the gain is seen from here */
    uint32_t seen = 0;
    snprintf(mods, sizeof mods, "%s/mods", user[0]);
    live_frame_init(shm->data);
    const pid_t child = start(game, data, user[0], mods, name);
    CHECK(reply(line, sizeof line));
    frame_of(LIVE_CHASE, (const int32_t[2]){ IN_TUNNEL, 0 }, 2, NULL, 0, shm, &seen, rgb, cap, &w, &h);
    CHECK(same_window(rgb, want[0], w, h));
    for (int turn = 0; turn < 2; turn++) {   /* twice: the copies are made from the painted textures, not from copies */
        frame_of(LIVE_TOD, (const int32_t[1]){ 3 }, 1, NULL, 0, shm, &seen, rgb, cap, &w, &h);
        CHECK(window_distance(rgb, want[1], w, h) < 1);   /* a view told it is night differs from one started at night by a step of the palette here and there, with no gain in the file too */
        frame_of(LIVE_TOD, (const int32_t[1]){ 0 }, 1, NULL, 0, shm, &seen, rgb, cap, &w, &h);
        CHECK(same_window(rgb, want[0], w, h));
    }
    frame_of(LIVE_LIGHT, NULL, 0, (const uint8_t *)MORE, strlen(MORE), shm, &seen, rgb, cap, &w, &h);
    CHECK(same_window(rgb, want[2], w, h));
    /* the track sent again brings its painted textures: the copies are made again when it settles */
    char tri_path[1024];
    snprintf(tri_path, sizeof tri_path, "%s/SIMDATA/MISC/AL1.TRI", data);
    size_t tri_size = 0;
    uint8_t *const tri_bytes = read_all(tri_path, &tri_size);
    CHECK(tri_bytes != NULL);
    if (tri_bytes != NULL) {
        frame_of(LIVE_TRI, NULL, 0, tri_bytes, tri_size, shm, &seen, rgb, cap, &w, &h);
        frame_of(LIVE_SETTLE, NULL, 0, NULL, 0, shm, &seen, rgb, cap, &w, &h);
        CHECK(same_window(rgb, want[2], w, h));
        /* a track with other textures in the tunnel: two tracks sent before one settles leave nothing of the first (the third's bytes can stand where the first's did) */
        uint8_t *const edited = read_all(tri_path, &tri_size), *const other = malloc(cap);
        Tri tri;
        CHECK(edited != NULL && tri_open(&tri, edited, tri_size) == TRI_OK);
        if (edited != NULL && tri_open(&tri, edited, tri_size) == TRI_OK) {
            for (uint32_t s = IN_TUNNEL / 4 - 1; s < IN_TUNNEL / 4 + 3 && s < tri.segment_count; s++) memset(tri_segment_textures(&tri, s), tri_segment_textures(&tri, 0)[0], 10);
            frame_of(LIVE_TRI, NULL, 0, edited, tri_size, shm, &seen, rgb, cap, &w, &h);
            frame_of(LIVE_SETTLE, NULL, 0, NULL, 0, shm, &seen, other, cap, &w, &h);
            CHECK(!same_window(other, want[2], w, h));
            for (int turn = 0; turn < 2; turn++) {
                frame_of(LIVE_TRI, NULL, 0, tri_bytes, tri_size, shm, &seen, rgb, cap, &w, &h);
                frame_of(LIVE_SETTLE, NULL, 0, NULL, 0, shm, &seen, rgb, cap, &w, &h);
                CHECK(same_window(rgb, want[2], w, h));
                frame_of(LIVE_TRI, NULL, 0, tri_bytes, tri_size, shm, &seen, rgb, cap, &w, &h);
                frame_of(LIVE_TRI, NULL, 0, edited, tri_size, shm, &seen, rgb, cap, &w, &h);
                frame_of(LIVE_SETTLE, NULL, 0, NULL, 0, shm, &seen, rgb, cap, &w, &h);
                CHECK(same_window(rgb, other, w, h));
            }
        }
        free(edited), free(other);
    }
    free(tri_bytes);
    command(LIVE_QUIT, NULL, 0);
    close(to_game);
    while (reply(line, sizeof line)) {}
    fclose(from_game);
    int status = -1;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK_EQ_INT(unsetenv("TNFS_LIGHT_EFFECTS"), 0);
    for (int i = 0; i < CASES; i++) free(want[i]);
    free(rgb);
}

/* the player's render scale 3 would be 2562 x 1440, over the shared frame's size: the view is drawn at 2 */
static void big_scale(const char *game, const char *data, const char *user, const char *name, const LiveShm *shm)
{
    live_frame_init(shm->data);
    CHECK_EQ_INT(setenv("TNFS_RENDER_SCALE", "3", 1), 0);
    const pid_t child = start(game, data, user, NULL, name);
    CHECK_EQ_INT(unsetenv("TNFS_RENDER_SCALE"), 0);
    const size_t cap = (size_t)LIVE_FRAME_W * LIVE_FRAME_H * 3;
    uint8_t *const rgb = malloc(cap);
    char line[512] = "";
    uint32_t seen = 0;
    int w = 0, h = 0;
    CHECK(reply(line, sizeof line));
    CHECK(strncmp(line, "live:frame ", 11) == 0);
    CHECK_EQ_INT(live_frame_read(shm->data, &seen, rgb, cap, &w, &h), 1);
    CHECK_EQ_INT(w, 1708);
    command(LIVE_QUIT, NULL, 0);
    close(to_game);
    while (reply(line, sizeof line)) {}
    fclose(from_game);
    CHECK(waitpid(child, NULL, 0) == child);
    free(rgb);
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
    char user[1024], run[4096], name[32], line[512];
    snprintf(user, sizeof user, "%s/user", work);
    snprintf(run, sizeof run, "mkdir -p '%s'", user);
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
    const pid_t child = start(game, data, user, NULL, name);

    CHECK(reply(line, sizeof line));
    CHECK(strncmp(line, "live:frame ", 11) == 0);
    CHECK_EQ_INT(live_frame_read(shm.data, &seen, first, cap, &w, &h), 1);
    CHECK(track_nodes > NODE);
    CHECK_EQ_INT(w * 480, h * 854);   /* 16:9, whatever the player's format says */
    /* the whole frame is drawn: no rows left black for a race's HUD */
    const size_t row = (size_t)w * 3;
    CHECK(drawn(first, row) && drawn(first + ((size_t)h - 1) * row, row));
    top_is_clear(first, w);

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

    /* rgb is node NODE's view from here on: A */
    uint8_t *const other = malloc(cap);
    const size_t bytes = (size_t)w * h * 3;
    frame_of(LIVE_CHASE, (const int32_t[2]){ NODE, 0 }, 2, NULL, 0, &shm, &seen, other, cap, &w, &h);
    CHECK_MEM(other, rgb, bytes);
    /* a lane to the right of the middle */
    frame_of(LIVE_CHASE, (const int32_t[2]){ NODE, 3 << 16 }, 2, NULL, 0, &shm, &seen, other, cap, &w, &h);
    CHECK(memcmp(other, rgb, bytes) != 0);
    /* a node before the start is the start */
    uint8_t *const start_view = malloc(cap);
    frame_of(LIVE_CHASE, (const int32_t[2]){ 0, 0 }, 2, NULL, 0, &shm, &seen, start_view, cap, &w, &h);
    frame_of(LIVE_CHASE, (const int32_t[2]){ -5, 0 }, 2, NULL, 0, &shm, &seen, other, cap, &w, &h);
    CHECK_MEM(other, start_view, bytes);
    frame_of(LIVE_CHASE, (const int32_t[2]){ NODE, 0 }, 2, NULL, 0, &shm, &seen, other, cap, &w, &h);
    CHECK_MEM(other, rgb, bytes);

    /* a new track: the picture follows it, and the old one brings A back */
    char tri_path[1024];
    snprintf(tri_path, sizeof tri_path, "%s/SIMDATA/MISC/AL1.TRI", data);
    size_t tri_size = 0;
    uint8_t *const tri_bytes = read_all(tri_path, &tri_size), *const edited = read_all(tri_path, &tri_size);
    CHECK(tri_bytes != NULL && edited != NULL);
    if (tri_bytes != NULL && edited != NULL) {
        raise_ground(edited, tri_size);
        frame_of(LIVE_TRI, NULL, 0, edited, tri_size, &shm, &seen, other, cap, &w, &h);
        CHECK(memcmp(other, rgb, bytes) != 0);
        frame_of(LIVE_SETTLE, NULL, 0, NULL, 0, &shm, &seen, other, cap, &w, &h);
        CHECK(memcmp(other, rgb, bytes) != 0);
        frame_of(LIVE_TRI, NULL, 0, tri_bytes, tri_size, &shm, &seen, other, cap, &w, &h);
        frame_of(LIVE_SETTLE, NULL, 0, NULL, 0, &shm, &seen, other, cap, &w, &h);
        CHECK_MEM(other, rgb, bytes);
        /* a track one segment shorter: no read past the old light */
        size_t short_size = 0;
        uint8_t *const cut = shorter(tri_bytes, tri_size, &short_size);
        CHECK(cut != NULL);
        if (cut != NULL) {
            frame_of(LIVE_TRI, NULL, 0, cut, short_size, &shm, &seen, other, cap, &w, &h);
            frame_of(LIVE_SETTLE, NULL, 0, NULL, 0, &shm, &seen, other, cap, &w, &h);
            frame_of(LIVE_TRI, NULL, 0, tri_bytes, tri_size, &shm, &seen, other, cap, &w, &h);
        }
        free(cut);
    }
    /* what is no track is refused and the view goes on */
    command_data(LIVE_TRI, (const uint8_t *)"not a track", 11);
    CHECK(reply(line, sizeof line));
    CHECK(strncmp(line, "live:error tri", 14) == 0);
    /* a free camera: 2 m over node NODE, looking down the road, then back up it */
    Tri tri;
    TriNode at;
    if (tri_bytes != NULL && tri_open(&tri, tri_bytes, tri_size) == TRI_OK && tri_node(&tri, NODE, &at) == TRI_OK) {
        const int32_t ahead = (int32_t)at.orientation * 0x400, back = (ahead + 0x800000) & 0xffffff;
        const int32_t cam[6] = { at.position.x, at.position.y + (2 << 16), at.position.z, ahead, 0, 0 };
        uint8_t *const free_view = malloc(cap);
        frame_of(LIVE_CAM, cam, 6, NULL, 0, &shm, &seen, free_view, cap, &w, &h);
        CHECK(memcmp(free_view, rgb, bytes) != 0);
        frame_of(LIVE_CAM, cam, 6, NULL, 0, &shm, &seen, other, cap, &w, &h);
        CHECK_MEM(other, free_view, bytes);
        command(LIVE_PICK, (const int32_t[2]){ w / 2, h * 6 / 10 }, 2);
        CHECK(reply(line, sizeof line));
        CHECK(strncmp(line, "live:frame ", 11) == 0);
        CHECK(reply(line, sizeof line));
        CHECK_EQ_INT(sscanf(line, "live:pick %d %d %d %d", &kind, &node, &column, &object), 4);
        CHECK_EQ_INT(kind, 1);
        CHECK(node >= NODE && node <= NODE + 40);
        CHECK_EQ_INT(live_frame_read(shm.data, &seen, other, cap, &w, &h), 1);
        const int32_t turned[6] = { cam[0], cam[1], cam[2], back, 0, 0 };
        frame_of(LIVE_CAM, turned, 6, NULL, 0, &shm, &seen, other, cap, &w, &h);
        CHECK(memcmp(other, free_view, bytes) != 0);
        command(LIVE_PICK, (const int32_t[2]){ w / 2, h * 6 / 10 }, 2);
        while (reply(line, sizeof line) && sscanf(line, "live:pick %d %d %d %d", &kind, &node, &column, &object) != 4) {}
        CHECK_EQ_INT(kind, 1);   /* the road behind is drawn too */
        CHECK(node < NODE && node >= NODE - 40);
        CHECK_EQ_INT(live_frame_read(shm.data, &seen, other, cap, &w, &h), 1);
        /* following a node again is the picture it was */
        frame_of(LIVE_CHASE, (const int32_t[2]){ NODE, 0 }, 2, NULL, 0, &shm, &seen, other, cap, &w, &h);
        CHECK_MEM(other, rgb, bytes);
        free(free_view);
    }
    free(tri_bytes), free(edited), free(other), free(start_view);

    command(LIVE_QUIT, NULL, 0);
    close(to_game);
    while (reply(line, sizeof line)) {}
    int status = -1;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    fclose(from_game);
    light_commands(game, data, work, name, &shm);
    texture_gains(game, data, work, name, &shm);
    big_scale(game, data, user, name, &shm);
    live_shm_close(&shm);
    free(rgb), free(first);
    return TEST_REPORT();
}
