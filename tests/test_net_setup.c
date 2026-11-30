/* A Restomod link game's SETUP panel from the car card (net_setup.h): when it is offered, when the link takes it away, and that Control
 * Central's car card asks for it only in a link game and for one of the eight. */
#include "game/frontend/central_run.h"
#include "game/frontend/net_setup.h"
#include "game/platform/platform.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

/* central_draw.c reaches variant_rule.c, whose rule reads user/extras.cfg through the platform; the test has no file */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }
bool platform_user_file_exists(const char *name) { (void)name; return false; }
uint8_t *platform_user_read_file_at(const char *rel, size_t *size) { (void)rel, (void)size; return NULL; }
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

static void test_offered(void)
{
    CHECK(net_setup_offered(1, 0, 1, 0));
    CHECK(net_setup_offered(1, 0, 1, 7));
    CHECK(!net_setup_offered(0, 0, 1, 3));    /* no link game: the car's showcase, as ever */
    CHECK(!net_setup_offered(1, 1, 1, 3));    /* watching: no car of one's own */
    CHECK(!net_setup_offered(1, 0, 0, 3));    /* the session is not Restomod: the original's rule */
    CHECK(!net_setup_offered(1, 0, 1, 11));   /* the Warrior has no page */
    CHECK(!net_setup_offered(1, 0, 1, 8));
    CHECK(!net_setup_offered(1, 0, 1, -1));
    CHECK(!net_setup_offered(1, 0, 1, 20));   /* an added car: not in a link game */
}

static void test_taken_away(void)
{
    CHECK(!net_setup_must_close(0, 0, 0));
    CHECK(net_setup_must_close(1, 0, 0));     /* the link is lost */
    CHECK(net_setup_must_close(1, 1, 0));
    CHECK(net_setup_must_close(0, 0, 1));     /* a guest whose host started */
    CHECK(!net_setup_must_close(0, 1, 1));    /* the host starts it itself, from Control Central */
}

static int asked_car, asks, opens, showcases;
static void nothing(void *ctx) { (void)ctx; }
static void no_sound(void *ctx, int32_t sound) { (void)ctx, (void)sound; }
static int32_t not_in(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1) { (void)ctx, (void)x0, (void)x1, (void)y0, (void)y1; return 0; }
static void showcase(void *ctx) { (void)ctx, showcases++; }
static int32_t panel(void *ctx, int car, const uint8_t palette[768])
{
    (void)ctx, (void)palette;
    asked_car = car, asks++;
    return opens;
}

/* the car card pressed with `car` in a link game or not: what the frame's redraw is left at */
static int press(int16_t car, int16_t lost, int answer, int with_op)
{
    static int16_t race_type, player_car, warrior, net_second, net_self;
    ControlCentralState st = { 0 };
    race_type = 1, player_car = car, warrior = 0, net_second = 0, net_self = 0;
    st.race_type = &race_type, st.player_car = &player_car, st.warrior = &warrior, st.net_second = &net_second, st.net_self = &net_self;
    st.lost = lost;
    ControlCentralOps o = { 0 };
    o.pointer_click = nothing, o.sound = no_sound, o.in_rect = not_in, o.showcase = showcase;
    if (with_op) o.net_setup = panel;
    CentralRun r = { 0 };
    r.st = &st, r.ops = &o, r.keys_armed = 1, r.item = CC_CAR;
    opens = answer, asks = 0, showcases = 0, asked_car = -1;
    central_select(&r);
    return (int16_t)r.redraw;
}

static void test_car_card(void)
{
    CHECK_EQ_INT(press(3, 1, 1, 1), 1);   /* the panel opened: the frame is drawn again */
    CHECK_EQ_INT(asks, 1);
    CHECK_EQ_INT(asked_car, 3);
    CHECK_EQ_INT(press(3, 1, 0, 1), 0);   /* refused (not a Restomod session): as the original */
    CHECK_EQ_INT(asks, 1);
    CHECK_EQ_INT(press(11, 1, 1, 1), 0);
    CHECK_EQ_INT(asks, 0);
    CHECK_EQ_INT(press(3, 1, 1, 0), 0);   /* no op: the exe's screen */
    CHECK_EQ_INT(showcases, 0);
}

int main(void)
{
    test_offered();
    test_taken_away();
    test_car_card();
    return TEST_REPORT();
}
