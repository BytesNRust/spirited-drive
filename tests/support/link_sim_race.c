/* The race of a link game without the race (link_sim.h's link_sim_drive_race): what the drive does with the link (track_viewer.c, drive_run.c,
 * drive_input.c, drive_draw.c), the cars left out. Each machine's inputs go round as the drive sends them, through the game/race files the drive
 * calls (input_queue.c, input_tick.c), and the race ends on every machine after the same number of frames, as the lockstep makes it in a race. */
#include "tests/support/link_sim.h"

#include "game/platform/platform.h"
#include "game/race/drive_clock.h"
#include "game/race/input_queue.h"
#include "game/race/input_tick.h"
#include "game/frontend/link_game.h"
#include "game/frontend/net_others.h"
#include "game/frontend/net_return.h"
#include "game/race/race_link.h"
#include "game/race/race_menu.h"
#include "game/race/race_schedule.h"
#include "game/race/race_state.h"
#include "game/viewer/track_viewer.h"

#include <string.h>

enum {
    INPUTS = 2, SCHEDULE = 3, SCHEDULE_SIZE = 8,   /* the race's message kinds (drive_run.c) */
    FRAME_MS = 10,                                 /* a poll's step: the pause menu's and the end's waits (the frames: drive_clock_due) */
    TIMER = 1000,                                  /* 004bb8d8 well past 500: the idle count runs (input_tick.h) */
    IDLE_WORD = 0x07a0,                            /* steering centred, the pedals at rest */
    QUIT_AFTER_MS = 1000                           /* a player's time in the pause menu before it ends the game */
};

/* a machine's drive: what the drive keeps of a link race (drive_input, drive_run.c's run and its 004fb78c) */
typedef struct {
    int on;                        /* the link set (track_viewer_drive_link) and not run yet */
    int running;                   /* the race runs: its messages are taken */
    TrackViewerLink link;
    RaceState race;                /* the race's words the lockstep reads and writes; no cars */
    HudState hud;
    InputQueue queues[INPUT_QUEUES];
    RaceScheduled sched[RACE_SCHEDULE_SLOTS];
    int32_t late, w4fb78c, w78c_messages, store_clock, replay_due, wait_ticks, ticks, timer, notice_on, notice_until;
    uint32_t steer;                /* this machine's seeded steering: each player's own words */
    int quits;                     /* this machine's player ends the game from the pause menu */
    int frames;                    /* frames run */
    int burst;                     /* the most frames run in one pass of the loop */
    uint32_t inputs;               /* a hash of every player's word each frame took */
    uint32_t frame_hash[LINK_SIM_RACE_FRAMES];   /* the hash after each frame */
    uint32_t words[LINK_SIM_RACE_FRAMES][RACE_PLAYERS];   /* each frame's words, by player: what the drive's race_sim_tick would take */
    int32_t frame_ticks[LINK_SIM_RACE_FRAMES];   /* each frame's tick count after the link's tick: the start clock (drive_run.c's drive_tick) */
    uint32_t seed;                 /* the race's seed, the host's (the exchange) */
    int wheeled[RACE_PLAYERS];     /* the frames each player's wheel value was applied in */
} Drive;

static Drive drives[LINK_SIM_NODES + 1];   /* by node: each machine's own, as nodes[] */

static int32_t left_waits[LINK_SIM_NODES + 1];   /* by node, as drives[] */

static Drive *own(void) { return &drives[link_sim_self()]; }

void link_sim_race_left_wait(int32_t ticks) { left_waits[link_sim_self()] = ticks; }

/* --- the link's calls into the race --- */

void track_viewer_drive_link(const TrackViewerLink *link)
{
    Drive *d = own();
    memset(d, 0, sizeof *d);
    d->link = *link, d->on = 1;
    d->steer = (uint32_t)link_sim_seed() * 2654435761u ^ (uint32_t)(link->slot + 1) * 0x9e3779b9u;
    if (d->steer == 0) d->steer = 1;
}

static void send(void *ctx, int32_t to, const int16_t *words, int32_t size)
{
    (void)ctx;
    own()->link.send(to, words, size);
}

/* drive_run.c's track_viewer_drive_message: game/race/race_link.c's */
void track_viewer_drive_message(int16_t kind, uint32_t from, const uint8_t *data, int32_t size)
{
    Drive *d = own();
    if (!d->running) return;
    const RaceLinkMessage m = { &d->link, d->queues, &d->late, &d->w78c_messages, &d->replay_due, d->sched };
    race_link_message(&m, &d->race, kind, from, data, size);
}

