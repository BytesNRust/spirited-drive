/* A machine the host lost is taken off the link game's counts once, whatever tells of it: a failed send (link_drop) and, later, its
 * connection going (link_lost_link) are the same machine. Counted twice, `joined` reached 0 with others still linked (the host takes the game as
 * dropped) or went below it. The counts are link_game's, as the host has them after the start (unknown_4bc6ac 0). */
#include "game/frontend/link_central.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/net/net_protocol.h"

#include "tests/test.h"

#include <stdint.h>
#include <string.h>

/* the executable's words and the transport's calls link_messages.c makes: none of them is asked anything here */
LinkGame link_game;
MenuWords menu_words;
static int joins;
void link_entries_sync(void) { for (int i = 0; i < RACE_NET_ENTRIES; i++) link_game.entries[i].unknown_00 = (uint32_t)link_game.handles[i].open; }
int link_index(uint32_t link) { return link < RACE_NET_PLAYERS_AT ? -1 : (int)((link - RACE_NET_PLAYERS_AT) / RACE_NET_ENTRY_SIZE); }
int32_t link_write(uint32_t link, const uint8_t *data, int32_t size) { return (void)link, (void)data, (void)size, 0; }
void link_close_entry(uint32_t link) { (void)link; }
void link_forget(const uint8_t *name) { (void)name; }
int link_protocol(void) { return NET_PROTOCOL; }
void link_central_other_version(void) {}
void link_service(void) {}
int32_t link_clock(void) { return 0; }
int32_t link_join(const RaceNetLink *entry) { link_game.handles[entry - link_game.entries].open = 1; return ++joins; }

#define L (&link_game)

enum { GUEST = 1, SECOND = 2, VIEWER = 3 };   /* slots: the host is 0, then the guests, then the viewer */

static uint32_t link_at(int entry) { return RACE_NET_PLAYERS_AT + (uint32_t)entry * RACE_NET_ENTRY_SIZE; }

/* a host after its start with two guests (entries 0 and 1) and a viewer (the first viewers' entry) */
static InputQueue queues[RACE_PLAYERS];
static PlayerRecord records[RACE_PLAYERS];

static void racing_host(void)
{
    memset(L, 0, sizeof *L);
    memset(&menu_words, 0, sizeof menu_words);
    memset(queues, 0, sizeof queues);   /* each case its own: the link code's spare ones keep a case's drops */
    L->queues = queues, L->records = records;
    menu_words.mode_menu = 1, menu_words.intro_seen = 1, menu_words.link_game = 1;
    L->state[RACE_NET_AT_HUMANS] = 3, L->state[RACE_NET_AT_OTHERS] = 1;
    L->links[GUEST] = link_at(0), L->links[SECOND] = link_at(1), L->links[VIEWER] = link_at(RACE_NET_KIND0_FIRST);
    L->handles[0].open = L->handles[1].open = L->handles[RACE_NET_KIND0_FIRST].open = 1;
    L->joined = 3;
    L->counts.unknown_4bc6d8 = 3, L->counts.unknown_4bc6da = 1;
}

static void test_a_connection_lost_counts_once(void)
{
    racing_host();
    link_lost_link(0, link_at(0));
    CHECK_EQ_INT(L->joined, 2);
    CHECK_EQ_INT(L->counts.unknown_4bc6d8, 2);
    CHECK_EQ_INT(menu_words.link_lost, 0);
}

static void test_a_guest_dropped_then_lost_counts_once(void)
{
    racing_host();
    link_drop(GUEST);
    link_lost_link(0, link_at(0));
    CHECK_EQ_INT(L->joined, 2);
    CHECK_EQ_INT(L->counts.unknown_4bc6d8, 2);
    CHECK_EQ_INT(menu_words.link_lost, 0);
}

static void test_a_viewer_whose_sends_keep_failing_counts_once(void)
{
    racing_host();
    for (int i = 0; i < 5; i++) link_drop(VIEWER);
    CHECK_EQ_INT(L->joined, 2);
    CHECK_EQ_INT(L->counts.unknown_4bc6da, 0);
    CHECK_EQ_INT(menu_words.link_lost, 0);
    link_lost_link(0, link_at(RACE_NET_KIND0_FIRST));
    CHECK_EQ_INT(L->joined, 2);
    CHECK_EQ_INT(L->counts.unknown_4bc6da, 0);
}

