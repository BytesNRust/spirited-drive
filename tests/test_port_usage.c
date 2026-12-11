/* game/sys/port_usage.h: nothing kept or sent without consent; the ID, the queue, the answers and the mark of a session that ended badly. No test
 * touches the network: the send is a fake. */
#include "game/sys/port_usage.h"
#include "game/sys/port_extras.h"
#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/platform/platform.h"
#include "test.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* in-memory user files */
enum { FILES = 8 };
static struct { char name[32]; uint8_t data[USAGE_QUEUE_MAX]; size_t size; int present; } files[FILES];
static int writes;
static const char *unreadable;   /* a file that is there and cannot be read now */

static int slot_of(const char *name, int create)
{
    for (int i = 0; i < FILES; i++)
        if (files[i].present && strcmp(files[i].name, name) == 0) return i;
    if (!create) return -1;
    for (int i = 0; i < FILES; i++)
        if (!files[i].present) return files[i].present = 1, files[i].size = 0, snprintf(files[i].name, sizeof files[i].name, "%s", name), i;
    return -1;
}

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    const int i = slot_of(name, 0);
    if (i < 0 || (unreadable != NULL && strcmp(unreadable, name) == 0)) return NULL;
    uint8_t *copy = malloc(files[i].size + 1);
    memcpy(copy, files[i].data, files[i].size);
    *size = files[i].size;
    return copy;
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    const int i = slot_of(name, 1);
    if (i < 0 || size > sizeof files[i].data) return false;
    writes++;
    memcpy(files[i].data, data, size);
    files[i].size = size;
    return true;
}

bool platform_remove_user_file(const char *name)
{
    const int i = slot_of(name, 0);
    if (i >= 0) files[i].present = 0;
    return true;
}

bool platform_user_file_exists(const char *name) { return slot_of(name, 0) >= 0; }
void platform_free_file(uint8_t *data) { free(data); }

static const char *file_text(const char *name)
{
    static char text[USAGE_QUEUE_MAX + 1];
    const int i = slot_of(name, 0);
    const size_t n = i < 0 ? 0 : files[i].size;
    if (n) memcpy(text, files[i].data, n);
    text[n] = '\0';
    return text;
}

/* the fake ports */
static int64_t clock_now;
static int sends, reply, randoms;
static char sent_body[USAGE_BODY_MAX + 1];
static int64_t now(void) { return clock_now; }
static int random_bytes(uint8_t out[16])
{
    randoms++;
    for (int i = 0; i < 16; i++) out[i] = (uint8_t)(randoms * 16 + i);
    return 1;
}
static void send_body(const char *body)
{
    sends++;
    reply = -1;   /* out until the test answers */
    snprintf(sent_body, sizeof sent_body, "%s", body);
}
static int answer(void) { return reply; }

static const UsagePorts PORTS = { now, random_bytes, send_body, answer };

static void fresh(void)
{
    memset(files, 0, sizeof files);
    unreadable = NULL;
    writes = sends = randoms = 0, reply = 0, sent_body[0] = '\0', clock_now = 1000;
    port_usage_reset_for_tests();
    port_usage_set_ports(&PORTS);
    port_usage_set_version("0.13.0");
}

/* a new program: the same files, nothing remembered */
static void restart(void)
{
    port_usage_reset_for_tests();
    port_usage_set_ports(&PORTS);
    port_usage_set_version("0.13.0");
    sends = 0, reply = 0;
}

static const UsageSessionStart START = { .mode = "stock", .lang = "en", .width = 640, .height = 480, .input = "keyboard", .data = "gamedata" };
static const UsageRaceEnd RACE = { .track = "city", .car = "rx7", .mode = "stock", .kind = "single", .laps = 1, .result = "finished", .position = 3, .seconds = 200 };

static int count(const char *text, const char *what)
{
    int n = 0;
    for (const char *p = text; (p = strstr(p, what)) != NULL; p += strlen(what)) n++;
    return n;
}

