#include "live_client.h"
#include "light_engine_file.h"

#include "live/live_frame.h"
#include "live/live_wire.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static unsigned long process_id(void) { return (unsigned long)GetCurrentProcessId(); }
static void nap(int ms) { Sleep((DWORD)ms); }
#else
#include <unistd.h>
static unsigned long process_id(void) { return (unsigned long)getpid(); }
static void nap(int ms) { usleep((useconds_t)ms * 1000); }
#endif

enum { STOP_WAIT_MS = 2000 };

/* the game's environment: the caller's without TNFS_* and SDL_* (a variable of the person's cannot change the view), with no window and no sound */
static char **environment(char *const *base, char *stage, const LiveConditions *conditions, char *rows, char *masks)
{
    /* always said: without them the game takes the person's own time and weather, and the morning art */
    static char *const times[] = { "TNFS_LIGHT_TIME=day", "TNFS_LIGHT_TIME=dawn", "TNFS_LIGHT_TIME=dusk", "TNFS_LIGHT_TIME=night" };
    static char *const weathers[] = { "TNFS_WEATHER=clear", "TNFS_WEATHER=fog", "TNFS_WEATHER=rain", "TNFS_WEATHER=storm" };
    static char *const rally[] = { "TNFS_RALLY=1", "TNFS_RALLY_ART=1" };
    static char *const own[] = { "TNFS_MIDDAY=1", "SDL_VIDEO_DRIVER=dummy", "SDL_AUDIO_DRIVER=dummy", "SDL_AUDIODRIVER=dummy" };
    const size_t owned = sizeof own / sizeof *own;
    size_t n = 0;
    while (base != NULL && base[n] != NULL) ++n;
    char **const envp = malloc((n + owned + 10) * sizeof *envp);
    if (envp == NULL) return NULL;
    size_t kept = 0;
    for (size_t i = 0; i < n; ++i)
        if (strncmp(base[i], "TNFS_", 5) != 0 && strncmp(base[i], "SDL_", 4) != 0) envp[kept++] = base[i];
    for (size_t i = 0; i < owned; ++i) envp[kept++] = own[i];
    if (stage != NULL) envp[kept++] = stage;
    if (rows != NULL) envp[kept++] = rows;
    if (masks != NULL) envp[kept++] = masks;
    envp[kept++] = times[conditions->time & 3];
    envp[kept++] = weathers[conditions->weather & 3];
    if (conditions->mirror) envp[kept++] = "TNFS_MIRROR=1";
    if (conditions->rally) envp[kept++] = rally[0], envp[kept++] = rally[1];
    if (light_engine_pref_env() != NULL) envp[kept++] = light_engine_pref_env();
    envp[kept] = NULL;
    return envp;
}

int live_client_start(LiveClient *c, const LiveClientSetup *s, char *const *base, char *why, size_t why_cap)
{
    static unsigned starts;
    char name[32];
    snprintf(name, sizeof name, "tnfs-live-%lu-%u", process_id(), ++starts);
    if (!live_shm_create(&c->shm, name, live_frame_bytes())) {
        snprintf(why, why_cap, "could not make the shared picture");
        return 0;
    }
    live_frame_init(c->shm.data);
    c->seen = 0;
    c->line_len = 0;
    c->frame_seen = 0;
    c->frames = c->picks = c->refused = 0;
    c->nodes = 0;
    c->at_node = -1;
    c->car_model = -1;
    c->cars = 0;
    char car[16];
    snprintf(car, sizeof car, "%d", s->car);
    char *argv[14];
    int n = 0;
    argv[n++] = (char *)s->game;
    argv[n++] = "--data";
    argv[n++] = (char *)s->data;
    argv[n++] = "--user";
    argv[n++] = (char *)s->user;
    if (s->mods != NULL) argv[n++] = "--mods", argv[n++] = (char *)s->mods;
    argv[n++] = "--live";
    argv[n++] = (char *)s->stem;
    argv[n++] = name;
    argv[n++] = "--car", argv[n++] = car;   /* always: the player's own choice would not match Studio's list */
    argv[n] = NULL;
    char stage[32];
    snprintf(stage, sizeof stage, "TNFS_DRIVE_STAGE=%d", s->stage);
    char rows[1100];
    if (s->rows != NULL) snprintf(rows, sizeof rows, "TNFS_LIGHT_ROWS_BEFORE=%s", s->rows);
    char masks[1100] = "";
    if (s->masks != NULL) snprintf(masks, sizeof masks, "TNFS_TRACK_MASKS=%s", s->masks);
    char **const envp = environment(base, s->stage > 0 ? stage : NULL, &s->conditions, s->rows != NULL ? rows : NULL, s->masks != NULL ? masks : NULL);
    int started = 0;
    if (envp == NULL) snprintf(why, why_cap, "out of memory");
    else started = proc_start_input(&c->run, argv, envp, NULL, why, why_cap);
    free(envp);
    if (!started) live_shm_close(&c->shm);
    return started;
}

