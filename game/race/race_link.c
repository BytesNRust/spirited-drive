/* A link race's input exchange (race_link.h): moved from drive_input.c's link_tick and drive_run.c's
 * track_viewer_drive_message, unchanged. */
#include "game/race/race_link.h"

#include "game/race/fine_queue.h"
#include "game/race/input_tick.h"
#include "game/sys/port_log.h"

#include <string.h>

typedef struct {
    const RaceLinkTick *in;
    RaceState *race;
    InputWords words;
    int32_t waits;
    int16_t *dropped;
    InputTickWords *tick;
    uint32_t wait_ms;           /* when the wait for this player's word began */
    int32_t idle;               /* the idle count last written (004397f4 sets 0 for each player) */
} LinkCtx;

enum { WAIT_MS = 1, TICK_MS = 10, NOTICE_TICKS = 120 };  /* a wait's sleep; 100 Hz ticks; the slow notice's time */

static void no_call(void *ctx) { (void)ctx; }

static uint32_t read_word(void *ctx)
{
    const LinkCtx *c = ctx;
    return c->in->read_word(c->in->ctx);
}

/* port (wheel fine steering): the wheel's value of the word just read, coded as the queue keeps it */
static uint16_t read_fine(void *ctx)
{
    const LinkCtx *c = ctx;
    return c->in->read_fine != NULL ? (uint16_t)(c->in->read_fine(c->in->ctx) + 32768) : 0;
}

static void put_fine(void *ctx, int32_t player, uint16_t code) { input_fine_put(&((LinkCtx *)ctx)->in->queues[player], code); }

static void put_word(void *ctx, int32_t player, int32_t word)
{
    LinkCtx *c = ctx;
    const int was = c->words.dropped != 0;
    input_put(&c->in->queues[player], (int16_t)word, &c->words);
    if (!was && c->words.dropped != 0)   /* port: why a link race was given up, for a test run's failure report (tools/link_loopback.sh) */
        port_log("net: race given up: player %d's input queue overran at clock %d\n", (int)player, (int)c->in->queues[player].clock);
}

static int take_word(void *ctx, int32_t player, uint32_t *control, int32_t slot)
{
    LinkCtx *c = ctx;
    const int taken = input_take(&c->in->queues[player], control, slot, &c->words);
    if (taken != 0 && c->race->replay == 0)   /* port (wheel fine steering): 0 is FINE_NONE */
        fine_queue_apply(c->race, player, (int32_t)c->in->queues[player].fine[slot & (INPUT_SLOTS - 1)] - 32768);
    return taken;
}

static void link_send(void *ctx, int32_t to, const int16_t *words, int32_t size)
{
    const LinkCtx *c = ctx;
    c->in->link->send(to, words, size);
}

/* 00439b24: the host's store, each human's word for the slot sent round */
static void link_store(void *ctx)
{
    LinkCtx *c = ctx;
    const InputSendOps send = { ctx, link_send };
    input_store(c->in->queues, c->in->store_clock, c->race->humans, c->in->stand_in_block + 1, &send);
}

/* 0041e324: the network's notices on the HUD */
static void notice_slow(void *ctx)
{
    const LinkCtx *c = ctx;
    c->in->hud->waiting = 1, c->in->hud->lights_until = c->race->tick + NOTICE_TICKS;
}

/* 0041e318 */
static void notice_lost(void *ctx)
{
    ((const LinkCtx *)ctx)->in->hud->lost = 1;
    port_log("mark:net_lost\n");   /* port: a peer given up (input_tick.c's IDLE_LOST): this machine's race ends cut off; the loopback tests read it (tools/link_loopback.sh) */
}

/* 0041e340 */
static void notice_off(void *ctx)
{
    const LinkCtx *c = ctx;
    c->in->hud->lost = 0, c->in->hud->lights_until = c->race->tick;
}

/* 004463ec: the player given up */
static void link_drop(void *ctx, int16_t player) { ((const LinkCtx *)ctx)->in->link->drop(player); }

/* 00475c14 while a slot is not in: the transport serviced, the idle count (004bb8dc) the time waited in ticks */
static void link_wait(void *ctx)
{
    LinkCtx *c = ctx;
    if (c->waits++ == 0 || c->tick->idle != c->idle) c->wait_ms = c->in->now_ms();
    c->in->link->service();
    if (*c->in->link->lost != 0) *c->dropped = *c->in->link->lost;   /* port: 0052b314 is one word in the exe: a link lost during the wait ends it */
    c->in->sleep_ms(WAIT_MS);
    c->tick->idle = c->idle = (int32_t)((c->in->now_ms() - c->wait_ms) / TICK_MS);
}

