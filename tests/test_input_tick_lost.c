/* In a game of three the host gives a silent guest up first: a guest waiting for the host's round holds on longer than the host
 * waits for that guest's word, so the other guest is not dropped before the host has stood the lost one in */
#include "tests/test.h"

#include "game/race/input_tick.h"

#include <string.h>

typedef struct {
    InputTickWords *w;
    int32_t dropped_player, idle_at_drop, taken;
} Wait;

static int take(void *ctx, int32_t player, uint32_t *control, int32_t slot)
{
    Wait *t = ctx;
    (void)slot;
    if (player == 0 || t->dropped_player == player) return *control = (uint32_t)player, 1;   /* the first word is in; a dropped player's is stood in */
    return 0;
}

static void service(void *ctx)
{
    Wait *t = ctx;
    t->w->idle++;
}

static void nothing(void *ctx) { (void)ctx; }

static void drop(void *ctx, int16_t player)
{
    Wait *t = ctx;
    t->dropped_player = player, t->idle_at_drop = t->w->idle;
}

/* the idle count at which the machine in this role gives the silent player 1 up: the host drops it, a guest drops itself */
static int32_t idle_when_given_up(int32_t host, int32_t *dropped_self)
{
    InputTickWords w;
    memset(&w, 0, sizeof w);
    w.humans = 2, w.timer_8d8 = 1000, w.playback = 1, w.w4fb7d4 = 1, w.w4fbb0c = host, w.player = host ? 0 : 0;
    Wait t = { &w, 0, 0, 0 };
    const InputTickOps ops = { &t, take, nothing, service, nothing, nothing, nothing, drop };
    InputQueue queues[2];
    PlayerRecord records[2];
    memset(queues, 0, sizeof queues);
    memset(records, 0, sizeof records);
    int16_t stand_in[2] = { 0, 0 };
    uint32_t inputs[2];
    int32_t launch_ready[2];
    input_tick(&ops, &w, 0, queues, inputs, stand_in, records, launch_ready);
    *dropped_self = w.dropped != 0;
    return host ? t.idle_at_drop : w.idle;
}

int main(void)
{
    int32_t self = 0;
    const int32_t host_at = idle_when_given_up(1, &self);
    CHECK_EQ_INT(self, 0);   /* the host stands the player in and goes on */
    const int32_t guest_at = idle_when_given_up(0, &self);
    CHECK_EQ_INT(self, 1);   /* a guest that hears nothing at all goes to Game Mode */
    CHECK(host_at > 0);
    CHECK(guest_at > host_at);   /* ... but only after the host has had its say */
    return TEST_REPORT();
}
