/* The race of a link game without the race (link_sim.h's link_sim_drive_race): what the drive does with the link (track_viewer.c, drive_run.c,
 * drive_input.c, drive_draw.c), the cars left out. Each machine's inputs go round as the drive sends them, through the game/race files the drive
 * calls (input_queue.c, input_tick.c), and the race ends on every machine after the same number of frames, as the lockstep makes it in a race. */
#include "tests/support/link_sim.h"

#include "game/platform/platform.h"
#include "game/race/input_queue.h"
#include "game/race/input_tick.h"
#include "game/race/race_state.h"
#include "game/viewer/track_viewer.h"

#include <string.h>

enum {
    INPUTS = 2, SCHEDULE = 3, SCHEDULE_SIZE = 8,   /* the race's message kinds (drive_run.c) */
    FRAME_MS = 10,                                 /* a frame's time: the drive's 100 Hz ticks */
    TIMER = 1000,                                  /* 004bb8d8 well past 500: the idle count runs (input_tick.h) */
    IDLE_WORD = 0x07a0                             /* steering centred, the pedals at rest */
};

/* a machine's drive: what the drive keeps of a link race (drive_input, drive_link_run) */
typedef struct {
    int on;                        /* the link set (track_viewer_drive_link) and not run yet */
    int running;                   /* the race runs: its messages are taken */
    TrackViewerLink link;
    InputQueue queues[INPUT_QUEUES];
    PlayerRecord records[RACE_PLAYERS];
    int32_t launch_ready[RACE_PLAYERS];
    int32_t late, w4fb78c, w78c_messages, store_clock, replay_due, wait_ticks, ticks, notice_on, notice_until;
    int16_t dropped;
    int lost_notices, schedules;
    uint32_t polls, inputs;        /* the words this machine read, and a hash of every player's word each frame took */
} Drive;

static Drive drives[LINK_SIM_NODES + 1];   /* by node: each machine's own, as nodes[] */

static Drive *own(void) { return &drives[link_sim_self()]; }

/* --- the link's calls into the race --- */

void track_viewer_drive_link(const TrackViewerLink *link)
{
    Drive *d = own();
    memset(d, 0, sizeof *d);
    d->link = *link, d->on = 1;
}

static void send(void *ctx, int32_t to, const int16_t *words, int32_t size)
{
    (void)ctx;
    own()->link.send(to, words, size);
}
static void lock(void *ctx, uint32_t l) { (void)ctx, (void)l; }
static int16_t slot_of(void *ctx, uint32_t from) { (void)ctx; return own()->link.slot_of(from); }

/* drive_run.c's: kind 2 the inputs, kind 3 the pause menu's schedule (counted: no machine here pauses) */
void track_viewer_drive_message(int16_t kind, uint32_t from, const uint8_t *data, int32_t size)
{
    Drive *d = own();
    if (!d->running) return;
    if (kind == INPUTS && size >= (d->link.host != 0 ? 4 : 2 + 2 * d->link.humans)) {
        InputMessageWords m = { 0, { 1, 0, d->link.host, d->link.slot, 0, 0 }, d->late, d->w78c_messages, d->replay_due * 2, (int16_t)d->link.humans };
        static const InputMessageOps ops = { NULL, lock, lock, slot_of };
        input_on_round(&ops, d->queues, &m, from, data, d->link.lost);
        d->late = m.late, d->w78c_messages = m.w4fb78c, d->replay_due = m.w4c5598 / 2;
    } else if (kind == SCHEDULE && size >= SCHEDULE_SIZE) {
        d->schedules++;
    }
}

/* drive_run.c's drive_link_stand_in: the player stood in, sent round */
static void stand_in(int16_t player)
{
    Drive *d = own();
    const InputStandInWords w = { 1, 0, 1, d->link.slot, d->link.host };
    const InputSendOps ops = { NULL, send };
    if (player >= 0 && player < RACE_PLAYERS) input_stand_in(player, d->link.stand_ins, d->records, &w, &ops);
}

static int32_t linked(void *ctx, int32_t player)
{
    (void)ctx;
    const Drive *d = own();
    return !(d->link.lost_guests != NULL && player > 0 && player < RACE_PLAYERS && d->link.lost_guests[player] != 0);
}

/* --- a frame: drive_input.c's link_tick --- */

typedef struct {
    Drive *d;
    InputWords words;
    InputTickWords *tick;
    uint32_t wait_ms;
    int32_t waits, idle;
} Frame;

