/* Several machines' link games in one process (link_sim.h): the nodes' threads, the baton, the variables swapped at each hand-off, and what the link files
 * take from the menus, the drive and the platform (recorded per node, or the in-memory network's clock). */
#include "tests/support/link_sim.h"

#include "game/frontend/frontend.h"
#include "game/frontend/link_node.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/platform/platform.h"
#include "game/race/session_rules.h"
#include "game/sys/input.h"
#include "game/sys/port_log.h"
#include "game/sys/pointer.h"
#include "game/sys/timer.h"
#include "game/viewer/track_viewer.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* --- the executable's words the link files read, each node's own (swapped: link_sim_parts) --- */

MenuWords menu_words;
char frontend_player_name[42];

LINK_NODE_PARTS(link_sim_parts, LINK_NODE_PART(menu_words), LINK_NODE_PART(frontend_player_name));

/* every table the swap puts back: the link files' (link_node.h), then the sim's own */
static const struct {
    const LinkNodePart *parts;
    const size_t *count;
} TABLES[] = {
    { link_game_parts, &link_game_parts_count },       { link_session_parts, &link_session_parts_count },
    { link_central_parts, &link_central_parts_count }, { link_messages_parts, &link_messages_parts_count },
    { link_race_parts, &link_race_parts_count },       { link_banner_parts, &link_banner_parts_count },
    { link_mode_parts, &link_mode_parts_count },       { net_return_parts, &net_return_parts_count },
    { net_others_parts, &net_others_parts_count },     { lobby_rules_parts, &lobby_rules_parts_count },
    { session_rules_parts, &session_rules_parts_count },
    { link_sim_parts, &link_sim_parts_count },
};
enum { TABLE_COUNT = sizeof TABLES / sizeof TABLES[0] };

/* --- the nodes --- */

enum {
    STACK_BYTES = 8 << 20,    /* the flows assume a main thread's stack: a secondary one's default is 512 KB on macOS */
    WATCHDOG_S = 120          /* a node that never reaches a wait holds the baton: the run is stopped and said so, never hung */
};

typedef struct {
    int spawned, dead, finished;
    pthread_t thread;
    LinkSimScript script;
    void *ctx;
    uint8_t *saved;   /* its variables while another node runs */
    char marks[LINK_SIM_MARKS][LINK_SIM_MARK];
    int mark_count;
} Node;

static Node nodes[LINK_SIM_NODES + 1];   /* 0 is the run's own thread, which has no variables */
static uint8_t *pristine;                /* the variables before any node ran: each node's first */
static size_t total;
static pthread_mutex_t baton_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t baton_moved = PTHREAD_COND_INITIALIZER;
static int turn;        /* the node that may run */
static int loaded;      /* the node whose variables are in (0: the pristine ones) */
static int quitting;

static void copy_parts(uint8_t *to_buffer, int out)
{
    size_t at = 0;
    for (size_t t = 0; t < TABLE_COUNT; t++)
        for (size_t i = 0; i < *TABLES[t].count; i++) {
            const LinkNodePart *const p = &TABLES[t].parts[i];
            if (out) memcpy(to_buffer + at, p->at, p->size);
            else memcpy(p->at, to_buffer + at, p->size);
            at += p->size;
        }
}

/* with the baton held: node n's variables in, the last holder's kept */
static void swap_to(int n)
{
    if (loaded == n) return;
    copy_parts(loaded == 0 ? pristine : nodes[loaded].saved, 1);
    copy_parts(n == 0 ? pristine : nodes[n].saved, 0);
    loaded = n;
    if (n != 0) net_mem_node(n);
}

static int next_after(int n)
{
    for (int k = n + 1; k <= LINK_SIM_NODES; k++)
        if (nodes[k].spawned && !nodes[k].dead) return k;
    return 0;
}

static int running(void) { return turn; }

