/* Control Central in a link game: Escape and Cancel ask before leaving ("Exit game ?", the right button's own question); a
 * tournament keeps its own question; solo, they leave at once, as before. */
#include "game/frontend/central_run.h"
#include "test.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* the library's settings read files through the platform; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }
bool platform_user_file_exists(const char *name) { (void)name; return false; }
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path, (void)size; return NULL; }

uint8_t *platform_user_read_file_at(const char *rel, size_t *size) { (void)rel, (void)size; return NULL; }

enum { ESCAPE = 0x1b };

typedef struct {
    int asked;
    char text[32];
    int32_t answer;
} Box;

static int32_t yes_no(void *ctx, const char *text)
{
    Box *const b = ctx;
    b->asked++;
    snprintf(b->text, sizeof b->text, "%s", text);
    return b->answer;
}
static void sound(void *ctx, int32_t s) { (void)ctx, (void)s; }
static void nothing(void *ctx) { (void)ctx; }
static void selects(void *ctx, int32_t picture) { (void)ctx, (void)picture; }
static void deadline(void *ctx, int32_t time) { (void)ctx, (void)time; }
static int32_t ticks(void *ctx) { return (void)ctx, 0; }

typedef struct {
    int16_t tournament, link_lost, net_self, net_second, net_player, opponent;
    int16_t other_car[8];
    int32_t screen;
} Words;

typedef struct {
    int lost, tournament, link_lost, german, answer;
} Case;

typedef struct {
    int left, asked, link_lost;
    char text[32];
} Outcome;

/* Escape (or, with `cancel`, Enter on the Cancel button) in a Control Central as `c` says */
static Outcome leave(Case c, int cancel)
{
    Box box = { 0, "", c.answer };
    Words w = { .tournament = (int16_t)c.tournament, .link_lost = (int16_t)c.link_lost };
    ControlCentralState st;
    memset(&st, 0, sizeof st);
    st.lost = (int16_t)c.lost, st.german = (int16_t)c.german;
    st.tournament = &w.tournament, st.link_lost = &w.link_lost, st.net_self = &w.net_self, st.net_second = &w.net_second;
    st.net_player = &w.net_player, st.opponent = &w.opponent, st.other_car = w.other_car, st.screen = &w.screen;
    ControlCentralOps o = { .yes_no = yes_no, .sound = sound, .drain = nothing, .pointer_click = nothing, .select = selects,
                            .deadline_set = deadline, .ticks = ticks, .ctx = &box };
    CentralRun r;
    memset(&r, 0, sizeof r);
    r.st = &st, r.ops = &o, r.keys_armed = 1, r.result = 7;
    if (cancel) {
        r.item = CC_CANCEL;
        CHECK_EQ_INT(central_select(&r), 0);
    } else {
        central_keys(&r, ESCAPE);
    }
    Outcome out = { r.done != 0, box.asked, w.link_lost, "" };
    snprintf(out.text, sizeof out.text, "%s", box.text);
    if (out.left) CHECK_EQ_INT(r.result, 0);
    return out;
}

static void test_link_game_asks(int cancel)
{
    const Outcome no = leave((Case){ .lost = 1, .answer = 0 }, cancel);
    CHECK_EQ_INT(no.asked, 1);
    CHECK(strcmp(no.text, "Exit game ?") == 0);
    CHECK_EQ_INT(no.left, 0);
    CHECK_EQ_INT(no.link_lost, 0);   /* still in the game */
    const Outcome yes = leave((Case){ .lost = 1, .answer = 1 }, cancel);
    CHECK_EQ_INT(yes.asked, 1);
    CHECK_EQ_INT(yes.left, 1);
    CHECK_EQ_INT(yes.link_lost, 1);
    const Outcome german = leave((Case){ .lost = 1, .german = 1, .answer = 0 }, cancel);
    CHECK(strcmp(german.text, "Spiel verlassen ?") == 0);
}

/* a link tournament asks its own question, once */
static void test_tournament_keeps_its_question(int cancel)
{
    for (int lost = 0; lost < 2; lost++) {
        const Outcome no = leave((Case){ .lost = lost, .tournament = 1, .answer = 0 }, cancel);
        CHECK_EQ_INT(no.asked, 1);
        CHECK(strcmp(no.text, "Quit tournament ?") == 0);
        CHECK_EQ_INT(no.left, 0);
        const Outcome yes = leave((Case){ .lost = lost, .tournament = 1, .answer = 1 }, cancel);
        CHECK_EQ_INT(yes.asked, 1);
        CHECK_EQ_INT(yes.left, 1);
    }
}

static void test_solo_leaves_at_once(int cancel)
{
    const Outcome out = leave((Case){ 0 }, cancel);
    CHECK_EQ_INT(out.asked, 0);
    CHECK_EQ_INT(out.left, 1);
    CHECK_EQ_INT(out.link_lost, 0);
}

/* a connection already gone leaves nothing to ask about */
static void test_a_lost_link_is_not_asked_about(int cancel)
{
    const Outcome out = leave((Case){ .lost = 1, .link_lost = 1 }, cancel);
    CHECK_EQ_INT(out.asked, 0);
    CHECK_EQ_INT(out.left, 1);
}

int main(void)
{
    for (int cancel = 0; cancel < 2; cancel++) {
        test_link_game_asks(cancel);
        test_tournament_keeps_its_question(cancel);
        test_solo_leaves_at_once(cancel);
        test_a_lost_link_is_not_asked_about(cancel);
    }
    return TEST_REPORT();
}