uint32_t race_link_tick(const RaceLinkTick *in, RaceState *race)
{
    const TrackViewerLink *l = in->link;
    l->service();  /* the original's transport runs on its own thread (0049ceb8): here once a tick */
    LinkCtx c = { in, race, { 1, 0, l->host, l->slot, 0, 0 }, 0, NULL, NULL, 0, 0 };
    const InputPollOps poll = { &c, read_word, link_send, put_word, link_store, read_fine, put_fine };
    InputPollWords pw = { race->replay, 1, l->slot, l->host, *in->late, 0 };
    input_poll(&poll, &pw);
    *in->late = pw.late;
    if (*l->lost != 0) race->dropped = *l->lost;  /* 0052b314 is the link's too */
    InputTickWords tw = { race->humans, 0, *in->timer, *in->ticks, *in->notice_on, *in->notice_until, 0, 1,
                          (int16_t)race->dropped, 1, l->host, l->slot, 0 };
    c.dropped = &tw.dropped, c.tick = &tw;
    const InputTickOps tick = { &c, take_word, no_call, link_wait, notice_slow, notice_lost, notice_off, link_drop };
    uint32_t inputs[RACE_PLAYERS] = { 0 };
    input_tick(&tick, &tw, *in->ticks, in->queues, inputs, in->stand_in_block + 1, race->players, race->launch_ready);
    *in->ticks += 2;
    *in->notice_on = tw.notice_on, *in->notice_until = tw.notice_until;
    race->dropped = tw.dropped;
    if (race->dropped != 0) *l->lost = (int16_t)race->dropped;
    for (int32_t i = 1; i < race->humans && i < RACE_PLAYERS; i++) race->inputs[i] = inputs[i];
    return inputs[0];
}

/* --- a link race's messages (004bcb98[2], [3]) --- */

static void message_lock(void *ctx, uint32_t lock) { (void)ctx, (void)lock; }
static int16_t message_slot_of(void *ctx, uint32_t from) { return ((const RaceLinkMessage *)ctx)->link->slot_of(from); }
static void message_send(void *ctx, int32_t to, const int16_t *words, int32_t size)
{
    ((const RaceLinkMessage *)ctx)->link->send(to, words, size);
}

static int32_t clock_frames(int32_t clock) { return clock / 2; }

void race_link_message(const RaceLinkMessage *m, const RaceState *race, int16_t kind, uint32_t from, const uint8_t *data,
                       int32_t size)
{
    enum { INPUTS = 2, SCHEDULE = 3, SCHEDULE_SIZE = 8 };
    RaceLinkMessage self = *m;   /* the ops' context */
    const TrackViewerLink *l = m->link;
    if (kind == INPUTS && size >= (l->host != 0 ? 4 : 2 + 2 * race->humans)) {  /* a word, or every human's */
        InputMessageWords w = { 0, { 1, 0, l->host, l->slot, 0, 0 }, *m->late, *m->w4fb78c,
                                *m->replay_due * 2 /* the clock again */, (int16_t)race->humans, size };
        const InputMessageOps ops = { &self, message_lock, message_lock, message_slot_of };
        /* 0052b314 is the link's word: an overrun round drops the game (kept in a copy, the race went on out of step and never ended) */
        if (input_on_round(&ops, m->queues, &w, from, data, l->lost))
            port_log("net: race given up: a round from link %u overran the input queue at race tick %d\n", (unsigned)from, (int)race->tick);
        *m->late = w.late, *m->w4fb78c = w.w4fb78c, *m->replay_due = clock_frames(w.w4c5598);
    } else if (kind == SCHEDULE && size >= SCHEDULE_SIZE) {
        uint8_t copy[SCHEDULE_SIZE];  /* 004109e4 writes the frame in place */
        memcpy(copy, data, sizeof copy);
        const RaceScheduleInWords w = { 1, l->host, (int16_t)race->tick };
        const InputSendOps send = { &self, message_send };
        race_schedule_on_message(&send, m->sched, &w, copy);
    }
}
