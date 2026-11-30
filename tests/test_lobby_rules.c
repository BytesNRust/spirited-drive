/* The host's rules in the lobby (lobby_rules.h): after the settings message, kept by a guest, ignored by one that knows none. */
#include "game/race/lobby_rules.h"
#include "game/race/race_net.h"
#include "game/sys/port_settings.h"
#include "tests/test.h"

#include <string.h>

static SessionRules sample(void)
{
    SessionRules r;
    memset(&r, 0, sizeof r);
    r.mode = SESSION_STOCK, r.difficulty = 1, r.weather = 2, r.reverse = 1, r.time_of_day = 1, r.light_time = LIGHT_TIME_NIGHT, r.variants = 1;
    memset(r.paint, 0xff, sizeof r.paint);
    return r;
}

static void settings_bytes(uint8_t *s)
{
    for (int i = 0; i < RACE_NET_SETTINGS; i++) s[i] = (uint8_t)(i + 1);
    s[0] = RACE_NET_SETTINGS_KIND, s[1] = 0;
}

static void test_the_rules_ride_after_the_settings(void)
{
    uint8_t settings[RACE_NET_SETTINGS], out[LOBBY_SETTINGS_MAX];
    settings_bytes(settings);
    const SessionRules r = sample();
    lobby_rules_forget();
    CHECK(lobby_rules_get() == NULL);
    const int32_t size = lobby_rules_append(settings, &r, out);
    CHECK_EQ_INT(size, RACE_NET_SETTINGS + SESSION_RULES_SIZE);
    CHECK_MEM(out, settings, RACE_NET_SETTINGS);
    lobby_rules_take(out, size);
    const SessionRules *got = lobby_rules_get();
    CHECK(got != NULL);
    if (got != NULL) CHECK(got->mode == SESSION_STOCK && got->weather == 2 && got->reverse == 1 && got->light_time == LIGHT_TIME_NIGHT);
}

/* an older host's message, one cut short and one that is not the record: no rules, and none of an earlier host's kept */
static void test_a_message_without_rules_clears_them(void)
{
    uint8_t settings[RACE_NET_SETTINGS], out[LOBBY_SETTINGS_MAX];
    settings_bytes(settings);
    const SessionRules r = sample();
    const int32_t size = lobby_rules_append(settings, &r, out);
    const int32_t shorter[] = { RACE_NET_SETTINGS, RACE_NET_SETTINGS + 8, size - 1 };
    for (int i = 0; i < 3; i++) {
        lobby_rules_take(out, size);
        lobby_rules_take(out, shorter[i]);
        CHECK(lobby_rules_get() == NULL);
    }
    lobby_rules_take(out, size);
    out[RACE_NET_SETTINGS] = 'X';
    lobby_rules_take(out, size);
    CHECK(lobby_rules_get() == NULL);
    lobby_rules_take(out, 0);
    CHECK(lobby_rules_get() == NULL);
}

/* a later record has more after the known fields: still read */
static void test_a_later_hosts_longer_record_reads(void)
{
    uint8_t settings[RACE_NET_SETTINGS], out[LOBBY_SETTINGS_MAX + 6];
    settings_bytes(settings);
    const SessionRules r = sample();
    memset(out, 0xee, sizeof out);
    lobby_rules_append(settings, &r, out);
    out[RACE_NET_SETTINGS + SESSION_VERSION_AT] = SESSION_RULES_VERSION + 1;
    lobby_rules_forget();
    lobby_rules_take(out, (int32_t)sizeof out);
    CHECK(lobby_rules_get() != NULL);
}

/* a host sends again when its rules change by themselves: the weather, the time, the mode move none of the settings' words */
static void test_a_change_of_the_rules_is_due(void)
{
    uint8_t settings[RACE_NET_SETTINGS], out[LOBBY_SETTINGS_MAX];
    settings_bytes(settings);
    SessionRules r = sample();
    lobby_rules_forget();
    CHECK_EQ_INT(lobby_rules_due(&r), 1);
    lobby_rules_append(settings, &r, out);
    CHECK_EQ_INT(lobby_rules_due(&r), 0);
    r.weather = 0;
    CHECK_EQ_INT(lobby_rules_due(&r), 1);
    lobby_rules_append(settings, &r, out);
    r.light_time = LIGHT_TIME_DUSK;   /* the night to the dusk: byte 20 stays, the last one moves */
    CHECK_EQ_INT(lobby_rules_due(&r), 1);
    lobby_rules_append(settings, &r, out);
    r.mode = SESSION_RESTOMOD;
    CHECK_EQ_INT(lobby_rules_due(&r), 1);
    lobby_rules_append(settings, &r, out);
    lobby_rules_forget();
    CHECK_EQ_INT(lobby_rules_due(&r), 1);   /* a new game: sent again */
}

static void nothing_lock(void *ctx, uint32_t lock) { (void)ctx, (void)lock; }
static int16_t no_slot(void *ctx, uint32_t link) { (void)ctx, (void)link; return -1; }

/* the settings' handler, which every release has: a guest takes the message's own bytes and nothing past them */
static void test_the_settings_handler_takes_only_the_settings(void)
{
    uint8_t settings[RACE_NET_SETTINGS], out[LOBBY_SETTINGS_MAX];
    settings_bytes(settings);
    const SessionRules r = sample();
    lobby_rules_append(settings, &r, out);
    uint8_t kept[RACE_NET_SETTINGS + 16];
    memset(kept, 0, sizeof kept);
    int32_t flags[RACE_NET_SET_WORDS] = { 0 };
    RaceNetSettingsIn in = { 0, 0, kept, flags, 0 };
    static const RaceNetSettingsInOps ops = { NULL, nothing_lock, nothing_lock, no_slot };
    race_net_on_settings(&ops, &in, 0, out);
    CHECK_MEM(kept + RACE_NET_SET_TYPE, settings + RACE_NET_SET_TYPE, RACE_NET_SETTINGS - RACE_NET_SET_TYPE);
    static const uint8_t untouched[16];
    CHECK_MEM(kept + RACE_NET_SETTINGS, untouched, sizeof untouched);
    CHECK_EQ_INT(in.unknown_50a5ba, 1);
}

int main(void)
{
    test_the_rules_ride_after_the_settings();
    test_a_message_without_rules_clears_them();
    test_a_later_hosts_longer_record_reads();
    test_a_change_of_the_rules_is_due();
    test_the_settings_handler_takes_only_the_settings();
    return TEST_REPORT();
}