static void reply(LiveClient *c, const char *line)
{
    unsigned frame;
    int k, node, column, object, heading, car, x, z;
    if (sscanf(line, "live:frame %u", &frame) == 1) {
        c->frames = frame;
    } else if (sscanf(line, "live:pick %d %d %d %d", &k, &node, &column, &object) == 4) {
        c->pick_kind = k, c->pick_node = node, c->pick_column = column, c->pick_object = object;
        ++c->picks;
    } else if (sscanf(line, "live:at %d %d %d %d %d", &node, &k, &column, &object, &heading) == 5) {
        c->at_node = node, c->at_pos[0] = k, c->at_pos[1] = column, c->at_pos[2] = object, c->at_heading = heading;
    } else if (sscanf(line, "live:car %d %d %d %d", &car, &x, &z, &heading) == 4) {
        c->car_model = car, c->car_at[0] = x, c->car_at[1] = z, c->car_heading = heading;
        ++c->cars;
    } else if (sscanf(line, "live:nodes %d", &node) == 1) {
        c->nodes = node;
    } else if (strcmp(line, "live:error tri") == 0 || strcmp(line, "live:error light") == 0) {
        ++c->refused;
    }
}

int live_client_poll(LiveClient *c)
{
    const int running = proc_poll(&c->run);
    size_t fresh = c->run.log_total - c->seen;
    c->seen = c->run.log_total;
    if (fresh > c->run.log_len) {   /* more came than the log keeps: what is left starts anywhere */
        fresh = c->run.log_len;
        c->line_len = 0;
    }
    for (size_t i = c->run.log_len - fresh; i < c->run.log_len; ++i) {
        const char ch = c->run.log[i];
        if (ch == '\n') {
            while (c->line_len > 0 && c->line[c->line_len - 1] == '\r') --c->line_len;
            c->line[c->line_len] = '\0';
            reply(c, c->line);
            c->line_len = 0;
        } else if (c->line_len + 1 < sizeof c->line) {
            c->line[c->line_len++] = ch;
        }
    }
    return running;
}

int live_client_frame(LiveClient *c, uint8_t *rgb, size_t cap, int *w, int *h)
{
    return c->shm.data != NULL && live_frame_read(c->shm.data, &c->frame_seen, rgb, cap, w, h);
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

static int send_data(LiveClient *c, LiveType type, const void *data, size_t size)
{
    if (size >= LIVE_WIRE_MAX) return 0;
    uint8_t head[5];
    put32(head, (uint32_t)size + 1);
    head[4] = (uint8_t)type;
    return proc_write(&c->run, head, sizeof head) && (size == 0 || proc_write(&c->run, data, size));
}

static int send_numbers(LiveClient *c, LiveType type, const int32_t *v, int n)
{
    uint8_t payload[24];
    for (int i = 0; i < n; ++i) put32(payload + 4 * i, (uint32_t)v[i]);
    return send_data(c, type, payload, (size_t)n * 4);
}

int live_client_chase(LiveClient *c, int32_t node, int32_t lane)
{
    return send_numbers(c, LIVE_CHASE, (const int32_t[2]){ node, lane }, 2);
}

int live_client_at(LiveClient *c, int32_t node) { return send_numbers(c, LIVE_AT, (const int32_t[1]){ node }, 1); }

int live_client_car(LiveClient *c, int32_t node, int32_t lane, int32_t turn) { return send_numbers(c, LIVE_CAR, (const int32_t[3]){ node, lane, turn }, 3); }

int live_client_look(LiveClient *c, int view, int car_shown, int headlights_off)
{
    return send_numbers(c, LIVE_LOOK, (const int32_t[3]){ view, car_shown, headlights_off }, 3);
}

int live_client_cam(LiveClient *c, int32_t x, int32_t y, int32_t z, int32_t yaw, int32_t pitch)
{
    return send_numbers(c, LIVE_CAM, (const int32_t[6]){ x, y, z, yaw, pitch, 0 }, 6);
}

int live_client_tri(LiveClient *c, const void *tri, size_t size) { return send_data(c, LIVE_TRI, tri, size); }

int live_client_light(LiveClient *c, const void *text, size_t size) { return send_data(c, LIVE_LIGHT, text, size); }

int live_client_settle(LiveClient *c) { return send_data(c, LIVE_SETTLE, NULL, 0); }

int live_client_tod(LiveClient *c, int time) { return send_numbers(c, LIVE_TOD, (const int32_t[1]){ time }, 1); }

int live_client_pick(LiveClient *c, int x, int y)
{
    return send_numbers(c, LIVE_PICK, (const int32_t[2]){ x, y }, 2);
}

int live_client_busy(const LiveClient *c) { return proc_pending(&c->run) > 0; }

void live_client_stop(LiveClient *c)
{
    if (c->run.running && send_data(c, LIVE_QUIT, NULL, 0))
        for (int t = 0; t < STOP_WAIT_MS && live_client_poll(c); t += 10) nap(10);
    proc_free(&c->run);
    live_shm_close(&c->shm);
}