/* without consent: no file, no ID, nothing sent, whatever happens */
static void test_nothing_without_consent(void)
{
    fresh();
    CHECK(!port_usage_enabled());
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_where("race", "city", "stock");
    port_usage_race_end(&RACE);
    port_usage_send();
    port_usage_session_end();
    char id[USAGE_ID_LEN + 1];
    CHECK(!port_usage_id(id));
    CHECK_EQ_INT(sends, 0);
    CHECK_EQ_INT(writes, 0);
    CHECK_EQ_INT(randoms, 0);
}

static void test_consent_is_kept_and_taken_back(void)
{
    fresh();
    port_usage_set_enabled(1);
    CHECK(port_usage_enabled());
    restart();
    CHECK(port_usage_enabled());
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_send();
    char id[USAGE_ID_LEN + 1];
    CHECK(port_usage_id(id));
    port_usage_set_enabled(0);
    CHECK(!port_usage_enabled());
    CHECK(!port_usage_id(id));
    CHECK(strcmp(file_text("usage_queue.cfg"), "") == 0);
    CHECK(!platform_user_file_exists("running.cfg"));
    restart();
    CHECK(!port_usage_enabled());
}

static void test_a_session_is_sent_under_one_id(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    clock_now = 1100;
    port_usage_race_end(&RACE);
    CHECK_EQ_INT(sends, 0);
    port_usage_send();
    CHECK_EQ_INT(sends, 1);
    char id[USAGE_ID_LEN + 1];
    CHECK(port_usage_id(id));
    CHECK(usage_id_ok(id));
    CHECK(strstr(sent_body, id) != NULL);
    CHECK(strstr(sent_body, "\"v\":\"0.13.0\"") != NULL);
    CHECK_EQ_INT(count(sent_body, "\"type\":"), 2);
    CHECK(strstr(sent_body, "\"internal\"") == NULL);
    /* nothing else goes out while that one is out */
    port_usage_send();
    CHECK_EQ_INT(sends, 1);
    CHECK(port_usage_sending());
    port_usage_poll();
    CHECK(port_usage_sending());
    clock_now = 1250;
    port_usage_race_end(&RACE);   /* one more while it is out: it stays */
    reply = 204;
    port_usage_poll();
    CHECK(!port_usage_sending());
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":"), 1);
    port_usage_session_end();
    CHECK(strstr(file_text("usage_queue.cfg"), "\"type\":\"session_end\",\"ts\":1250,\"seconds\":250,\"races\":2}") != NULL);
    port_usage_session_end();   /* once */
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "session_end"), 1);
    char again[USAGE_ID_LEN + 1];
    restart();
    port_usage_send();
    CHECK(port_usage_id(again));
    CHECK(strcmp(id, again) == 0);
    CHECK_EQ_INT(randoms, 1);
}

static void test_the_answer_says_what_stays(void)
{
    static const int KEEP[] = { 0, 404, 429, 503 }, DROP[] = { 200, 204, 400, 413 };
    for (int i = 0; i < 4; i++) {
        fresh();
        port_usage_set_enabled(1);
        port_usage_start();
        port_usage_session_start(&START);
        port_usage_send();
        reply = KEEP[i];
        port_usage_poll();
        CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":"), 1);
        port_usage_send();
        reply = DROP[i];
        port_usage_poll();
        CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":"), 0);
    }
}

static void test_a_new_id_leaves_nothing_of_the_old(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_send();
    char old[USAGE_ID_LEN + 1], other[USAGE_ID_LEN + 1];
    CHECK(port_usage_id(old));
    port_usage_new_id();
    CHECK(port_usage_enabled());
    CHECK(!port_usage_id(other));
    CHECK(strcmp(file_text("usage_queue.cfg"), "") == 0);   /* what waited is not told under the new one */
    CHECK(!port_usage_sending());
    port_usage_race_end(&RACE);
    reply = 204;   /* the old post's answer comes in */
    port_usage_send();
    CHECK(port_usage_id(other));
    CHECK(strcmp(old, other) != 0);
    CHECK(strstr(sent_body, old) == NULL);
}

