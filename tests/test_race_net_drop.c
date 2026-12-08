/* A host drops a link race's lost guest (race_net_drop, 004463ec) once, whichever path gives it up first: the failed send (00445e00),
 * which finds the slot not yet given up, or the input wait (004397f4), which marks the slot given up and then asks for the drop. Either
 * way the guest is off `joined` and the counts once, stood in once, and the race's last guest gone ends the game. */
#include "game/race/race_net.h"
#include "tests/test.h"

#include <string.h>

enum { GUEST_SLOT = 1, GUEST_ENTRY = 1, OTHER_SLOT = 2, OTHER_ENTRY = 2 };

typedef struct {
    int stand_ins, closes, forgets;
    int16_t stood_in;
} Calls;

static void fake_close(void *ctx, uint32_t link) { (void)link, ((Calls *)ctx)->closes++; }
static void fake_forget(void *ctx, uint32_t session, uint32_t name) { (void)session, (void)name, ((Calls *)ctx)->forgets++; }
static void fake_stand_in(void *ctx, int16_t player)
{
    Calls *c = ctx;
    c->stand_ins++, c->stood_in = player;
}

static uint32_t entry_at(int k) { return RACE_NET_PLAYERS_AT + (uint32_t)k * RACE_NET_ENTRY_SIZE; }

typedef struct {
    uint32_t links[RACE_NET_LINKS];
    InputQueue queues[RACE_NET_LINKS];
    PlayerRecord records[RACE_NET_LINKS];
    RaceNetDrop d;
    Calls calls;
    RaceNetDropOps ops;
} Race;

/* a host's race under way (004bc6ac 0) with two guests: two links joined, two players counted */
static void race_of(Race *r)
{
    memset(r, 0, sizeof *r);
    r->links[GUEST_SLOT] = entry_at(GUEST_ENTRY), r->links[OTHER_SLOT] = entry_at(OTHER_ENTRY);
    r->d.unknown_4fbb0c = 1, r->d.play = 1, r->d.joined = 2, r->d.counts.unknown_4bc6d8 = 2;
    r->d.links = r->links, r->d.queues = r->queues, r->d.records = r->records;
    r->ops = (RaceNetDropOps){ &r->calls, fake_close, fake_forget, fake_stand_in };
}

/* 004397f4's give-up: 4000 idle ticks (40 s) mark the slot given up and its finish, then ask for the drop */
static void input_gives_up(Race *r, int16_t slot)
{
    r->queues[slot].gave_up = 1;
    r->records[slot].finish = RACE_NET_GONE_FINISH;
    race_net_drop(&r->ops, &r->d, slot);
}

static void expect_dropped_once(const Race *r)
{
    CHECK_EQ_INT(r->d.joined, 1);
    CHECK_EQ_INT(r->d.counts.unknown_4bc6d8, 1);
    CHECK_EQ_INT(r->calls.stand_ins, 1);
    CHECK_EQ_INT(r->calls.stood_in, GUEST_SLOT);
    CHECK_EQ_INT(r->queues[GUEST_SLOT].gave_up, 1);
    CHECK_EQ_INT(r->records[GUEST_SLOT].finish, RACE_NET_GONE_FINISH);
    CHECK_EQ_INT(r->d.dropped, 0);   /* the other guest still races */
    CHECK_EQ_INT(r->calls.closes, 0);   /* during a race (004bc6ac 0) the link stays open */
}

/* the failed send first (the window's 5 s wait ran out): the drop is whole, the input wait's give-up after it does nothing */
static void test_send_first(void)
{
    Race r;
    race_of(&r);
    race_net_drop(&r.ops, &r.d, GUEST_SLOT);
    expect_dropped_once(&r);
    input_gives_up(&r, GUEST_SLOT);
    expect_dropped_once(&r);
}

/* the input wait first (40 s without the guest's word, and no send failed nor loss came before): the slot is given up before its own drop
 * runs, and the drop must still take the guest off and stand it in; a failed send after it does nothing. Before, both returned at once and
 * the race waited on the dead guest for ever */
static void test_input_first(void)
{
    Race r;
    race_of(&r);
    input_gives_up(&r, GUEST_SLOT);
    expect_dropped_once(&r);
    race_net_drop(&r.ops, &r.d, GUEST_SLOT);
    expect_dropped_once(&r);
}

/* the last guest given up by the input wait: the game is dropped (0052b314), as when its send failed */
static void test_input_first_last_guest(void)
{
    Race r;
    race_of(&r);
    race_net_drop(&r.ops, &r.d, OTHER_SLOT);
    input_gives_up(&r, GUEST_SLOT);
    CHECK_EQ_INT(r.d.joined, 0);
    CHECK_EQ_INT(r.calls.stand_ins, 2);
    CHECK_EQ_INT(r.d.dropped, 1);
}

/* a slot whose link is no player's entry and is given up: nothing, as the exe's guard (no count to take it off) */
static void test_given_up_unknown_link(void)
{
    Race r;
    race_of(&r);
    r.links[GUEST_SLOT] = 0x1234;
    input_gives_up(&r, GUEST_SLOT);
    CHECK_EQ_INT(r.d.joined, 2);
    CHECK_EQ_INT(r.d.counts.unknown_4bc6d8, 2);
    CHECK_EQ_INT(r.calls.stand_ins, 0);
}

int main(void)
{
    test_send_first();
    test_input_first();
    test_input_first_last_guest();
    test_given_up_unknown_link();
    return TEST_REPORT_GATE("race_net_drop");
}
