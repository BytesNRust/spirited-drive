/* test_net_link_sim.c: whole races, and what happens to them when somebody leaves or lags. Part of that file: included there, where these were, so one run counts every check. */

/* a race run to its end, host and guest: both race the same frames and end, the host's game opens again (net_quit_join_after's first half) */
static void test_race_to_the_end(void)
{
    link_sim_start(8, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races, NULL);
    const int ran = link_sim_run(both_raced, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_marked(HOST, "race_over") == 1);
    CHECK(link_sim_marked(GUEST, "race_over") == 1);
    CHECK(link_sim_marked(HOST, "net_lost") == 0);
    CHECK(link_sim_marked(GUEST, "net_lost") == 0);
    CHECK(link_sim_race_inputs(HOST) != 0);
    CHECK(link_sim_race_wheeled(HOST, 0) > 0);   /* both players drive with a wheel: each machine takes both values */
    CHECK(link_sim_race_wheeled(HOST, 1) > 0);
    CHECK(link_sim_race_frames(HOST) == RACE_FRAMES);
    CHECK(same_frames(HOST, GUEST));   /* the lockstep: both took both players' words, frame by frame */
    if (!ran || link_sim_marked(GUEST, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static int all_racing(void *ctx)
{
    (void)ctx;
    for (int n = HOST; n <= LINK_SIM_NODES; n++)
        if (link_sim_spawned(n) && link_sim_marked(n, "racing") == 0 && link_sim_marked(n, "no_") == 0 && link_sim_marked(n, "lost") == 0) return 0;
    return 1;
}

static int guest_back_or_lost(void *ctx) { return guest_back(ctx) || link_sim_marked(GUEST, "race_over") > 0; }

/* net_quit_host_kill's: the host gone without a word while the race runs: its guest's race is cut, it is back and told the connection was lost */
static void test_host_killed_racing(void)
{
    link_sim_start(9, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_on, NULL);
    CHECK(link_sim_run(all_racing, NULL, 120000));
    CHECK(link_sim_marked(GUEST, "racing") == 1);
    link_sim_kill(HOST);
    const int ran = link_sim_run(guest_back_or_lost, NULL, 120000);
    CHECK(ran);
    char want[96];
    snprintf(want, sizeof want, "back=%d", (int)NET_RETURN_HOST_LOST);
    CHECK(link_sim_marked(GUEST, "race_dropped") == 1);
    CHECK(link_sim_marked(GUEST, want) == 1);
    CHECK(link_sim_marked(GUEST, "told=Connection to the host lost.") == 1);
    if (!ran || link_sim_marked(GUEST, want) != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static int closed_and_back(void *ctx) { return guest_back_or_lost(ctx) && link_sim_marked(HOST, "closed") > 0; }

/* net_quit_host_close's: the host's window closed while the race runs: its guest's race is cut, it is back and told the host closed the game */
static void test_host_closed_racing(void)
{
    link_sim_start(10, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_closes_racing, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_on, NULL);
    const int ran = link_sim_run(closed_and_back, NULL, 120000);
    CHECK(ran);
    char want[96];
    snprintf(want, sizeof want, "back=%d", (int)NET_RETURN_HOST_CLOSED);
    CHECK(link_sim_marked(GUEST, "race_dropped") == 1);
    CHECK(link_sim_marked(GUEST, want) == 1);
    CHECK(link_sim_marked(GUEST, "told=The host closed the game.") == 1);
    if (!ran || link_sim_marked(GUEST, want) != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static int late_in(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "mark:joined=2") > 0 && link_sim_marked(LATE, "central") > 0) || link_sim_marked(LATE, "no_") > 0
           || link_sim_marked(HOST, "race_dropped") > 0 || link_sim_marked(HOST, "lost") > 0;
}

/* net_quit_join_after's: the race run to its end with the guest still in; the host's game opens again (mark:net_reopen) and another guest joins it */
static void test_join_after(void)
{
    link_sim_start(11, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races_on, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_on, NULL);
    link_sim_spawn(LATE, "Late", late_joins, NULL);
    const int ran = link_sim_run(late_in, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_marked(HOST, "race_over") == 1);
    CHECK(link_sim_marked(GUEST, "race_over") == 1);
    CHECK(link_sim_marked(HOST, "mark:net_reopen") == 1);
    CHECK(link_sim_marked(HOST, "mark:joined=2") >= 1);
    CHECK(link_sim_marked(LATE, "central") == 1);
    CHECK(link_sim_marked(GUEST, "back=") == 0);
    CHECK(link_sim_marked(LATE, "back=") == 0);
    if (!ran || link_sim_marked(LATE, "central") != 1) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(LATE);
    link_sim_stop();
}

static int others_raced(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "race_") > 0 && link_sim_marked(GUEST2, "race_") > 0) || link_sim_marked(HOST, "lost") > 0;
}

/* a game of three, its first guest killed while the race runs: the host and the other guest race on to the end, never give a machine up, and are told
 * once who was lost. 1 when that went as it should, for the tests that go on from there */
static int three_one_killed(uint64_t seed, LinkSimScript host, LinkSimScript other)
{
    link_sim_start(seed, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races, NULL);
    link_sim_spawn(GUEST2, "Other", other, NULL);
    CHECK(link_sim_run(all_racing, NULL, 120000));
    CHECK(link_sim_marked(GUEST, "racing") == 1);
    link_sim_kill(GUEST);
    const int ran = link_sim_run(others_raced, NULL, 120000);
    CHECK(ran);
    const int ok = link_sim_marked(HOST, "race_over") == 1 && link_sim_marked(GUEST2, "race_over") == 1;
    CHECK(ok);
    CHECK(link_sim_marked(HOST, "net_lost") == 0);
    CHECK(link_sim_marked(GUEST2, "net_lost") == 0);
    CHECK(link_sim_marked(HOST, "mark:net_others=") == 1);
    CHECK(link_sim_marked(HOST, "mark:net_others=Guest") == 1);
    CHECK(link_sim_marked(GUEST2, "mark:net_others=") == 1);
    CHECK(same_frames(HOST, GUEST2));
    if (!ran || !ok) link_sim_print(HOST), link_sim_print(GUEST2);
    return ran && ok;
}

static int ends_with(int n, const char *prefix, const char *end)
{
    for (int i = 0;; i++) {
        const char *m = link_sim_mark_at(n, i);
        if (m == NULL) return 0;
        const size_t len = strlen(m), e = strlen(end);
        if (strncmp(m, prefix, strlen(prefix)) == 0 && len >= e && strcmp(m + len - e, end) == 0) return 1;
    }
}

/* net_three_guest_kill's: the host is told "... connection lost.", the other guest, who cannot tell, "... left the race." */
static void test_guest_killed(void)
{
    three_one_killed(12, host_races, guest_races);
    CHECK(ends_with(HOST, "mark:net_others=", "connection lost."));
    CHECK(ends_with(GUEST2, "mark:net_others=", "left the race."));
    link_sim_stop();
}

static int lost_late_in(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "mark:joined=3") > 0 && link_sim_marked(LATE, "central") > 0) || link_sim_marked(LATE, "no_") > 0
           || link_sim_marked(HOST, "lost") > 0;
}

static int last_seats(int n)
{
    int seats = -1;
    for (int i = 0; link_sim_mark_at(n, i) != NULL; i++)
        if (strncmp(link_sim_mark_at(n, i), "mark:seats=", 11) == 0) seats = atoi(link_sim_mark_at(n, i) + 11);
    return seats;
}

/* net_three_lost_join's: as the guest killed, then the host's game opens again, the lost guest's seat freed: a late guest joins, and the host holds two
 * seats (the guest that stayed and the late one), not three */
static void test_lost_join(void)
{
    if (three_one_killed(13, host_races_on, guest_races_on)) {
        link_sim_spawn(LATE, "Late", late_joins, NULL);
        const int ran = link_sim_run(lost_late_in, NULL, 120000);
        CHECK(ran);
        CHECK(link_sim_marked(HOST, "mark:net_reopen") == 1);
        CHECK(link_sim_marked(HOST, "tnfs net: the seat of the guest in slot") >= 1);
        CHECK(link_sim_marked(LATE, "central") == 1);
        CHECK(last_seats(HOST) >= 1 && last_seats(HOST) <= 2);
        CHECK(link_sim_marked(GUEST2, "back=") == 0);
        if (!ran || link_sim_marked(LATE, "central") != 1) link_sim_print(HOST), link_sim_print(GUEST2), link_sim_print(LATE);
    }
    link_sim_stop();
}

/* net_invite_key_game's race: an encrypted game races to its end, and no machine logs the key */
static void test_keyed_race(void)
{
    link_sim_start(14, (NetMemFaults){ 0 });
    link_sim_secret(NET_KEY);
    link_sim_spawn(HOST, "Host", host_races, (void *)NET_KEY);
    link_sim_spawn(GUEST, "Guest", guest_races, (void *)KEYED_ADDRESS);
    const int ran = link_sim_run(both_raced, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_marked(HOST, "race_over") == 1);
    CHECK(link_sim_marked(GUEST, "race_over") == 1);
    CHECK(same_frames(HOST, GUEST));
    CHECK(link_sim_secret_logged() == 0);
    if (!ran || link_sim_marked(GUEST, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

/* after a hold the host made up the frames it owed in bursts (drive_clock_due's), none more than half a guest's input queue: drive_run.c's cap (the
 * whole hold's rounds at once overran a third machine's queue). The guests' loops are not held to it there: they step on the host's rounds */
static void host_caught_up(int host)
{
    CHECK(link_sim_race_burst(host) > 1);
    CHECK(link_sim_race_burst(host) <= INPUT_SLOTS / 2);
}

/* net_stall_client's: the guest's whole loop held 3 s mid-race (a dragged window, a slow disk), its transport too: the host's sends wait for room
 * in the window instead of failing, nobody gives the race up, and both race every frame with the same words */
static void test_stall(void)
{
    static const LinkSimHold stall = { .at = 150, .ms = 3000 };
    link_sim_start(15, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_held, (void *)&stall);
    const int ran = link_sim_run(both_raced, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_marked(GUEST, "stalled") == 1);
    CHECK(link_sim_marked(HOST, "net: waited") >= 1);   /* the host's window filled */
    CHECK(link_sim_marked(HOST, "race_over") == 1);
    CHECK(link_sim_marked(GUEST, "race_over") == 1);
    for (int n = HOST; n <= GUEST; n++) {
        CHECK(link_sim_marked(n, "net_lost") == 0);
        CHECK(link_sim_marked(n, "net: race given up") == 0);
        CHECK(link_sim_marked(n, "net: link ") == 0);
    }
    CHECK(link_sim_race_frames(HOST) == RACE_FRAMES);
    CHECK(same_frames(HOST, GUEST));
    host_caught_up(HOST);
    if (!ran || link_sim_marked(GUEST, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

/* #350: a guest of three whose game stops answering mid-race (its whole loop held 45 s, its transport too): the host's sends to it wait for room
 * in the window, fail after the wait's limit, and the host drops it and takes its car over; the host and the other guest race on to the end with
 * the same words, nobody gives the race up, and each is told once who was lost */
static void test_silent_guest(void)
{
    static const LinkSimHold silent = { .at = 100, .ms = 45000 };
    link_sim_start(16, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_held, (void *)&silent);
    link_sim_spawn(GUEST2, "Other", guest_races, NULL);
    const int ran = link_sim_run(others_raced, NULL, 300000);
    CHECK(ran);
    CHECK(link_sim_marked(GUEST, "stalled") == 1);
    CHECK(link_sim_marked(HOST, "net: waited") >= 1);
    static const int stayed[] = { HOST, GUEST2 };
    for (size_t k = 0; k < sizeof stayed / sizeof stayed[0]; k++) {
        const int n = stayed[k];
        CHECK(link_sim_marked(n, "race_over") == 1);
        CHECK(link_sim_marked(n, "net_lost") == 0);
        CHECK(link_sim_marked(n, "net: race given up") == 0);
        CHECK(link_sim_marked(n, "mark:net_others=") == 1);
    }
    CHECK(link_sim_race_frames(HOST) == RACE_FRAMES);
    CHECK(same_frames(HOST, GUEST2));
    host_caught_up(HOST);
    if (!ran || link_sim_marked(GUEST2, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(GUEST2);
    link_sim_stop();
}

static int quitter_back(void *ctx)
{
    (void)ctx;
    const int others = link_sim_spawned(GUEST2) ? link_sim_marked(GUEST2, "race_") > 0 : 1;
    return (link_sim_marked(GUEST, "back=") > 0 && link_sim_marked(HOST, "race_") > 0 && others) || link_sim_marked(GUEST, "no_") > 0
           || link_sim_marked(HOST, "lost") > 0;
}

/* the guest that quit: every machine's menu opened with its pause, and it is told "You left the race." on the Multiplayer screen, once */
static void quitter_told(void)
{
    char want[96];
    snprintf(want, sizeof want, "back=%d", (int)NET_RETURN_LEFT);
    CHECK(link_sim_marked(GUEST, "paused") == 1);
    CHECK(link_sim_marked(GUEST, "menu_end") == 1);
    CHECK(link_sim_marked(GUEST, "race_dropped") == 1);
    CHECK(link_sim_marked(GUEST, "back=") == 1);
    CHECK(link_sim_marked(GUEST, want) == 1);
    CHECK(link_sim_marked(GUEST, "told=You left the race.") == 1);
    CHECK(link_sim_marked(HOST, "menu_end") == 1);
    CHECK(link_sim_marked(HOST, "back=") == 0);
}

/* net_quit_pause's: the guest pauses and ends the game from the menu; the host, its only guest gone, ends its race and is not sent anywhere
 * (its game opening again after, and another joining it, is test_last_guest's) */
static void test_pause_quit(void)
{
    link_sim_start(17, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races_on, NULL);
    link_sim_spawn(GUEST, "Guest", guest_quits, NULL);
    const int ran = link_sim_run(quitter_back, NULL, 120000);
    CHECK(ran);
    quitter_told();
    CHECK(link_sim_marked(HOST, "race_") == 1);
    if (!ran || link_sim_marked(GUEST, "told=You left the race.") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

/* net_quit_last_guest's: the host's only guest pauses and ends the game. The host's race ends with it; the host is told the guest left and that others
 * can join, stays in its game, open again (not sent anywhere), and a second guest joins it there */
static int last_guest_done(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(GUEST, "back=") > 0 && link_sim_marked(HOST, "mark:joined=2") > 0 && link_sim_marked(LATE, "central") > 0)
           || link_sim_marked(GUEST, "no_") > 0 || link_sim_marked(LATE, "no_") > 0 || link_sim_marked(LATE, "back=") > 0;
}
static void test_last_guest(void)
{
    link_sim_start(19, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races_on, NULL);
    link_sim_spawn(GUEST, "Guest", guest_quits, NULL);
    link_sim_spawn(LATE, "Late", late_joins, NULL);
    const int ran = link_sim_run(last_guest_done, NULL, 120000);
    CHECK(ran);
    quitter_told();
    CHECK(link_sim_marked(HOST, "race_dropped") == 1);
    CHECK(link_sim_marked(HOST, "notice=Guest left. Others can join.") == 1);   /* drive_menu.c's banner, once */
    CHECK(link_sim_marked(HOST, "notice=Connection Terminated") == 0);
    CHECK(link_sim_marked(HOST, "mark:net_others=") == 0);
    CHECK(link_sim_marked(HOST, "mark:net_reopen") == 1);
    CHECK(link_sim_marked(HOST, "mark:joined=2") >= 1);
    CHECK(link_sim_marked(LATE, "central") == 1);
    CHECK(link_sim_marked(LATE, "back=") == 0);
    if (!ran || link_sim_marked(LATE, "central") != 1) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(LATE);
    link_sim_stop();
}

/* net_three_pause_quit's: in a game of three the guest pauses and ends the game; the host's and the other guest's menus, open with its pause,
 * close once it is stood in, and both race on to the end with the same words, never give the race up, and are told once that it left */
static void test_three_pause_quit(void)
{
    link_sim_start(18, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_quits, NULL);
    link_sim_spawn(GUEST2, "Other", guest_races, NULL);
    const int ran = link_sim_run(quitter_back, NULL, 120000);
    CHECK(ran);
    quitter_told();
    CHECK(link_sim_marked(GUEST2, "menu_end") == 1);
    static const int stayed[] = { HOST, GUEST2 };
    for (size_t k = 0; k < sizeof stayed / sizeof stayed[0]; k++) {
        const int n = stayed[k];
        CHECK(link_sim_marked(n, "race_over") == 1);
        CHECK(link_sim_marked(n, "net_lost") == 0);
        CHECK(link_sim_marked(n, "net: race given up") == 0);
        CHECK(link_sim_marked(n, "mark:net_others=Guest left the race.") == 1);
    }
    CHECK(link_sim_marked(GUEST2, "back=") == 0);
    CHECK(link_sim_race_frames(HOST) == RACE_FRAMES);
    CHECK(same_frames(HOST, GUEST2));
    if (!ran || link_sim_marked(GUEST2, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(GUEST2);
    link_sim_stop();
}

static int three_slow_raced(void *ctx)
{
    return both_raced(ctx) && (link_sim_marked(GUEST2, "race_") > 0 || link_sim_marked(GUEST2, "no_") > 0);
}

/* BYTES-689: the guest primes its queues with the host's wait (004fbac8, sent in the setup at +0x30c). The host measures it from the ping:
 * 200 ms each way is 400 ms there and back, the longest wait (8). With two guests the one delay is every link's */
static void high_ping_race(uint64_t seed, int guests)
{
    link_sim_start(seed, (NetMemFaults){ .delay_min_ms = 200, .delay_max_ms = 200 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races, NULL);
    if (guests > 1) link_sim_spawn(GUEST2, "Other", guest_races, NULL);
    const int ran = link_sim_run(guests > 1 ? three_slow_raced : both_raced, NULL, 240000);
    CHECK(ran);
    CHECK(link_sim_race_wait_ticks(HOST) == 8);   /* else the test proves nothing */
    for (int n = GUEST; n < GUEST + guests; n++) {
        CHECK(link_sim_race_wait_ticks(n) == 8);
        CHECK(link_sim_marked(n, "race_over") == 1);
        CHECK(same_frames(HOST, n));
    }
    if (!ran) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static void test_high_ping_race(void) { high_ping_race(31, 1); }
static void test_high_ping_three(void) { high_ping_race(32, 2); }

/* a machine that hosted at a high ping still holds that wait when it joins another's game as a guest */
static void guest_who_hosted(void *ctx)
{
    link_sim_race_left_wait(8);
    guest_raced(ctx);
}

static void test_left_wait(void)
{
    link_sim_start(33, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_who_hosted, NULL);
    const int ran = link_sim_run(both_raced, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_race_wait_ticks(HOST) < 6);
    CHECK(link_sim_race_wait_ticks(GUEST) == link_sim_race_wait_ticks(HOST));
    CHECK(same_frames(HOST, GUEST));
    if (!ran) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}