static void test_a_session_that_ended_badly(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_where("race", "alpine", "restomod");
    const int written = writes;
    port_usage_where("race", "alpine", "restomod");   /* no change, no write */
    CHECK_EQ_INT(writes, written);
    /* it dies here; the next start, a later version */
    restart();
    port_usage_set_version("0.14.0");
    port_usage_start();
    CHECK(strstr(file_text("usage_queue.cfg"), "\"where\":\"race\",\"version\":\"0.13.0\",\"track\":\"alpine\",\"mode\":\"restomod\"}") != NULL);
    /* this one ends well: no crash next time */
    port_usage_session_end();
    CHECK(!platform_user_file_exists("running.cfg"));
    restart();
    port_usage_start();
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":\"crash\""), 1);
}

/* turning the switch off deletes what was waiting, a crash's event and the session's mark too: nothing of before comes back with a later Yes */
static void test_off_deletes_what_waits(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_where("race", "city", "stock");   /* dies here */
    restart();
    port_usage_start();                          /* the crash queued, this session marked */
    CHECK(strstr(file_text("usage_queue.cfg"), "\"type\":\"crash\"") != NULL);
    CHECK(platform_user_file_exists("running.cfg"));
    port_usage_set_enabled(0);
    CHECK(!platform_user_file_exists("usage_queue.cfg"));
    CHECK(!platform_user_file_exists("running.cfg"));
    CHECK(!platform_user_file_exists("usage.cfg"));
    restart();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_send();
    CHECK_EQ_INT(sends, 0);
    /* a mark left with the switch off (turned off in the file, say) is not told either */
    restart();
    platform_write_user_file("usage.cfg", (const uint8_t *)"share=0\n", 8);
    port_usage_start();
    CHECK(!platform_user_file_exists("running.cfg"));
    CHECK(!platform_user_file_exists("usage_queue.cfg"));
}

/* a post still out, whose answer is no longer wanted (a new ID, off and on again): nothing else starts until it is in, and it takes no line */
static void test_no_second_post_while_one_is_out(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    reply = 0;
    port_usage_send();
    reply = -1;
    port_usage_new_id();
    port_usage_race_end(&RACE);
    port_usage_send();
    CHECK_EQ_INT(sends, 1);
    reply = 204;
    port_usage_poll();
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":"), 1);
    port_usage_send();
    CHECK_EQ_INT(sends, 2);
}

/* what the session counts goes in its end; network tries are at most 10; the settings go once, then only when they change */
static void test_the_session_counts(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_screen(USAGE_SCREEN_CONTROLS);
    port_usage_screen(USAGE_SCREEN_CONTROLS);
    port_usage_replay_seen();
    port_usage_replay_seen();
    port_usage_replay_saved();
    port_usage_update_notice("shown");
    port_usage_update_notice("opened");
    port_usage_update_notice("shown");   /* opened stays */
    for (int i = 0; i < 14; i++) port_usage_net_try("join", "no_answer", "lan");
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":\"net_try\""), 10);
    /* network races of one link are numbered, a new link from 1 */
    UsageRaceEnd net = RACE;
    net.net = "guest";
    port_usage_link_opened();
    port_usage_race_end(&net);
    port_usage_race_end(&net);
    port_usage_race_end(&RACE);   /* not a network one: no number */
    port_usage_link_opened();
    port_usage_race_end(&net);
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"net_seq\":1"), 2);
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"net_seq\":2"), 1);
    port_usage_session_end();
    CHECK(strstr(file_text("usage_queue.cfg"), "\"races\":4,\"screens\":[\"controls\"],\"replays_seen\":2,\"replays_saved\":1,\"update\":\"opened\"}") != NULL);
}

static void test_settings_once_then_when_changed(void)
{
    static const char *const A[] = { "gore" }, *const B[] = { "gore", "weather" };
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_settings("stock", NULL, 0);
    port_usage_settings("stock", NULL, 0);
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":\"settings\""), 1);
    port_usage_send();   /* the ID made here: what was told is remembered still */
    reply = 204;
    port_usage_poll();
    restart();
    port_usage_start();
    port_usage_settings("stock", NULL, 0);
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":\"settings\""), 0);
    port_usage_settings("stock", A, 1);
    port_usage_settings("stock", B, 2);
    port_usage_settings("stock", B, 2);
    port_usage_settings("restomod", B, 2);
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":\"settings\""), 3);
    port_usage_new_id();   /* under a new ID they are told again */
    port_usage_settings("restomod", B, 2);
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\"type\":\"settings\""), 1);
}