/* the baton to the next node; back when it comes round again (a dead node's thread waits here until the stop) */
static void yield(void)
{
    const int self = running();
    if (self == 0) return;   /* the run's own thread does not wait inside the game */
    pthread_mutex_lock(&baton_lock);
    turn = next_after(self);
    pthread_cond_broadcast(&baton_moved);
    while ((turn != self || nodes[self].dead) && !quitting) pthread_cond_wait(&baton_moved, &baton_lock);
    if (quitting) {
        pthread_mutex_unlock(&baton_lock);
        pthread_exit(NULL);
    }
    swap_to(self);
    pthread_mutex_unlock(&baton_lock);
}

static void *node_main(void *arg)
{
    const int self = (int)(intptr_t)arg;
    pthread_mutex_lock(&baton_lock);
    while (turn != self && !quitting) pthread_cond_wait(&baton_moved, &baton_lock);
    if (quitting) {
        pthread_mutex_unlock(&baton_lock);
        return NULL;
    }
    swap_to(self);
    pthread_mutex_unlock(&baton_lock);
    nodes[self].script(nodes[self].ctx);
    nodes[self].finished = 1;
    for (;;) link_service();   /* a game in its menu: its link served, every call a wait */
}

static void log_line(const char *line);

/* A run's copies stay reachable after it: the heap a node allocated is pointed to only from its copy, and LSan would
   report it at exit as lost. Nothing frees it; the process ends with the tests. */
static uint8_t **kept;
static size_t kept_count;

static void keep(uint8_t *copy)
{
    if (copy == NULL) return;
    uint8_t **more = realloc(kept, (kept_count + 1) * sizeof *kept);
    if (more == NULL) abort();
    kept = more;
    kept[kept_count++] = copy;
}

static uint64_t run_seed;

uint64_t link_sim_seed(void) { return run_seed; }

void link_sim_start(uint64_t seed, NetMemFaults faults)
{
    run_seed = seed;
    net_mem_reset(seed);
    net_mem_faults(faults);
    memset(nodes, 0, sizeof nodes);
    turn = 0, loaded = 0, quitting = 0;
    total = 0;
    for (size_t t = 0; t < TABLE_COUNT; t++)
        for (size_t i = 0; i < *TABLES[t].count; i++) total += TABLES[t].parts[i].size;
    keep(pristine);
    pristine = malloc(total);
    if (pristine == NULL) abort();
    copy_parts(pristine, 1);
    link_sim_secret(NULL);
    port_log_tap(log_line);
}

void link_sim_spawn(int n, const char *player, LinkSimScript script, void *ctx)
{
    if (n < 1 || n > LINK_SIM_NODES || nodes[n].spawned) abort();
    Node *const d = &nodes[n];
    d->saved = malloc(total);
    if (d->saved == NULL) abort();
    memcpy(d->saved, pristine, total);
    /* the player's name in its own copy: frontend_player_name is one of link_sim_parts */
    size_t at = 0;
    for (size_t t = 0; t < TABLE_COUNT; t++)
        for (size_t i = 0; i < *TABLES[t].count; i++) {
            if (TABLES[t].parts[i].at == frontend_player_name) snprintf((char *)d->saved + at, sizeof frontend_player_name, "%s", player);
            at += TABLES[t].parts[i].size;
        }
    d->script = script, d->ctx = ctx, d->spawned = 1;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, STACK_BYTES);
    if (pthread_create(&d->thread, &attr, node_main, (void *)(intptr_t)n) != 0) abort();
    pthread_attr_destroy(&attr);
}

static void watchdog_fail(void)
{
    fprintf(stderr, "link_sim: node %d held the baton %d s without a wait (at %u ms)\n", turn, WATCHDOG_S, (unsigned)net_mem_now_ms());
    for (int n = 1; n <= LINK_SIM_NODES; n++)
        if (nodes[n].spawned) link_sim_print(n);
    net_mem_trace(stderr, 40);
    abort();
}

