/* The host's game opening again after a race (link_reopen_after_race): the seat of a guest the host gave up in the race is freed, one of a guest that is still
 * there is not, also when that guest stood itself in (Shift+Keypad 1, or reversing behind the start line: its stand-in word is set, it is not lost). The host's
 * transport is a real one over the loopback; the link game's entries are recorded. */
#define _POSIX_C_SOURCE 200809L
#include "game/frontend/link_central.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/net/net_protocol.h"
#include "game/net/net_server.h"
#include "game/platform/platform.h"
#include "game/race/session_rules.h"
#include "game/sys/timer.h"

#include "tests/test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint32_t ticks(void *ctx)
{
    (void)ctx;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 100 + t.tv_nsec / 10000000);
}

/* --- the executable's words and calls link_session.c makes (the entries' calls are recorded) --- */

LinkGame link_game;
MenuWords menu_words;
char frontend_player_name[32] = "guest";

static int forgotten[RACE_NET_ENTRIES], closed[RACE_NET_ENTRIES];

void link_service(void) { net_runtime_service(&link_game.rt); }
int32_t link_join(const RaceNetLink *entry) { return (void)entry, 0; }
const char *link_text(uint32_t at) { return (void)at, ""; }
void glue_banner_wait(void *ctx, const char *text, int32_t time) { (void)ctx, (void)text, (void)time; }
void link_central_left_forget(void) {}
void link_mode_left(void) {}
int link_protocol(void) { return NET_PROTOCOL; }
void link_entries_sync(void) {}
void link_shut_down(void) { net_runtime_shutdown(&link_game.rt); }
int link_index(uint32_t link) { return link < RACE_NET_PLAYERS_AT ? -1 : (int)((link - RACE_NET_PLAYERS_AT) / RACE_NET_ENTRY_SIZE); }
void link_forget(const uint8_t *name) { forgotten[name[0] - 1]++; }   /* each entry's name starts with its number + 1 */
void link_close_entry(uint32_t link) { closed[link_index(link)]++; }
void link_rules_compose(const uint8_t *records, int humans, SessionRules *out) { (void)records, (void)humans, memset(out, 0, sizeof *out); }

bool platform_key_down(int scancode) { return (void)scancode, false; }
uint8_t *platform_read_file(const char *path, size_t *size) { return (void)path, (void)size, NULL; }
uint8_t *platform_read_user_file(const char *name, size_t *size) { return (void)name, (void)size, NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size) { return (void)name, (void)data, (void)size, false; }
void platform_free_file(uint8_t *data) { free(data); }
uint32_t timer_ticks(void) { return ticks(NULL); }

#define L (&link_game)

enum { LOST = 1, SELF = 2 };   /* slots: the host is 0, then the guests */

static const uint8_t GUID[NET_GUID] = "TNFS link test!";

static uint32_t link_at(int entry) { return RACE_NET_PLAYERS_AT + (uint32_t)entry * RACE_NET_ENTRY_SIZE; }

/* a host after its race: its game shut, two guests (entries 0 and 1), the race's stand-in words and flags as each case sets them */
static void shut_host(void)
{
    memset(forgotten, 0, sizeof forgotten);
    memset(closed, 0, sizeof closed);
    memset(L->stand_ins, 0, sizeof L->stand_ins);
    memset(L->lost, 0, sizeof L->lost);
    memset(&menu_words, 0, sizeof menu_words);
    menu_words.mode_menu = 1, menu_words.link_game = 1;
    L->unknown_4bc6ac = 0;
    L->links[LOST] = link_at(0), L->links[SELF] = link_at(1);
    for (int i = 0; i < RACE_NET_ENTRIES; i++) L->entries[i].name[0] = (uint8_t)(i + 1);
    L->session.s.server->word_8 = 1;   /* shut: a race's start closed it */
}

static void test_a_guest_given_up_is_freed_one_that_stood_itself_in_is_not(void)
{
    shut_host();
    L->stand_ins[1 + LOST] = 1, L->lost[LOST] = 1;   /* given up by the host in the race */
    L->stand_ins[1 + SELF] = 1;                      /* stood itself in: still connected */
    CHECK_EQ_INT(link_reopen_after_race(), 1);
    CHECK_EQ_INT(forgotten[0], 1);                   /* the lost guest's seat is freed */
    CHECK_EQ_INT(closed[0], 1);
    CHECK_EQ_INT(forgotten[1], 0);                   /* the guest that is there keeps its seat */
    CHECK_EQ_INT(closed[1], 0);
    CHECK_EQ_INT(L->stand_ins[1 + LOST], 0);         /* every word is clear for the reopened game */
    CHECK_EQ_INT(L->stand_ins[1 + SELF], 0);
    CHECK_EQ_INT(L->lost[LOST], 0);
    CHECK_EQ_INT(L->unknown_4bc6ac, 1);              /* and the game is open again */
}

static void test_a_guest_that_only_stood_itself_in_keeps_its_seat(void)
{
    shut_host();
    L->stand_ins[1 + SELF] = 1;
    CHECK_EQ_INT(link_reopen_after_race(), 1);
    CHECK_EQ_INT(forgotten[0] + forgotten[1], 0);
    CHECK_EQ_INT(closed[0] + closed[1], 0);
    CHECK_EQ_INT(L->stand_ins[1 + SELF], 0);
}

static void test_a_race_nobody_left_reopens_as_before(void)
{
    shut_host();
    CHECK_EQ_INT(link_reopen_after_race(), 1);
    CHECK_EQ_INT(forgotten[0] + forgotten[1], 0);
}

int main(void)
{
    setenv("TNFS_NET_LOOPBACK", "1", 1);   /* this machine alone */
    memset(&menu_words, 0, sizeof menu_words);
    memset(&link_game, 0, sizeof link_game);
    net_runtime_init(&link_game.rt, 0, NULL, NULL, ticks);
    CHECK_EQ_INT(net_runtime_init_service(&link_game.rt, &link_game.session, GUID, "host", "host"), 1);
    uint8_t params[NET_GAME_PARAMS] = "race";
    params[0x40] = 4;
    CHECK_EQ_INT(net_runtime_new_game(&link_game.rt, &link_game.session.s, params, "", 0x442ec0), 1);

    test_a_guest_given_up_is_freed_one_that_stood_itself_in_is_not();
    test_a_guest_that_only_stood_itself_in_keeps_its_seat();
    test_a_race_nobody_left_reopens_as_before();

    net_runtime_shutdown(&link_game.rt);
    net_runtime_kill_service(&link_game.rt, &link_game.session.s);
    return TEST_REPORT();
}