/* each machine steers its own way, so the hash of the words taken shows every machine took every player's same words */
static uint32_t read_word(void *ctx)
{
    Drive *d = ((Frame *)ctx)->d;
    return IDLE_WORD ^ ((uint32_t)(d->link.slot + 1) << 12) ^ (d->polls++ & 0x1f);
}
static void put_word(void *ctx, int32_t player, int32_t word)
{
    Frame *f = ctx;
    input_put(&f->d->queues[player], (int16_t)word, &f->words);
}
static void store(void *ctx)
{
    Frame *f = ctx;
    const InputSendOps ops = { NULL, send };
    input_store(f->d->queues, &f->d->store_clock, f->d->link.humans, f->d->link.stand_ins + 1, &ops);
}
static void poll_send(void *ctx, int32_t to, const int16_t *words, int32_t size) { send(ctx, to, words, size); }
static int take_word(void *ctx, int32_t player, uint32_t *control, int32_t slot)
{
    Frame *f = ctx;
    return input_take(&f->d->queues[player], control, slot, &f->words);
}
static void no_call(void *ctx) { (void)ctx; }
static void wait_service(void *ctx)   /* drive_input.c's link_wait */
{
    Frame *f = ctx;
    if (f->waits++ == 0 || f->tick->idle != f->idle) f->wait_ms = platform_ticks_ms();
    f->d->link.service();
    if (*f->d->link.lost != 0) f->tick->dropped = *f->d->link.lost;
    platform_sleep_ms(1);
    f->tick->idle = f->idle = (int32_t)((platform_ticks_ms() - f->wait_ms) / FRAME_MS);
}
static void notice_lost(void *ctx)
{
    Frame *f = ctx;
    if (f->d->lost_notices++ == 0) link_sim_mark("net_lost");
}
static void drop(void *ctx, int16_t player) { ((Frame *)ctx)->d->link.drop(player); }

static void frame(Drive *d)
{
    const TrackViewerLink *l = &d->link;
    l->service();
    Frame f = { d, { 1, 0, l->host, l->slot, 0, 0 }, NULL, 0, 0, 0 };
    const InputPollOps poll = { &f, read_word, poll_send, put_word, store };
    InputPollWords pw = { 0, 1, l->slot, l->host, d->late, 0 };
    input_poll(&poll, &pw);
    d->late = pw.late;
    if (*l->lost != 0) d->dropped = *l->lost;
    InputTickWords tw = { l->humans, 0, TIMER, d->ticks, d->notice_on, d->notice_until, 0, 1, d->dropped, 1, l->host, l->slot, 0 };
    f.tick = &tw;
    const InputTickOps tick = { &f, take_word, no_call, wait_service, no_call, notice_lost, no_call, drop };
    uint32_t inputs[RACE_PLAYERS] = { 0 };
    input_tick(&tick, &tw, d->ticks, d->queues, inputs, l->stand_ins + 1, d->records, d->launch_ready);
    d->ticks += 2;
    for (int i = 0; i < l->humans; i++) d->inputs = (d->inputs ^ inputs[i]) * 16777619u;   /* FNV-1a's prime */
    d->notice_on = tw.notice_on, d->notice_until = tw.notice_until;
    d->dropped = tw.dropped;
    if (d->dropped != 0) *l->lost = d->dropped;
}

/* --- the drive --- */

/* track_viewer.c's start (the exchange, the queues handed to the link), race_run.c's waits 6, 7 and the first draw's 8 around the queues'
 * reset and prime and the stand-ins' start, then frames until `frames` ran or the game dropped, the end's wait (race_tick.c's host waits
 * wait_ticks + 2 more), and the queues taken back */
static int wait_stage(Drive *d, int32_t stage)
{
    if (d->link.wait(stage) != 0) return 1;
    *d->link.lost = 1, d->dropped = 1;
    return 0;
}

int link_sim_drive_race(int frames)
{
    Drive *d = own();
    if (!d->on) return LINK_SIM_RACE_NONE;
    d->on = 0;
    const TrackViewerLink *l = &d->link;
    RaceEntry entry;
    memset(&entry, 0, sizeof entry);
    entry.automatic = 1;
    uint32_t seed = 1, flags = 0;
    if (l->exchange(&entry, NULL, &d->wait_ticks, &seed, &flags) == NULL || *l->lost != 0) return LINK_SIM_RACE_DROPPED;
    d->running = 1;
    l->racing(d->queues, d->records, stand_in);
    if (wait_stage(d, 6)) {
        for (int i = 0; i < l->humans; i++) {
            input_queue_reset(&d->queues[i], &d->late, &d->w4fb78c);
            input_queue_prime(&d->queues[i], 1, d->wait_ticks, &d->store_clock, &d->replay_due);
            d->queues[i].active = 1;
        }
        d->replay_due /= 2;
        const InputStandInStartWords w = { l->host, 1, l->humans, l->humans };
        const InputStandInStartOps ops = { NULL, send, linked };
        input_stand_in_start(l->stand_ins, d->records, &w, &ops);
        if (wait_stage(d, 7)) l->deadline(-1), wait_stage(d, 8);
    }
    link_sim_mark("racing");
    for (int n = 0; n < frames && d->dropped == 0; n++) frame(d), platform_sleep_ms(FRAME_MS);
    for (int n = 0; n < d->wait_ticks + 2 && d->dropped == 0; n++) l->service(), platform_sleep_ms(FRAME_MS);
    l->racing(NULL, NULL, NULL);
    d->running = 0;
    link_sim_mark(d->dropped != 0 ? "race_dropped" : "race_over");
    return d->dropped != 0 ? LINK_SIM_RACE_DROPPED : LINK_SIM_RACE_OVER;
}

int link_sim_race_schedules(int n) { return n >= 1 && n <= LINK_SIM_NODES ? drives[n].schedules : 0; }
uint32_t link_sim_race_inputs(int n) { return n >= 1 && n <= LINK_SIM_NODES ? drives[n].inputs : 0; }
