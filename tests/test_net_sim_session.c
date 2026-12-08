/* The session layer of a LAN game on the in-memory network (tests/support/net_sim.h): hosts, joins, a host or a guest that dies, over many seeds and loss
 * rates. Deterministic: a failing seed fails every run, and NET_SIM_SEED=<n> runs that one alone, its trace printed. */
#include "tests/support/net_sim.h"

#include "tests/test.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { SEEDS = 25, LATE_MS = 50 };

static const int LOSSES[] = { 0, 2, 10 };

static uint64_t only_seed;   /* NET_SIM_SEED, 0 for the list */

static NetMemFaults faults_at(int loss)
{
    const NetMemFaults f = { loss, 0, 0, 20 };   /* 0..20 ms a datagram: a LAN with some jitter, so datagrams overtake each other */
    return f;
}

static int failed_before;

/* After each run: on a new failure, the seed and the network's last events */
static void run_done(const char *scenario, int loss)
{
    if (test_failures != failed_before || only_seed != 0) {
        fprintf(stderr, "%s: loss %d %%, seed %llu (NET_SIM_SEED=%llu reruns it)\n", scenario, loss, (unsigned long long)net_mem_seed(),
                (unsigned long long)net_mem_seed());
        net_mem_trace(stderr, 200);
    }
    failed_before = test_failures;
    net_sim_stop();
}

/* S1: a host and two guests: both join, and every node sees the same room (the host seats exactly the two) */
static void s1_join(uint64_t seed, int loss)
{
    net_sim_start(3, seed, faults_at(loss));
    CHECK_EQ_INT(net_sim_host(0), 1);
    const uint32_t began = net_sim_ticks();
    CHECK_EQ_INT(net_sim_join(1), 1);
    CHECK_EQ_INT(net_sim_join(2), 1);
    net_sim_steps(20);
    CHECK_EQ_INT(net_sim_seats(0), 2);
    CHECK_EQ_INT(net_sim_seated(0, 1), 1);
    CHECK_EQ_INT(net_sim_seated(0, 2), 1);
    CHECK_EQ_INT(net_sim_node(0)->joins, 2);
    CHECK(net_sim_node(1)->rec.s.joined != 0 && net_sim_node(2)->rec.s.joined != 0);
    CHECK(net_sim_ticks() - began < 3000);   /* two joins inside 30 s of play even with five searches each */
    run_done("S1 join", loss);
}

/* The tick at which `done` first holds, stepping at most `steps`; 0 when it never did */
static uint32_t step_until(int (*done)(int), int arg, int steps)
{
    for (int i = 0; i < steps; i++) {
        if (done(arg)) return net_sim_ticks();
        net_sim_step();
    }
    return done(arg) ? net_sim_ticks() : 0;
}

static int host_lost(int guest) { return net_sim_node(guest)->rec.s.joined == 0; }
static int seat_freed(int guest) { return !net_sim_seated(0, guest); }

/* the host and both guests in the game, then play for a while that the seed picks (so the kill falls anywhere in the pulses' period) */
static void three_in_game(uint64_t seed, int loss)
{
    net_sim_start(4, seed, faults_at(loss));
    CHECK_EQ_INT(net_sim_host(0), 1);
    CHECK_EQ_INT(net_sim_join(1), 1);
    CHECK_EQ_INT(net_sim_join(2), 1);
    net_sim_steps(100 + (int)(seed * 37 % 150));
    CHECK_EQ_INT(net_sim_seats(0), 2);
}

/* A count of `seat` ticks, refreshed by each pulse (every `pulse` ticks) the other end hears, ends between seat - pulse and seat ticks after the kill when
 * every pulse was heard; a pulse lost lets it end earlier, never later. A datagram's delay (at most 20 ms) moves either end by up to two ticks */
static void check_window(int after, int loss, const NetRuntime *rt)
{
    enum { DELAY_TICKS = 2 };
    CHECK(after <= rt->now + DELAY_TICKS + 1);
    if (loss == 0) CHECK(after >= rt->now - rt->stamp - DELAY_TICKS);
    CHECK(after > 0);
}

/* S2: the host dies: each guest finds its host gone within the seat's count after the last pulse it heard, and not before the host died */
static void s2_host_killed(uint64_t seed, int loss)
{
    three_in_game(seed, loss);
    CHECK(!host_lost(1) && !host_lost(2));
    const uint32_t killed = net_sim_ticks();
    net_sim_kill(0);
    for (int g = 1; g <= 2; g++) {
        const uint32_t lost = step_until(host_lost, g, 1000);
        CHECK(lost != 0);
        check_window((int)(lost - killed), loss, &net_sim_node(g)->rt);
    }
    run_done("S2 host killed", loss);
}

/* S3: a guest dies: the host frees its seat within the seat's count, a new guest takes it, and the room is the same on every node */
static void s3_guest_killed(uint64_t seed, int loss)
{
    three_in_game(seed, loss);
    const uint32_t killed = net_sim_ticks();
    net_sim_kill(2);
    const uint32_t freed = step_until(seat_freed, 2, 1000);
    CHECK(freed != 0);
    check_window((int)(freed - killed), loss, &net_sim_node(0)->rt);
    CHECK_EQ_INT(net_sim_seats(0), 1);
    CHECK_EQ_INT(net_sim_join(3), 1);
    net_sim_steps(20);
    CHECK_EQ_INT(net_sim_seats(0), 2);
    CHECK_EQ_INT(net_sim_seated(0, 1), 1);
    CHECK_EQ_INT(net_sim_seated(0, 3), 1);
    CHECK(!host_lost(1) && !host_lost(3));
    run_done("S3 guest killed", loss);
}

/* A run's hash: three nodes in a game on a lossy network, the host killed, the guests left to find out */
static uint64_t hashed_run(uint64_t seed)
{
    three_in_game(seed, 10);
    net_sim_kill(0);
    net_sim_steps(500);
    const uint64_t hash = net_mem_hash();
    run_done("S4 determinism", 10);
    return hash;
}

/* S4: the same seed gives the same network, datagram for datagram; another seed another one */
static void s4_determinism(void)
{
    const uint64_t first = hashed_run(7);
    CHECK(first == hashed_run(7));
    CHECK(first != hashed_run(8));
}

/* The simulator's own cost: 10 000 steps (100 s of play) of a game of three in well under a second of the processor */
static void ten_thousand_steps(void)
{
    three_in_game(3, 2);
    const clock_t began = clock();
    net_sim_steps(10000);
    const double seconds = (double)(clock() - began) / CLOCKS_PER_SEC;
    CHECK_EQ_INT(net_sim_seats(0), 2);
    CHECK(seconds < 1.0);
    fprintf(stderr, "10000 steps: %.3f s\n", seconds);
    run_done("10000 steps", 2);
}

static int run(uint64_t seed) { return only_seed == 0 || seed == only_seed; }

int main(void)
{
    const char *const pinned = getenv("NET_SIM_SEED");
    only_seed = pinned != NULL ? strtoull(pinned, NULL, 10) : 0;
    for (size_t l = 0; l < sizeof LOSSES / sizeof LOSSES[0]; l++)
        for (uint64_t seed = 1; seed <= SEEDS; seed++)
            if (run(seed)) s1_join(seed, LOSSES[l]), s2_host_killed(seed, LOSSES[l]), s3_guest_killed(seed, LOSSES[l]);
    if (only_seed == 0) s4_determinism(), ten_thousand_steps();
    return TEST_REPORT_GATE("net_sim_session");
}
