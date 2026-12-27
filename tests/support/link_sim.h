/* Several machines' link games in one process (link_sim.c): the executable's link files (game/frontend/link_*.c) and the game logic they call, each machine
 * a node on the in-memory network (net_sock_mem.h) and its one clock. Each node runs its own script, the menus' calls in the order the game makes them, on its
 * own thread; one baton lets exactly one thread run, and a wait of the game (link_service's input_pump, platform_sleep_ms) hands it to the next node in a fixed
 * order, so a run is the same every time for one seed. The node that takes the baton has its variables put back first: every table of link_node.h and the
 * sim's own per-machine words (link_sim_parts), at their addresses, the last holder's saved. The clock goes on 1 ms each time the baton has gone round. */
#ifndef TNFS_LINK_SIM_H
#define TNFS_LINK_SIM_H

#include "tests/support/net_sock_mem.h"

#include <stddef.h>
#include <stdint.h>

enum {
    LINK_SIM_NODES = 4,     /* machines 1 .. 4, at 10.0.0.n */
    LINK_SIM_PORT = 9495,   /* every node's LAN port, as the game's own */
    LINK_SIM_MARKS = 128,
    LINK_SIM_MARK = 96
};

typedef void (*LinkSimScript)(void *ctx);

/* A new world: the network reset with `seed` and `faults`, no nodes */
void link_sim_start(uint64_t seed, NetMemFaults faults);
uint64_t link_sim_seed(void);                     /* the run's seed: the race's players steer from it */
/* Node n (1 .. LINK_SIM_NODES) runs `script` once the run starts; when it returns, the node goes on serving its link (a game in its menu) until stopped */
void link_sim_spawn(int n, const char *player, LinkSimScript script, void *ctx);
/* The nodes run until done(ctx) says 1 (asked each round, no node's variables in) or the clock passed `limit_ms`: 1 when done said so */
int link_sim_run(int (*done)(void *ctx), void *ctx, uint32_t limit_ms);
/* Node n is gone at once, with no goodbye (its sockets dead, its thread never runs again) */
void link_sim_kill(int n);
/* The nodes' threads end; every node's heap stays reachable from its saved variables */
void link_sim_stop(void);

/* Inside a script: the node running, and a wait of `ms` serving the link meanwhile (a menu's loop) */
int link_sim_self(void);
void link_sim_idle(uint32_t ms);
uint32_t link_sim_ms(void);

/* What each node was told and did: its banners (glue_banner_wait), the marks its script left (link_sim_mark), the race messages its drive was given */
void link_sim_mark(const char *format, ...);
int link_sim_marked(int n, const char *prefix);   /* how many of node n's marks and banners start so */
const char *link_sim_mark_at(int n, int i);       /* node n's i-th mark or banner, NULL past the last */
int link_sim_spawned(int n);                      /* 1 once node n was spawned in this run */
const char *link_sim_last(int n);                 /* node n's last mark or banner, "" when none */
/* The game's own marks are node marks too, as logged ("mark:net_reopen"), and its "seat of the guest", "race given up" and "a link's window" lines. A text no machine may log (a key): how many lines had it */
void link_sim_secret(const char *text);
int link_sim_secret_logged(void);
/* The race (tests/support/link_sim_race.c), called by a node after link_race_begin: the drive's link calls without the cars, `frames` frames
 * of inputs going round, then the end. Marks "racing", then "race_over" or "race_dropped" (and "net_lost" once, the drive's lost notice) */
enum { LINK_SIM_RACE_NONE, LINK_SIM_RACE_OVER, LINK_SIM_RACE_DROPPED };
int link_sim_drive_race(int frames);
/* The same, held once before frame `at` for `ms` ms (marks "stalled"): the whole loop asleep, the transport too (a dragged window, a slow
 * disk). With `quit`
 * instead, the player opens the pause menu at that frame and ends the game from it (marks "paused"); every machine's menu opens with it
 * (game/race/race_menu.c, drawn nowhere: marks "menu", then "menu_end") */
typedef struct { int at; uint32_t ms; int quit; } LinkSimHold;
int link_sim_drive_race_held(int frames, const LinkSimHold *hold);
int link_sim_race_schedules(int n);               /* the pause menu's messages (kind 3) node n's race was sent */
uint32_t link_sim_race_inputs(int n);             /* a hash of every player's input word each frame of node n's race took */
enum { LINK_SIM_RACE_FRAMES = 640 };            /* the frames whose hash and words each node keeps */
int link_sim_race_frames(int n);                  /* the frames node n's race ran */
int link_sim_race_wheeled(int n, int player);       /* frames of node n's race a player's wheel value was applied in */
int32_t link_sim_race_wait_ticks(int n);        /* the wait node n's race was primed with (the exchange's *wait_ticks) */
/* The next race of the node running enters its exchange with this wait, as the game's link_wait_ticks keeps the last race's */
void link_sim_race_left_wait(int32_t ticks);
int link_sim_race_burst(int n);                   /* the most frames node n's race ran in one pass of its loop (drive_clock_due's steps due) */
uint32_t link_sim_race_frame_hash(int n, int frame);   /* link_sim_race_inputs after that frame of node n's race (0 past its end) */
/* What node n's race took at a frame, for its cars (tests/support/link_car.h): each player's word, and the drive's tick count after the link's
 * tick (drive_run.c's start clock); 0 past its end */
uint32_t link_sim_race_word(int n, int frame, int player);
int32_t link_sim_race_ticks(int n, int frame);
/* node n's side of its race: the host's seed it got, the humans, its car's slot and its host word (track_viewer.c's link race) */
typedef struct { uint32_t seed; int32_t humans, slot, host; } LinkSimRaceSide;
LinkSimRaceSide link_sim_race_side(int n);
void link_sim_print(int n);                       /* node n's marks to stderr (a failed check's context) */

/* Look at node n's variables from the run's own thread, between runs: in until link_sim_look(0) */
void link_sim_look(int n);

/* A hash of the network (net_mem_hash: every packet, kill and clock step) and every node's marks: the same seed and scripts give the same one */
uint64_t link_sim_hash(void);

#endif