/* a new install is one with no settings file; the anonymous counters' file does not count */
static void test_new_install(void)
{
    static const char *const SETTINGS[] = { "port.cfg", "stock.cfg", "restored.cfg", "restomod.cfg", "extras.cfg", "config.dat" };
    fresh();
    CHECK(port_usage_new_install());
    platform_write_user_file("stats.cfg", (const uint8_t *)"first_start=1\n", 14);
    CHECK(port_usage_new_install());
    for (int i = 0; i < 6; i++) {
        fresh();
        platform_write_user_file(SETTINGS[i], (const uint8_t *)"x", 1);
        CHECK(!port_usage_new_install());
    }
}

static void test_our_machines_say_so(void)
{
    fresh();
    platform_write_user_file("internal", (const uint8_t *)"", 0);
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_send();
    CHECK(strstr(sent_body, "\"internal\":1") != NULL);
}

static void test_development_builds_keep_and_send_nothing(void)
{
    static const char *const VERSIONS[] = { "0.13.0-dev", "0.13.0-updatetest", "unknown" };
    for (int i = 0; i < 3; i++) {
        fresh();
        port_usage_set_version(VERSIONS[i]);
        port_usage_set_enabled(1);
        port_usage_start();
        port_usage_session_start(&START);
        port_usage_race_end(&RACE);
        port_usage_send();
        port_usage_session_end();
        CHECK_EQ_INT(sends, 0);
        CHECK(!platform_user_file_exists("usage_queue.cfg"));
        CHECK(!platform_user_file_exists("running.cfg"));
        char id[USAGE_ID_LEN + 1];
        CHECK(!port_usage_id(id));
    }
}

/* a file someone broke: no consent from it, no bad id sent */
static void test_broken_files(void)
{
    fresh();
    platform_write_user_file("usage.cfg", (const uint8_t *)"share=2\nid=zz\n", 14);
    CHECK(!port_usage_enabled());
    platform_write_user_file("usage.cfg", (const uint8_t *)"share=1\nid=../../x\n", 19);
    char id[USAGE_ID_LEN + 1];
    CHECK(port_usage_enabled());
    CHECK(!port_usage_id(id));
}

/* the queue full: what is trimmed while a post is out comes off the count of what was sent, so no line the server never saw goes */
static void test_a_full_queue_loses_only_what_it_trims(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_session_start(&START);
    for (int i = 1; i < USAGE_QUEUE_LINES; i++) port_usage_race_end(&RACE);
    port_usage_send();
    for (int i = 0; i < 3; i++) port_usage_race_end(&RACE);   /* three of the sent lines are trimmed */
    reply = 204;
    port_usage_poll();
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "\n"), USAGE_QUEUE_LINES - (USAGE_BATCH_EVENTS - 3));
}

/* off, or a new ID, in the middle of a session: nothing counted before goes out after */
static void test_what_was_counted_goes_with_the_consent(void)
{
    for (int new_id = 0; new_id < 2; new_id++) {
        fresh();
        port_usage_set_enabled(1);
        port_usage_session_start(&START);
        port_usage_race_end(&RACE);
        port_usage_screen(USAGE_SCREEN_AUDIO);
        port_usage_replay_seen();
        if (new_id) port_usage_new_id();
        else port_usage_set_enabled(0), port_usage_set_enabled(1);
        port_usage_session_end();
        CHECK(strstr(file_text("usage_queue.cfg"), "session_end") == NULL);
        CHECK_EQ_INT((int)usage_counts().screens, 0);
        CHECK_EQ_INT(usage_counts().replays_seen, 0);
    }
    /* a race on a link without consent does not number the next one */
    fresh();
    UsageRaceEnd net = RACE;
    net.net = "host";
    port_usage_race_end(&net);
    port_usage_set_enabled(1);
    port_usage_race_end(&net);
    CHECK(strstr(file_text("usage_queue.cfg"), "\"net_seq\":1") != NULL);
}