/* drive_run.c's drive_link_stand_in: the player stood in, sent round */
static void stand_in(int16_t player)
{
    Drive *d = own();
    const InputStandInWords w = { 1, 0, 1, d->link.slot, d->link.host };
    const InputSendOps ops = { NULL, send };
    if (player >= 0 && player < RACE_PLAYERS) input_stand_in(player, d->link.stand_ins, d->race.players, &w, &ops);
}

static int32_t linked(void *ctx, int32_t player)
{
    (void)ctx;
    const Drive *d = own();
    return !(d->link.lost_guests != NULL && player > 0 && player < RACE_PLAYERS && d->link.lost_guests[player] != 0);
}

/* --- the pause menu: drive_pause.c's schedule, drive_menu.c's ops around game/race/race_menu.c, nothing drawn --- */

typedef struct {
    Drive *d;
    RaceMenuWorld *w;
    uint32_t stood_in;             /* the players stood in when the menu opened */
    uint32_t opened_ms;
} Menu;

static uint32_t stood_in_now(const TrackViewerLink *l)
{
    uint32_t bits = 0;
    for (int32_t p = 0; p < RACE_PLAYERS; p++)
        if (l->stand_ins[1 + p] != 0) bits |= 1u << p;
    return bits;
}
static void link_out(const Menu *c)
{
    *c->d->link.stage_flag = c->w->unknown_50a5b6;
    if (c->w->dropped != 0) *c->d->link.lost = c->w->dropped;
}
static void link_in(const Menu *c)
{
    c->w->unknown_50a5b6 = *c->d->link.stage_flag;
    if (*c->d->link.lost != 0) c->w->dropped = *c->d->link.lost;
    if ((stood_in_now(&c->d->link) & ~c->stood_in) != 0) c->w->port_release = 1;
}

static void menu_call(void *ctx, uint32_t address)
{
    const Menu *c = ctx;
    if (address == 0x4104d0) link_out(c), c->d->link.sync(), link_in(c), platform_sleep_ms(FRAME_MS);   /* the loop's network poll */
    else if (address == 0x446284) link_out(c), c->d->link.host_ready(), link_in(c);                     /* the host's start again */
}
static void menu_sounds(void *ctx, RaceMenuSounds which) { (void)ctx, (void)which; }
static int16_t menu_kept(void *ctx) { return (void)ctx, 0; }
static void menu_fill(void *ctx, uint32_t address, uint8_t *palette) { (void)ctx, (void)address, (void)palette; }
static void menu_fade(void *ctx, int32_t first, int32_t count) { (void)ctx, (void)first, (void)count; }
static void menu_set_palette(void *ctx, uint32_t address, const uint8_t *palette) { (void)ctx, (void)address, (void)palette; }
static void menu_mode(void *ctx, int32_t width, int32_t height, int32_t bits) { (void)ctx, (void)width, (void)height, (void)bits; }
static void menu_clip(void *ctx, int32_t l, int32_t t, int32_t r, int32_t b) { (void)ctx, (void)l, (void)t, (void)r, (void)b; }
static void menu_surface_free(void *ctx, uint32_t surface) { (void)ctx, (void)surface; }
static uint32_t menu_surface_new(void *ctx, int32_t width, int32_t height) { return (void)ctx, (void)width, (void)height, 0; }
static void menu_surface(void *ctx, uint32_t surface) { (void)ctx, (void)surface; }
static void menu_pointer_to(void *ctx, int16_t x, int16_t y) { (void)ctx, (void)x, (void)y; }
static void menu_music(void *ctx, const char *name) { (void)ctx, (void)name; }
static uint8_t *menu_load(void *ctx, const char *name) { return (void)ctx, (void)name, NULL; }
static uint32_t menu_load_inventory(void *ctx, const char *name) { return (void)ctx, (void)name, 0; }
static void menu_unload(void *ctx, uint8_t *bank) { (void)ctx, (void)bank; }
static void menu_palette(void *ctx, uint8_t *to, const uint8_t *from, int16_t count) { (void)ctx, (void)to, (void)from, (void)count; }
static void menu_number(void *ctx, uint32_t address, int32_t value) { (void)ctx, (void)address, (void)value; }
static int32_t menu_inside(void *ctx, int16_t l, int16_t r, int16_t t, int16_t b) { return (void)ctx, (void)l, (void)r, (void)t, (void)b, 0; }
static int16_t menu_chat(void *ctx) { return ((const Menu *)ctx)->d->link.any_ready(); }
static void menu_blit_own(void *ctx, const uint8_t *shape) { (void)ctx, (void)shape; }
static void menu_blit_at(void *ctx, const uint8_t *shape, int32_t x, int32_t y) { (void)ctx, (void)shape, (void)x, (void)y; }
/* the right button (Quit) a second after the menu opened, as a player takes its time */
static int16_t menu_buttons(void *ctx)
{
    const Menu *c = ctx;
    return c->d->quits && platform_ticks_ms() - c->opened_ms >= QUIT_AFTER_MS ? 2 : 0;
}
static int32_t menu_ticks(void *ctx) { return (void)ctx, 1; }
static uint16_t menu_key(void *ctx) { return (void)ctx, 0; }
static int16_t menu_ask(void *ctx, const char *question) { return (void)ctx, (void)question, 1; }   /* "End game ?": Yes */
/* drive_menu.c's notice: the host alone says who went in place of "Connection Terminated" (link_race_end_text) */
static void menu_notice(void *ctx, const char *text, int32_t time)
{
    char own[NET_OTHERS_TEXT];
    (void)ctx, (void)time;
    link_sim_mark("notice=%s", link_race_end_text(text, own, sizeof own));
}
static void menu_net_send(void *ctx, int32_t to)
{
    const Menu *c = ctx;
    link_out(c), c->d->link.deadline(to), link_in(c);
}
static int32_t menu_net_wait(void *ctx, int32_t what)
{
    const Menu *c = ctx;
    link_out(c);
    const int32_t r = c->d->link.wait(what);
    link_in(c);
    return r;
}
static void menu_take(void *ctx, int32_t kind) { (void)ctx, (void)kind; }
static void menu_view_screen(void *ctx, int32_t a, int32_t b) { (void)ctx, (void)a, (void)b; }

