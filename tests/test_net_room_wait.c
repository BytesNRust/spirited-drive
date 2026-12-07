/* A send that finds its link's window full waits for room (game/net/net_room_wait.h): on a fake transport and a fake clock, the peer's
 * acks coming back, never coming, the link going during the wait, and a send asked from inside a delivery or another wait. */
#include "game/net/net_room_wait.h"
#include "tests/test.h"

typedef struct {
    uint32_t now;          /* the fake clock, ms */
    uint32_t room_at;      /* room comes back at this time (UINT32_MAX never) */
    uint32_t gone_at;      /* the link goes at this time (UINT32_MAX never) */
    int services, sleeps;
    int *busy;             /* what the service sees */
    int busy_seen;         /* the service ran with busy set */
} Fake;

static int fake_room(void *ctx)
{
    const Fake *f = ctx;
    if (f->gone_at != UINT32_MAX && f->now >= f->gone_at) return -1;
    return f->room_at != UINT32_MAX && f->now >= f->room_at ? 1 : 0;
}

static void fake_service(void *ctx)
{
    Fake *f = ctx;
    f->services++;
    if (f->busy != NULL && *f->busy != 0) f->busy_seen = 1;
}

static void fake_sleep(void *ctx, uint32_t ms)
{
    Fake *f = ctx;
    f->sleeps++;
    f->now += ms;
}

static uint32_t fake_now(void *ctx) { return ((const Fake *)ctx)->now; }

static NetRoomWaitOps ops_of(Fake *f) { return (NetRoomWaitOps){ f, fake_room, fake_service, fake_sleep, fake_now }; }

static Fake fake(uint32_t room_at, uint32_t gone_at, int *busy)
{
    return (Fake){ .now = 1000, .room_at = room_at, .gone_at = gone_at, .busy = busy };
}

/* room at once: no service, no wait */
static void test_room_at_once(void)
{
    int busy = 0;
    int up = 0;
    Fake f = fake(0, UINT32_MAX, &busy);
    const NetRoomWaitOps ops = ops_of(&f);
    uint32_t waited = 99;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_FREE);
    CHECK_EQ_INT((int)waited, 0);
    CHECK_EQ_INT(f.services, 0);
    CHECK_EQ_INT(busy, 0);
}

/* the peer acks 300 ms later: room, after servicing the transport in the wait */
static void test_acks_come_back(void)
{
    int busy = 0;
    int up = 0;
    Fake f = fake(1300, UINT32_MAX, &busy);
    const NetRoomWaitOps ops = ops_of(&f);
    uint32_t waited = 0;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_FREE);
    CHECK_EQ_INT((int)waited, 300);
    CHECK(f.services >= 300);
    CHECK_EQ_INT(f.busy_seen, 1);   /* a send from a delivery during the wait does not wait again */
    CHECK_EQ_INT(busy, 0);          /* and it is cleared after */
}

/* the peer never acks: the limit, and the wait is over */
static void test_never_acks(void)
{
    int busy = 0;
    int up = 0;
    Fake f = fake(UINT32_MAX, UINT32_MAX, &busy);
    const NetRoomWaitOps ops = ops_of(&f);
    uint32_t waited = 0;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_TIMED_OUT);
    CHECK(waited >= 500 && waited <= 502);
    CHECK_EQ_INT(busy, 0);
}

/* the game's limit ends the wait well before the transport reports a silent link lost (~30 s): a dead peer is dropped by the failed send,
 * as before the wait, and its loss is never heard in the middle of a send */
static void test_limit_under_loss(void)
{
    CHECK(NET_ROOM_WAIT_LIMIT_MS >= 3000);    /* the stalls it is for */
    CHECK(NET_ROOM_WAIT_LIMIT_MS <= 10000);   /* far from the transport's loss */
    int busy = 0;
    int up = 0;
    Fake f = fake(UINT32_MAX, UINT32_MAX, &busy);
    const NetRoomWaitOps ops = ops_of(&f);
    uint32_t waited = 0;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, NET_ROOM_WAIT_LIMIT_MS, &waited), NET_ROOM_TIMED_OUT);
    CHECK(waited >= NET_ROOM_WAIT_LIMIT_MS && waited < 10000);
}

