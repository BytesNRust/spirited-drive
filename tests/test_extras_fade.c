/* port: Customize Spirited Drive's pages change through black, as the menus do: the page on the display fades out, the next one goes up on the
 * black display and fades in */
#include "extras_rig.h"

/* a sub-screen opened and left: the screen's own way in, then into the sub-screen, back to the hub, and the way out */
static void test_each_page_change_goes_through_black(void)
{
    Rig r;
    const int keys[] = { DOWN, ENTER, ESCAPE, ESCAPE };
    setup(&r);
    run(&r, keys, 4);
    r.fake.events[r.fake.event_count < 16 ? r.fake.event_count : 15] = '\0';
    CHECK_EQ_INT(r.fake.fade_ins, 3);    /* the hub, the sub-screen, the hub again */
    CHECK_EQ_INT(r.fake.fade_outs, 4);   /* each page before the next, and the way out */
    /* the way in; the first key lights a row (F); into the sub-screen, back to the hub, out */
    CHECK(strcmp(r.fake.events, "OFIFOFIOFIO") == 0);
}

/* no clean background: the screen has no palette of its own, so it fades nothing */
static void test_no_background_fades_nothing_between_pages(void)
{
    Rig r;
    const int keys[] = { DOWN, ENTER, ESCAPE, ESCAPE };
    setup(&r);
    r.fake.bgnd_ok = 0;
    run(&r, keys, 4);
    CHECK_EQ_INT(r.fake.fade_ins, 0);
    CHECK_EQ_INT(r.fake.fade_outs, 0);
}

int main(void)
{
    test_each_page_change_goes_through_black();
    test_no_background_fades_nothing_between_pages();
    return TEST_REPORT();
}