/* drive_menu_run: the world from the race, the menu, back to the race; a player who ended the game is told so (net_return_quit) */
static void menu_run(Drive *d)
{
    RaceMenuWorld w;
    memset(&w, 0, sizeof w);
    w.playback = d->race.playback, w.dropped = d->race.dropped, w.unknown_4fbb0c = d->link.host, w.net_game = 1;
    w.unknown_50a5b6 = *d->link.stage_flag, w.mouse_on = d->quits;
    Menu c = { d, &w, stood_in_now(&d->link), platform_ticks_ms() };
    const RaceMenuOps ops = { &c, menu_call, menu_sounds, menu_kept, menu_fill, menu_fade, menu_set_palette, menu_mode, menu_clip,
                              menu_surface_free, menu_surface_new, menu_surface, menu_surface, menu_pointer_to, menu_music, menu_load,
                              menu_load_inventory, menu_unload, menu_palette, menu_number, menu_inside, menu_chat, menu_blit_own,
                              menu_blit_at, menu_buttons, menu_ticks, menu_key, menu_ask, menu_notice, menu_net_send, menu_net_wait,
                              menu_take, menu_view_screen };
    link_sim_mark("menu");
    race_menu(&w, &ops);
    link_out(&c);
    if (w.port_player_quit != 0) net_return_quit();
    d->race.dropped = w.dropped;
    link_sim_mark("menu_end");
}

static void schedule_call(void *ctx, int which)
{
    if (which == RACE_SCHEDULE_MENU) menu_run(ctx);
}

/* drive_pause.c's set: the pause menu asked for (Esc), sent to the others to open with it 8 frames on */
static void pause_asked(Drive *d)
{
    const InputSendOps ops = { NULL, send };
    const RaceScheduleWords w = { 1, d->link.host, d->race.playback };
    link_sim_mark("paused");
    race_schedule_set(&ops, d->sched, &w, (int16_t)d->race.tick, RACE_SCHEDULE_MENU, 0);
}

/* --- a frame: drive_input.c's link_tick, game/race/race_link.c's --- */

/* each player steers its own seeded way (xorshift32), the pedals and the steering bits only, so equal hashes mean every machine took
 * every player's same words */
static uint32_t read_word(void *ctx)
{
    Drive *d = ctx;
    d->steer ^= d->steer << 13, d->steer ^= d->steer >> 17, d->steer ^= d->steer << 5;
    return IDLE_WORD ^ (d->steer & 0x3f);
}