static void test_a_lost_machine_a_send_then_fails_on_counts_once(void)
{
    racing_host();
    link_lost_link(0, link_at(RACE_NET_KIND0_FIRST));
    L->handles[RACE_NET_KIND0_FIRST].open = 0;
    link_drop(VIEWER);
    CHECK_EQ_INT(L->joined, 2);
}

static void test_the_host_still_leaves_when_every_machine_is_gone(void)
{
    racing_host();
    link_drop(GUEST);
    link_drop(SECOND);
    CHECK_EQ_INT(menu_words.link_lost, 0);
    link_lost_link(0, link_at(RACE_NET_KIND0_FIRST));
    CHECK_EQ_INT(L->joined, 0);
    CHECK_EQ_INT(menu_words.link_lost, 1);
}

/* the guests the host gave up in a race (0041019c is the race's: L->stand_in) stay out of the segments after (drive_run.c run_linked reads L->lost); a guest that
 * stood itself in, and one dropped between races (the game shut, nothing stands in), do not */
static int stood_in;
static void race_stands_in(int16_t player) { stood_in = player; }

static void test_a_guest_dropped_in_the_race_is_lost(void)
{
    racing_host();
    L->stand_in = race_stands_in, stood_in = 0;
    link_drop(GUEST);
    CHECK_EQ_INT(L->lost[GUEST], 1);
    CHECK_EQ_INT(stood_in, GUEST);
    CHECK_EQ_INT(L->lost[SECOND], 0);
}

static void test_a_guest_whose_link_went_in_the_race_is_lost(void)
{
    racing_host();
    L->stand_in = race_stands_in, stood_in = 0;
    link_lost_link(0, link_at(1));
    CHECK_EQ_INT(L->lost[SECOND], 1);
    CHECK_EQ_INT(stood_in, SECOND);
}

static void test_a_guest_dropped_between_races_is_not_lost(void)
{
    racing_host();   /* no race: L->stand_in is NULL */
    link_drop(GUEST);
    CHECK_EQ_INT(L->lost[GUEST], 0);
    link_lost_link(0, link_at(1));
    CHECK_EQ_INT(L->lost[SECOND], 0);
}

static void test_a_guest_that_stood_itself_in_is_not_lost(void)
{
    racing_host();
    L->stand_in = race_stands_in, stood_in = 0;
    uint8_t block[RACE_NET_STANDIN_BLOCK] = { 10, 0, 0, 0, 1, 0 };   /* kind 10, the guest's own word (player 1: block[1 + 1]) set */
    link_receive(link_at(0), block, sizeof block);
    CHECK_EQ_INT(stood_in, GUEST);
    CHECK_EQ_INT(L->lost[GUEST], 0);
}

/* a seat filled again (a new machine in the same entry) is a new machine: its loss counts */
static void test_a_refilled_entry_counts_again(void)
{
    racing_host();
    link_lost_link(0, link_at(0));
    L->handles[0].open = 0;
    link_entries_sync();
    const uint8_t record[RACE_NET_ASK] = { 0 };
    race_net_queue_push(&L->queue, (const uint8_t *)"new", 0, record);   /* a player's ask, as the join handler queues it */
    link_add_new_players();
    CHECK_EQ_INT(joins, 1);
    const int32_t joined = L->joined;
    link_lost_link(0, link_at(0));
    CHECK_EQ_INT(L->joined, joined - 1);
}

int main(void)
{
    test_a_connection_lost_counts_once();
    test_a_guest_dropped_then_lost_counts_once();
    test_a_viewer_whose_sends_keep_failing_counts_once();
    test_a_lost_machine_a_send_then_fails_on_counts_once();
    test_the_host_still_leaves_when_every_machine_is_gone();
    test_a_refilled_entry_counts_again();
    test_a_guest_dropped_in_the_race_is_lost();
    test_a_guest_whose_link_went_in_the_race_is_lost();
    test_a_guest_dropped_between_races_is_not_lost();
    test_a_guest_that_stood_itself_in_is_not_lost();
    return TEST_REPORT();
}
