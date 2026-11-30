/* The Multiplayer screen's journeys: what Host, Join and Watch ask for and in which order, and a race with no room. */
#include "game/frontend/net_journey.h"
#include "test.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct Fake {
    int hosted, picks, picks_given, racers, viewers, yes, joined;
    char log[200];
} Fake;

static void note(Fake *f, const char *word) { strncat(f->log, word, sizeof f->log - strlen(f->log) - 1); }
static int host(void *ctx) { Fake *const f = ctx; note(f, "host "); return f->hosted; }
static int pick(void *ctx, int watching, NetPick *p)
{
    Fake *const f = ctx;
    note(f, watching ? "box(watch) " : "box ");
    if (f->picks_given >= f->picks) return 0;
    f->picks_given++;
    memset(p, 0, sizeof *p);
    snprintf(p->name, sizeof p->name, "EDGAR");
    return 1;
}
static void players(void *ctx, const NetPick *p, int *racers, int *viewers)
{
    Fake *const f = ctx;
    CHECK(strcmp(p->name, "EDGAR") == 0);
    *racers = f->racers, *viewers = f->viewers;
}
static void banner(void *ctx, NetSaying s) { note(ctx, s == NET_SAY_NO_ROOM ? "no-room " : "? "); }
static int ask(void *ctx, NetSaying s) { Fake *const f = ctx; note(f, s == NET_ASK_FULL ? "full? " : "? "); return f->yes; }
static int join(void *ctx, const NetPick *p, int watching)
{
    Fake *const f = ctx;
    (void)p;
    note(f, watching ? "join(watch) " : "join ");
    return f->joined;
}

static int run(Fake *f, NetTile tile)
{
    const NetJourneyOps ops = { host, pick, players, banner, ask, join, f };
    return net_journey_run(tile, &ops);
}

static void test_entry(void)
{
    CHECK_EQ_INT(net_entry(0, 0, 0), NET_ENTRY_GO);
    CHECK_EQ_INT(net_entry(0, 7, 4), NET_ENTRY_GO);
    CHECK_EQ_INT(net_entry(0, 8, 0), NET_ENTRY_ASK_TO_WATCH);
    CHECK_EQ_INT(net_entry(0, 8, 4), NET_ENTRY_NO_ROOM);
    CHECK_EQ_INT(net_entry(1, 8, 3), NET_ENTRY_GO);
    CHECK_EQ_INT(net_entry(1, 1, 4), NET_ENTRY_NO_ROOM);
}

static void test_host(void)
{
    Fake f = { .hosted = 1 };
    CHECK_EQ_INT(run(&f, NET_TILE_HOST), 1);
    CHECK(strcmp(f.log, "host ") == 0);
    Fake no = { 0 };
    CHECK_EQ_INT(run(&no, NET_TILE_HOST), 0);
    CHECK(strcmp(no.log, "host ") == 0);
}

static void test_join_and_watch(void)
{
    Fake f = { .picks = 1, .racers = 2, .joined = 1 };
    CHECK_EQ_INT(run(&f, NET_TILE_JOIN), 1);
    CHECK(strcmp(f.log, "box join ") == 0);
    Fake w = { .picks = 1, .racers = 8, .joined = 1 };
    CHECK_EQ_INT(run(&w, NET_TILE_WATCH), 1);
    CHECK(strcmp(w.log, "box(watch) join(watch) ") == 0);
}

static void test_box_left_and_no_answer(void)
{
    Fake left = { 0 };
    CHECK_EQ_INT(run(&left, NET_TILE_JOIN), 0);
    CHECK(strcmp(left.log, "box ") == 0);
    Fake silent = { .picks = 2, .racers = 1 };
    CHECK_EQ_INT(run(&silent, NET_TILE_JOIN), 0);
    CHECK(strcmp(silent.log, "box join ") == 0);
}

static void test_full(void)
{
    Fake yes = { .picks = 1, .racers = 8, .yes = 1, .joined = 1 };
    CHECK_EQ_INT(run(&yes, NET_TILE_JOIN), 1);
    CHECK(strcmp(yes.log, "box full? join(watch) ") == 0);
    Fake no = { .picks = 1, .racers = 8 };
    CHECK_EQ_INT(run(&no, NET_TILE_JOIN), 0);
    CHECK(strcmp(no.log, "box full? box ") == 0);
}

static void test_no_room(void)
{
    Fake f = { .picks = 1, .racers = 2, .viewers = 4 };
    CHECK_EQ_INT(run(&f, NET_TILE_WATCH), 0);
    CHECK(strcmp(f.log, "box(watch) no-room box(watch) ") == 0);
}

int main(void)
{
    test_entry();
    test_host();
    test_join_and_watch();
    test_box_left_and_no_answer();
    test_full();
    test_no_room();
    return TEST_REPORT();
}