/* that word's wheel: a value of its own, -16384 to 16383 */
static int32_t read_fine(void *ctx) { return (int32_t)(((const Drive *)ctx)->steer >> 17) - 16384; }

static uint32_t now_ms(void) { return platform_ticks_ms(); }
static void sleep_ms(uint32_t ms) { platform_sleep_ms(ms); }

static void frame(Drive *d)
{
    const RaceScheduleOps sched = { d, schedule_call };
    race_schedule_run(&sched, d->sched, (int16_t)d->race.tick);   /* drive_pause_frame, before the tick */
    if (d->race.dropped != 0) return;
    const RaceLinkTick t = { d->queues, d->link.stand_ins, &d->link, &d->ticks, &d->store_clock, &d->late, &d->timer, &d->hud,
                             &d->notice_on, &d->notice_until, d, read_word, read_fine, now_ms, sleep_ms };
    const uint32_t word0 = race_link_tick(&t, &d->race);   /* player 0's; the others' in race.inputs */
    d->race.tick += 2;
    uint32_t h = d->inputs;
    for (int32_t i = 0; i < d->race.humans && i < RACE_PLAYERS; i++)
        h = (h ^ (i == 0 ? word0 : d->race.inputs[i])) * 16777619u;   /* FNV-1a's prime */
    for (int32_t i = 0; i < d->race.humans && i < RACE_PLAYERS; i++) {   /* and every player's wheel */
        h = (h ^ (uint32_t)(d->race.port_fine_on[i] != 0 ? d->race.port_fine_steer[i] : -32768)) * 16777619u;
        d->wheeled[i] += d->race.port_fine_on[i] != 0;
    }
    d->inputs = h;
    if (d->frames < LINK_SIM_RACE_FRAMES) {
        d->frame_hash[d->frames] = h, d->frame_ticks[d->frames] = d->ticks;
        for (int32_t i = 0; i < RACE_PLAYERS; i++) d->words[d->frames][i] = i == 0 ? word0 : d->race.inputs[i];
    }
    d->frames++;
}

/* --- the drive --- */

/* track_viewer.c's start (the exchange, the queues handed to the link), race_run.c's waits 6, 7 and the first draw's 8 around the queues'
 * reset and prime and the stand-ins' start, then frames until `frames` ran or the game dropped, the end's wait (race_tick.c's host waits
 * wait_ticks + 2 more), and the queues taken back */
static int wait_stage(Drive *d, int32_t stage)
{
    if (d->link.wait(stage) != 0) return 1;
    *d->link.lost = 1, d->race.dropped = 1;
    return 0;
}

/* the hold: the whole loop asleep, the transport too */
static void hold_for(const LinkSimHold *hold)
{
    link_sim_mark("stalled");
    platform_sleep_ms(hold->ms);
}

/* drive_run.c's loop: each pass runs the frames due on the race's clock (drive_clock_due, a host's catch-up held to INPUT_SLOTS / 2 as there),
 * then sleeps to the next one's time; the hold comes before frame `at` and the pass after it counts again */
static void run_frames(Drive *d, int frames, const LinkSimHold *hold)
{
    const DriveClock clock = drive_clock_of_level(DRIVE_CLOCK_LEVEL);
    const int32_t most = d->link.host != 0 ? INPUT_SLOTS / 2 : -1;   /* drive_run.c: the host's alone; its guests step on its rounds */
    uint32_t base = platform_ticks_ms();
    int done = 0, held = hold == NULL;
    while (done < frames && d->race.dropped == 0) {
        const uint32_t now = platform_ticks_ms();
        const DriveClockDue due = drive_clock_due(&clock, base, now, 1, done, most);
        base = due.base_ms;
        int burst = 0;
        for (; done < due.timer && done < frames && d->race.dropped == 0; done++, burst++) {
            if (!held && done == hold->at) break;
            frame(d);
        }
        if (burst > d->burst) d->burst = burst;
        if (!held && done == hold->at) {
            held = 1;
            if (hold->quit) d->quits = 1, pause_asked(d);
            else hold_for(hold);
            continue;
        }
        const int32_t wait = (int32_t)(base + drive_clock_ms_of(&clock, done + 1) - platform_ticks_ms());
        if (burst == 0 || wait > 0) platform_sleep_ms(wait > 0 ? (uint32_t)wait : 1);
    }
}