/* a queue that is there and cannot be read now is left as it is */
static void test_an_unreadable_queue_is_kept(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_race_end(&RACE);
    port_usage_send();
    unreadable = "usage_queue.cfg";
    port_usage_race_end(&RACE);
    reply = 204;
    port_usage_poll();
    unreadable = NULL;
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "race_end"), 1);
}

/* v1's switch off (a hand-edited file, say): v2 sends nothing, keeps nothing and deletes what waited */
static void test_update_check_off_is_respected(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    platform_write_user_file("restomod.cfg", (const uint8_t *)"update_check=0\n", 15);
    platform_write_user_file("port.cfg", (const uint8_t *)"profile=restomod\n", 17);
    port_settings_forget();
    restart();
    CHECK(!port_usage_enabled());
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_race_end(&RACE);
    port_usage_send();
    port_usage_session_end();
    CHECK_EQ_INT(sends, 0);
    CHECK(!platform_user_file_exists("usage_queue.cfg"));
    CHECK(!platform_user_file_exists("running.cfg"));
    char id[USAGE_ID_LEN + 1];
    CHECK(!port_usage_id(id));
    port_settings_forget();
}

/* the answer is taken during the session: lines the server has are not sent again after a session that ends badly */
static void test_the_answer_is_taken_as_the_game_goes_on(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_send();
    reply = 204;
    port_usage_where("race", "city", "stock");
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "session_start"), 0);
}

/* TNFS_NO_SEND: no ID and no queue; a development dry run still counts */
static void test_no_send_keeps_nothing(void)
{
    CHECK(usage_run_keeps(NULL, NULL));
    CHECK(usage_run_keeps("", NULL));
    CHECK(!usage_run_keeps("1", NULL));
    CHECK(!usage_run_keeps("1", ""));
    CHECK(usage_run_keeps("1", "0.13.0"));
}

/* the consent comes after the menus were reached (Customize Spirited Drive turned Usage data on): the run still has no session, and wants one */
static void test_a_late_consent_wants_the_session(void)
{
    fresh();
    CHECK(!port_usage_session_wanted());          /* no consent: nothing is wanted */
    port_usage_session_start(&START);             /* the menus' start, before the consent: nothing kept */
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "session_start"), 0);
    port_usage_set_enabled(1);
    CHECK(port_usage_session_wanted());
    port_usage_session_start(&START);
    CHECK(!port_usage_session_wanted());          /* started once */
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "session_start"), 1);
    port_usage_race_end(&RACE);
    clock_now = 1250;
    port_usage_session_end();
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "session_end"), 1);
    CHECK(strstr(file_text("usage_queue.cfg"), "\"seconds\":250,\"races\":1}") != NULL);   /* its length counts from the session_start of the late consent */
    port_usage_set_enabled(0);
    CHECK(!port_usage_session_wanted());          /* Off: nothing is wanted */
}

/* one log line per post, its HTTP status and nothing else: no body, no ID */
static int logged(const char *text, void (*act)(void))
{
    port_log_watch(text);
    act();
    return port_log_watch_hit();
}
static void act_status_204(void) { reply = 204; port_usage_poll(); }
static void act_status_503(void) { reply = 503; port_usage_poll(); }
static void act_no_answer(void) { reply = 0; port_usage_poll(); }
static void act_leave(void) { port_usage_leaving(); }
static void act_leave_answered(void) { reply = 204; port_usage_leaving(); }

static void out_with_a_post(void)
{
    fresh();
    port_usage_set_enabled(1);
    port_usage_start();
    port_usage_session_start(&START);
    port_usage_send();   /* the post is out: the fake answers -1 until the test says */
}

static void test_each_post_logs_its_status(void)
{
    out_with_a_post();
    CHECK(logged("usage: sent, status 204", act_status_204));
    out_with_a_post();
    CHECK(logged("usage: sent, status 503", act_status_503));
    out_with_a_post();
    CHECK(logged("usage: sent, no answer", act_no_answer));
    out_with_a_post();
    CHECK(logged("usage: sent, no answer before exit", act_leave));
    CHECK(port_usage_sending());   /* leaving takes nothing off the queue */
    out_with_a_post();
    CHECK(!logged("no answer before exit", act_leave_answered));   /* an answer that has come is a status, not a missing one */
    out_with_a_post();
    port_log_watch("usage: sent, status 204");
    act_leave_answered();
    CHECK(port_log_watch_hit());
}

