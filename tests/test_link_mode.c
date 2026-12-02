/* port (online, link_mode.h): a guest plays in the host's mode while in its game: forced in memory from the host's rules, port.cfg never written, the guest's own mode
 * back when the game is left, and the notice each side of it. */
#include "game/frontend/link_mode.h"
#include "game/race/session_rules.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "test.h"

#include "game/platform/platform.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FILES = 5, FILE_MAX = 16384 };
static struct {
    char name[32];
    uint8_t bytes[FILE_MAX];
    size_t size;
    int present, writes;
} stored[FILES];

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    for (int i = 0; i < FILES; i++)
        if (stored[i].present && strcmp(name, stored[i].name) == 0) {
            uint8_t *copy = malloc(stored[i].size + 1);
            memcpy(copy, stored[i].bytes, stored[i].size);
            *size = stored[i].size;
            return copy;
        }
    return NULL;
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    int at = -1;
    for (int i = 0; i < FILES && at < 0; i++)
        if (stored[i].present && strcmp(name, stored[i].name) == 0) at = i;
    for (int i = 0; i < FILES && at < 0; i++)
        if (!stored[i].present) at = i;
    if (at < 0 || size > FILE_MAX) return false;
    snprintf(stored[at].name, sizeof stored[at].name, "%s", name);
    memcpy(stored[at].bytes, data, size);
    stored[at].size = size, stored[at].present = 1, stored[at].writes++;
    return true;
}

void platform_free_file(uint8_t *data) { free(data); }
bool platform_user_file_exists(const char *name)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(name, &size);
    if (data != NULL) platform_free_file(data);
    return data != NULL;
}

static int writes(void)
{
    int n = 0;
    for (int i = 0; i < FILES; i++) n += stored[i].writes;
    return n;
}

static SessionRules of_mode(int mode)
{
    SessionRules r;
    memset(&r, 0, sizeof r);
    r.mode = (uint8_t)mode;
    return r;
}

static const char *notice(int german)
{
    static char text[96];
    return link_mode_notice(german, text, sizeof text) ? text : "";
}

static void fresh(Profile own)
{
    link_mode_leave();
    (void)notice(0);
    CHECK(port_profile_select(own));
}

static void test_a_guest_takes_the_hosts_mode_and_gets_its_own_back(void)
{
    fresh(PROFILE_RESTOMOD);
    const SessionRules stock = of_mode(SESSION_STOCK);
    const int written = writes();
    CHECK(link_mode_follow(1, &stock));
    CHECK_EQ_INT(port_settings_profile(), PROFILE_STOCK);
    CHECK_EQ_INT(port_settings_own_profile(), PROFILE_RESTOMOD);
    CHECK(strcmp(notice(0), "Host's mode: Stock '96.\nYours returns when you leave.") == 0);
    CHECK(strcmp(notice(0), "") == 0);   /* told once */
    CHECK(!link_mode_follow(1, &stock));   /* the same record again changes nothing */
    CHECK(strcmp(notice(0), "") == 0);
    CHECK(link_mode_leave());
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTOMOD);
    CHECK(strcmp(notice(0), "Back in Restomod '26.") == 0);
    CHECK(!link_mode_leave());
    CHECK_EQ_INT(writes(), written);   /* port.cfg and the mode files untouched */
}

static void test_the_notices_in_german(void)
{
    fresh(PROFILE_STOCK);
    const SessionRules mod = of_mode(SESSION_RESTOMOD);
    CHECK(link_mode_follow(1, &mod));
    CHECK(strcmp(notice(1), "Host's mode: Restomod '26.\nYours returns when you leave.") == 0);
    CHECK(link_mode_leave());
    CHECK(strcmp(notice(1), "Zur\x81" "ck in Stock '96.") == 0);
}

static void test_the_same_mode_a_host_and_no_game_force_nothing(void)
{
    fresh(PROFILE_RESTORED);
    const SessionRules same = of_mode(SESSION_RESTORED), stock = of_mode(SESSION_STOCK);
    CHECK(!link_mode_follow(1, &same));
    CHECK(!link_mode_follow(0, &stock));   /* a host, or no link game */
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTORED);
    CHECK(strcmp(notice(0), "") == 0);
}

/* the host changes its mode, to the guest's own and away again; and the game ends without link_mode_leave being the one that sees it */
static void test_the_mode_follows_the_hosts_changes(void)
{
    fresh(PROFILE_RESTOMOD);
    const SessionRules stock = of_mode(SESSION_STOCK), restored = of_mode(SESSION_RESTORED), mod = of_mode(SESSION_RESTOMOD);
    CHECK(link_mode_follow(1, &stock));
    (void)notice(0);
    CHECK(link_mode_follow(1, &restored));
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTORED);
    CHECK(strcmp(notice(0), "Host's mode: Restored '96.\nYours returns when you leave.") == 0);
    CHECK(link_mode_follow(1, &mod));
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTOMOD);
    CHECK(strcmp(notice(0), "Back in Restomod '26.") == 0);
    CHECK(link_mode_follow(1, &stock));
    CHECK(link_mode_follow(0, NULL));
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTOMOD);
}

/* a host that sends no lobby message: the mode comes with the race's rules and lasts the race, with no notice */
static void test_a_race_only_force_is_quiet_and_ends_in_the_lobby(void)
{
    fresh(PROFILE_RESTOMOD);
    const SessionRules stock = of_mode(SESSION_STOCK);
    CHECK(link_mode_race(&stock));
    CHECK_EQ_INT(port_settings_profile(), PROFILE_STOCK);
    CHECK(strcmp(notice(0), "") == 0);
    CHECK(link_mode_follow(1, NULL));   /* the lobby again */
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTOMOD);
    CHECK(strcmp(notice(0), "") == 0);
    CHECK(!link_mode_race(NULL));
}

/* a mode forced by someone else (a replay) is not the link's to end */
static void test_another_holders_force_stays(void)
{
    fresh(PROFILE_RESTOMOD);
    port_mode_force(PROFILE_STOCK, "a replay");
    CHECK(!link_mode_follow(0, NULL));
    CHECK(!link_mode_leave());
    CHECK_EQ_INT(port_settings_profile(), PROFILE_STOCK);
    port_mode_force_end();
}

/* a notice not yet shown when the game ends is dropped, and no "back" is told for a mode never told */
static void test_an_untold_join_leaves_no_notice(void)
{
    fresh(PROFILE_RESTOMOD);
    const SessionRules stock = of_mode(SESSION_STOCK);
    CHECK(link_mode_follow(1, &stock));
    CHECK(link_mode_leave());
    CHECK(strcmp(notice(0), "") == 0);
}

int main(void)
{
    test_a_guest_takes_the_hosts_mode_and_gets_its_own_back();
    test_the_notices_in_german();
    test_the_same_mode_a_host_and_no_game_force_nothing();
    test_the_mode_follows_the_hosts_changes();
    test_a_race_only_force_is_quiet_and_ends_in_the_lobby();
    test_another_holders_force_stays();
    test_an_untold_join_leaves_no_notice();
    return TEST_REPORT();
}