int link_sim_drive_race(int frames) { return link_sim_drive_race_held(frames, NULL); }

int link_sim_drive_race_held(int frames, const LinkSimHold *hold)
{
    Drive *d = own();
    if (!d->on) return LINK_SIM_RACE_NONE;
    d->on = 0;
    const TrackViewerLink *l = &d->link;
    RaceEntry entry;
    memset(&entry, 0, sizeof entry);
    entry.automatic = 1;
    uint32_t seed = 1, flags = 0;
    d->wait_ticks = left_waits[link_sim_self()], left_waits[link_sim_self()] = 0;
    if (l->exchange(&entry, NULL, &d->wait_ticks, &seed, &flags) == NULL || *l->lost != 0) return LINK_SIM_RACE_DROPPED;
    d->seed = seed;
    d->race.humans = l->humans, d->race.player = l->slot, d->race.playback = 1, d->timer = TIMER;
    d->running = 1;
    l->racing(d->queues, d->race.players, stand_in);
    if (wait_stage(d, 6)) {
        for (int i = 0; i < l->humans; i++) {
            input_queue_reset(&d->queues[i], &d->late, &d->w4fb78c);
            input_queue_prime(&d->queues[i], 1, d->wait_ticks, &d->store_clock, &d->replay_due);
            d->queues[i].active = 1;
        }
        d->replay_due /= 2;
        const InputStandInStartWords w = { l->host, 1, l->humans, l->humans };
        const InputStandInStartOps ops = { NULL, send, linked };
        input_stand_in_start(l->stand_ins, d->race.players, &w, &ops);
        if (wait_stage(d, 7)) l->deadline(-1), wait_stage(d, 8);
    }
    link_sim_mark("racing");
    run_frames(d, frames, hold);
    for (int n = 0; n < d->wait_ticks + 2 && d->race.dropped == 0; n++) l->service(), platform_sleep_ms(FRAME_MS);
    l->racing(NULL, NULL, NULL);
    d->running = 0;
    link_sim_mark(d->race.dropped != 0 ? "race_dropped" : "race_over");
    return d->race.dropped != 0 ? LINK_SIM_RACE_DROPPED : LINK_SIM_RACE_OVER;
}

int link_sim_race_schedules(int n)
{
    if (n < 1 || n > LINK_SIM_NODES) return 0;
    int count = 0;
    for (int i = 0; i < RACE_SCHEDULE_SLOTS; i++) count += drives[n].sched[i].frame != 0;
    return count;
}
uint32_t link_sim_race_inputs(int n) { return n >= 1 && n <= LINK_SIM_NODES ? drives[n].inputs : 0; }
int link_sim_race_wheeled(int n, int player) { return n >= 1 && n <= LINK_SIM_NODES && player >= 0 && player < RACE_PLAYERS ? drives[n].wheeled[player] : 0; }
int link_sim_race_frames(int n) { return n >= 1 && n <= LINK_SIM_NODES ? drives[n].frames : 0; }
int32_t link_sim_race_wait_ticks(int n) { return n >= 1 && n <= LINK_SIM_NODES ? drives[n].wait_ticks : 0; }
int link_sim_race_burst(int n) { return n >= 1 && n <= LINK_SIM_NODES ? drives[n].burst : 0; }
uint32_t link_sim_race_frame_hash(int n, int frame)
{
    return n >= 1 && n <= LINK_SIM_NODES && frame >= 0 && frame < LINK_SIM_RACE_FRAMES && frame < drives[n].frames ? drives[n].frame_hash[frame] : 0;
}
static int race_frame_of(int n, int frame) { return n >= 1 && n <= LINK_SIM_NODES && frame >= 0 && frame < LINK_SIM_RACE_FRAMES && frame < drives[n].frames; }
uint32_t link_sim_race_word(int n, int frame, int player)
{
    return race_frame_of(n, frame) && player >= 0 && player < RACE_PLAYERS ? drives[n].words[frame][player] : 0;
}
int32_t link_sim_race_ticks(int n, int frame) { return race_frame_of(n, frame) ? drives[n].frame_ticks[frame] : 0; }
LinkSimRaceSide link_sim_race_side(int n)
{
    if (n < 1 || n > LINK_SIM_NODES) return (LinkSimRaceSide){ 0 };
    const Drive *d = &drives[n];
    return (LinkSimRaceSide){ d->seed, d->link.humans, d->link.slot, d->link.host };
}