int link_sim_run(int (*done)(void *ctx), void *ctx, uint32_t limit_ms)
{
    pthread_mutex_lock(&baton_lock);
    int ok = 0;
    for (;;) {
        if (done != NULL && done(ctx)) {
            ok = 1;
            break;
        }
        if (net_mem_now_ms() >= limit_ms) break;
        const int first = next_after(0);
        if (first != 0) {
            turn = first;
            pthread_cond_broadcast(&baton_moved);
            struct timespec until;
            clock_gettime(CLOCK_REALTIME, &until);
            until.tv_sec += WATCHDOG_S;
            while (turn != 0)
                if (pthread_cond_timedwait(&baton_moved, &baton_lock, &until) != 0 && turn != 0) watchdog_fail();
        }
        net_mem_advance(1);
    }
    pthread_mutex_unlock(&baton_lock);
    return ok;
}

void link_sim_kill(int n)
{
    if (n < 1 || n > LINK_SIM_NODES || !nodes[n].spawned) return;
    nodes[n].dead = 1;
    net_mem_kill(n);
    if (running() == n) yield();   /* a script that kills its own machine stops there */
}

void link_sim_stop(void)
{
    pthread_mutex_lock(&baton_lock);
    quitting = 1;
    pthread_cond_broadcast(&baton_moved);
    pthread_mutex_unlock(&baton_lock);
    for (int n = 1; n <= LINK_SIM_NODES; n++)
        if (nodes[n].spawned) pthread_join(nodes[n].thread, NULL);
    pthread_mutex_lock(&baton_lock);
    swap_to(0);   /* the exit's hooks (link_game.c's key wipe) run on the pristine variables, never on a node's copy */
    for (int n = 1; n <= LINK_SIM_NODES; n++) keep(nodes[n].saved), nodes[n].saved = NULL;
    turn = 0;
    pthread_mutex_unlock(&baton_lock);
    port_log_tap(NULL);
}

int link_sim_self(void) { return running(); }
uint32_t link_sim_ms(void) { return net_mem_now_ms(); }

void link_sim_idle(uint32_t ms)
{
    const uint32_t until = net_mem_now_ms() + ms;
    while (net_mem_now_ms() < until) link_service();
}

void link_sim_look(int n)
{
    pthread_mutex_lock(&baton_lock);
    if (turn == 0) swap_to(n >= 0 && n <= LINK_SIM_NODES && (n == 0 || nodes[n].spawned) ? n : 0);
    pthread_mutex_unlock(&baton_lock);
}

/* --- what each node was told --- */

static void note(int n, const char *text)
{
    if (n < 1 || n > LINK_SIM_NODES) return;
    Node *const d = &nodes[n];
    if (d->mark_count < LINK_SIM_MARKS) snprintf(d->marks[d->mark_count++], LINK_SIM_MARK, "%s", text);
}

static char secret[LINK_SIM_MARK];   /* a text no machine may log (link_sim_secret) */
static int secret_logged;

/* the game's log (port_log_tap): its marks ("mark:...") and its seat lines are the node's marks, as tools/link_loopback.sh reads them in a log */
static void log_line(const char *line)
{
    if (secret[0] != 0 && strstr(line, secret) != NULL) secret_logged++;
    if (strncmp(line, "mark:", 5) != 0 && strstr(line, "seat of the guest") == NULL && strstr(line, "race given up") == NULL
        && strstr(line, "a link's window") == NULL)
        return;
    char text[LINK_SIM_MARK];
    snprintf(text, sizeof text, "%s", line);
    text[strcspn(text, "\n")] = 0;
    note(running(), text);
}

void link_sim_secret(const char *text) { snprintf(secret, sizeof secret, "%s", text != NULL ? text : ""), secret_logged = 0; }
int link_sim_secret_logged(void) { return secret_logged; }

void link_sim_mark(const char *format, ...)
{
    char text[LINK_SIM_MARK];
    va_list ap;
    va_start(ap, format);
    vsnprintf(text, sizeof text, format, ap);
    va_end(ap);
    note(running(), text);
}