/* a link whose wait ran out is given up: its next sends fail at once while its window stays full (each would wait the limit again, a dead
 * peer's sends every step, until the transport lost it inside one of those waits), and it waits again once room came back */
static void test_given_up_fails_at_once(void)
{
    int busy = 0;
    int up = 0;
    Fake f = fake(UINT32_MAX, UINT32_MAX, &busy);
    const NetRoomWaitOps ops = ops_of(&f);
    uint32_t waited = 0;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_TIMED_OUT);
    CHECK_EQ_INT(up, 1);
    const int services = f.services, sleeps = f.sleeps;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_TIMED_OUT);
    CHECK_EQ_INT((int)waited, 0);
    CHECK_EQ_INT(f.services, services);
    CHECK_EQ_INT(f.sleeps, sleeps);
    CHECK_EQ_INT(up, 1);
    /* still gone, given up or not */
    f.gone_at = f.now;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_GONE);
    /* room again: free, and the link is no longer given up: a full window later waits as usual */
    f.gone_at = UINT32_MAX, f.room_at = f.now;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_FREE);
    CHECK_EQ_INT(up, 0);
    f.room_at = f.now + 200;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_FREE);
    CHECK_EQ_INT((int)waited, 200);
    CHECK_EQ_INT(up, 0);
}

/* the link closes or is lost during the wait: over at once, not at the limit */
static void test_link_goes(void)
{
    int busy = 0;
    int up = 0;
    Fake f = fake(UINT32_MAX, 1050, &busy);
    const NetRoomWaitOps ops = ops_of(&f);
    uint32_t waited = 0;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_GONE);
    CHECK_EQ_INT((int)waited, 50);
    CHECK_EQ_INT(busy, 0);
    /* already gone: no wait at all */
    Fake g = fake(0, 0, &busy);
    const NetRoomWaitOps gops = ops_of(&g);
    CHECK_EQ_INT(net_room_wait(&gops, &busy, &up, 500, &waited), NET_ROOM_GONE);
    CHECK_EQ_INT((int)waited, 0);
    CHECK_EQ_INT(g.services, 0);
}

/* inside a delivery or another wait, a full window fails at once: servicing there would not move the acks and the wait would spin to its limit */
static void test_nested(void)
{
    int busy = 1;
    int up = 0;
    Fake f = fake(UINT32_MAX, UINT32_MAX, &busy);
    const NetRoomWaitOps ops = ops_of(&f);
    uint32_t waited = 99;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_NESTED);
    CHECK_EQ_INT((int)waited, 0);
    CHECK_EQ_INT(f.services, 0);
    CHECK_EQ_INT(f.sleeps, 0);
    CHECK_EQ_INT(busy, 1);
    /* with room it sends as usual */
    Fake r = fake(0, UINT32_MAX, &busy);
    const NetRoomWaitOps rops = ops_of(&r);
    CHECK_EQ_INT(net_room_wait(&rops, &busy, &up, 500, &waited), NET_ROOM_FREE);
}

/* the clock wraps (a ms count over 49 days): the wait still ends at its limit */
static void test_clock_wraps(void)
{
    int busy = 0;
    int up = 0;
    Fake f = fake(UINT32_MAX, UINT32_MAX, &busy);
    f.now = UINT32_MAX - 100;
    const NetRoomWaitOps ops = ops_of(&f);
    uint32_t waited = 0;
    CHECK_EQ_INT(net_room_wait(&ops, &busy, &up, 500, &waited), NET_ROOM_TIMED_OUT);
    CHECK(waited >= 500 && waited <= 502);
}

int main(void)
{
    test_room_at_once();
    test_acks_come_back();
    test_never_acks();
    test_limit_under_loss();
    test_given_up_fails_at_once();
    test_link_goes();
    test_nested();
    test_clock_wraps();
    return TEST_REPORT_GATE("net_room_wait");
}