static void test_the_log_never_has_the_body_or_the_id(void)
{
    out_with_a_post();
    char id[USAGE_ID_LEN + 1];
    CHECK(port_usage_id(id));
    port_log_watch(id);
    act_status_204();
    port_usage_send();
    act_status_503();
    act_leave();
    CHECK(!port_log_watch_hit());                  /* the ID */
    out_with_a_post();
    port_log_watch("\"events\"");
    act_status_204();
    act_leave();
    CHECK(!port_log_watch_hit());                  /* the body */
}

/* Off to Usage data in ONE Done of Customize Spirited Drive: the consent is written first, but a session needs v1's switch too (update_check), which the same Done saves after it;
 * so the session is wanted only once the save is done, and port_usage_done asks for it then (before the save it would start none) */
static int saves, begins, wanted_before_save, wanted_at_begin;
static void save_the_extras(void *ctx)
{
    (void)ctx;
    saves++;
    wanted_before_save = port_usage_session_wanted();   /* what the glue's old order would have asked */
    PortExtras e = port_extras_load();
    e.update_check = 1, e.usage_data = 1;
    port_extras_save(&e);
}
static void begin_the_session(void)
{
    begins++;
    wanted_at_begin = port_usage_session_wanted();
    port_usage_session_start(&START);
}

static void test_off_to_usage_data_in_one_done_starts_the_session_after_the_save(void)
{
    fresh();
    platform_write_user_file("restomod.cfg", (const uint8_t *)"update_check=0\n", 15);   /* Off: both switches off, as the screen opened */
    platform_write_user_file("port.cfg", (const uint8_t *)"profile=restomod\n", 17);
    port_settings_forget();
    saves = begins = wanted_before_save = wanted_at_begin = 0;
    port_usage_done(1, save_the_extras, NULL, begin_the_session);
    CHECK_EQ_INT(saves, 1);
    CHECK_EQ_INT(wanted_before_save, 0);   /* the consent alone does not want a session: update_check is still 0 in the file */
    CHECK_EQ_INT(begins, 1);               /* after the save it does, and the run's session starts */
    CHECK_EQ_INT(wanted_at_begin, 1);
    CHECK_EQ_INT(count(file_text("usage_queue.cfg"), "session_start"), 1);
    port_usage_done(1, save_the_extras, NULL, begin_the_session);   /* a second Done, nothing changed: no second session */
    CHECK_EQ_INT(begins, 1);
}

static void test_off_in_a_done_starts_no_session(void)
{
    fresh();
    port_usage_set_enabled(1);
    begins = 0;
    port_usage_done(0, save_the_extras, NULL, begin_the_session);
    CHECK_EQ_INT(begins, 0);
    CHECK(!port_usage_enabled());
}

int main(void)
{
    test_nothing_without_consent();
    test_consent_is_kept_and_taken_back();
    test_a_session_is_sent_under_one_id();
    test_the_answer_says_what_stays();
    test_a_new_id_leaves_nothing_of_the_old();
    test_a_session_that_ended_badly();
    test_off_deletes_what_waits();
    test_no_second_post_while_one_is_out();
    test_the_session_counts();
    test_settings_once_then_when_changed();
    test_new_install();
    test_a_full_queue_loses_only_what_it_trims();
    test_what_was_counted_goes_with_the_consent();
    test_an_unreadable_queue_is_kept();
    test_our_machines_say_so();
    test_development_builds_keep_and_send_nothing();
    test_broken_files();
    test_update_check_off_is_respected();
    test_the_answer_is_taken_as_the_game_goes_on();
    test_no_send_keeps_nothing();
    test_a_late_consent_wants_the_session();
    test_each_post_logs_its_status();
    test_off_to_usage_data_in_one_done_starts_the_session_after_the_save();
    test_off_in_a_done_starts_no_session();
    test_the_log_never_has_the_body_or_the_id();
    return TEST_REPORT();
}