int link_sim_spawned(int n) { return n >= 1 && n <= LINK_SIM_NODES && nodes[n].spawned; }

const char *link_sim_mark_at(int n, int i) { return n >= 1 && n <= LINK_SIM_NODES && i >= 0 && i < nodes[n].mark_count ? nodes[n].marks[i] : NULL; }

int link_sim_marked(int n, const char *prefix)
{
    if (n < 1 || n > LINK_SIM_NODES) return 0;
    int k = 0;
    for (int i = 0; i < nodes[n].mark_count; i++) k += strncmp(nodes[n].marks[i], prefix, strlen(prefix)) == 0;
    return k;
}

const char *link_sim_last(int n)
{
    if (n < 1 || n > LINK_SIM_NODES || nodes[n].mark_count == 0) return "";
    return nodes[n].marks[nodes[n].mark_count - 1];
}


void link_sim_print(int n)
{
    if (n < 1 || n > LINK_SIM_NODES) return;
    fprintf(stderr, "  node %d%s%s:", n, nodes[n].dead ? " (killed)" : "", nodes[n].finished ? " (script done)" : "");
    for (int i = 0; i < nodes[n].mark_count; i++) fprintf(stderr, " [%s]", nodes[n].marks[i]);
    fprintf(stderr, "\n");
}

uint64_t link_sim_hash(void)
{
    uint64_t h = net_mem_hash();
    for (int n = 1; n <= LINK_SIM_NODES; n++)
        for (int i = 0; i < nodes[n].mark_count; i++)
            for (const char *c = nodes[n].marks[i]; *c != 0; c++) h = (h ^ (uint8_t)*c) * 0x100000001b3ull;
    return h;
}

/* --- the menus', the drive's and the platform's calls the link files make --- */

/* a banner is noted; the menus' wait for its time or a key is not a network wait (the game's own loop serves no link there) */
void glue_banner_wait(void *ctx, const char *text, int32_t time)
{
    (void)ctx, (void)time;
    char line[LINK_SIM_MARK];
    snprintf(line, sizeof line, "banner:%s", text != NULL ? text : "");
    note(running(), line);
}

int32_t glue_yes_no(void *ctx, const char *text)
{
    (void)ctx;
    char line[LINK_SIM_MARK];
    snprintf(line, sizeof line, "yes_no:%s", text != NULL ? text : "");
    note(running(), line);
    return 1;
}

void glue_game_reset(void) {}
void pointer_follow(void) {}
void input_pump(void) { yield(); }

void link_mode_lobby(void) {}
void link_mode_race_starts(const SessionRules *rules) { (void)rules; }
void link_mode_left(void) {}

void link_rules_compose(const uint8_t *records, int humans, SessionRules *out) { (void)records, (void)humans, memset(out, 0, sizeof *out); }
uint8_t link_rules_paint_pick(int car) { return (void)car, 0; }
int link_rules_refuse_warrior(uint8_t *records, int humans, const SessionRules *rules) { return (void)records, (void)humans, (void)rules, 0; }


bool platform_key_down(int scancode) { return (void)scancode, false; }
uint32_t platform_ticks_ms(void) { return net_mem_now_ms(); }
uint32_t timer_ticks(void) { return net_mem_now_ms() / (1000 / TIMER_HZ); }
void platform_sleep_ms(uint32_t ms)
{
    const uint32_t until = net_mem_now_ms() + ms;
    do yield();
    while (running() != 0 && net_mem_now_ms() < until);
}

uint8_t *platform_read_file(const char *path, size_t *size) { return (void)path, (void)size, NULL; }
uint8_t *platform_read_user_file(const char *name, size_t *size) { return (void)name, (void)size, NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size) { return (void)name, (void)data, (void)size, false; }
bool platform_remove_user_file(const char *name) { return (void)name, false; }
bool platform_user_file_exists(const char *name) { return (void)name, false; }
void platform_free_file(uint8_t *data) { free(data); }
