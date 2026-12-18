/* Restomod '26's F7: the HUD cycle (hud_cycle.c, and hud_keys.c's F7 and M). Stock '96 and Restored '96 keep the exe's F7. */
#include "tests/test.h"

#include "game/race/hud_cycle.h"
#include "game/race/hud_keys.h"

#include <string.h>

static int labels_calls, parts_redraws;
static void labels(void *c) { (void)c, labels_calls++; }
static void parts_redraw(void *c) { (void)c, parts_redraws++; }
static void take(void *c, int32_t k) { (void)c, (void)k; }

typedef struct {
    HudState hud;
    HudKeysState st;
    RaceState race;
    uint8_t keys[0x100];
} World;

static World *world(int use_parts)
{
    static World w;
    memset(&w, 0, sizeof w);
    w.st.armed = 1, w.st.use_parts = use_parts;
    w.hud.lights_until = 1000;   /* no start lights' labels */
    w.race.tick = 0;
    return &w;
}

/* one press and release of `code` (M is parts_key 0x32) */
static void press(World *w, int code, int restomod, int map_start)
{
    const HudKeysOps ops = { NULL, labels, parts_redraw, take };
    HudKeysInputs in = { w->keys, 0x32, 0, { 0, 0 }, 0, 0, restomod, map_start };
    memset(w->keys, 0, sizeof w->keys);
    w->keys[code] = 1;
    hud_keys(&ops, &w->hud, &w->st, &w->race, &in);
    memset(w->keys, 0, sizeof w->keys);
    hud_keys(&ops, &w->hud, &w->st, &w->race, &in);   /* let go: armed again */
}

/* #417: the "Rev counter" row hides the rev counter alone; the police radar goes only with F7's steps */
static void test_tach_setting_keeps_the_radar(void)
{
    CHECK(hud_tach_hidden(1, 0, 0));
    CHECK(hud_tach_hidden(0, 2, 0));
    CHECK(!hud_tach_hidden(0, 1, 0));
    CHECK(!hud_cycle_tach_off(0));   /* what the radar follows: the setting is no part of it */
}

/* T flips the rev counter: hidden when it was shown, shown when the setting or F7's step hid it; the radar stays with the step */
static void test_tach_key(void)
{
    CHECK(hud_tach_hidden(0, 0, 1));    /* shown, flipped: hidden */
    CHECK(!hud_tach_hidden(1, 0, 1));   /* hidden by the Rev counter row, flipped: shown */
    CHECK(!hud_tach_hidden(0, 2, 1));   /* hidden by F7's step, flipped: shown */
    CHECK(!hud_cycle_tach_off(0));      /* the radar is not the flip's */
    World *w = world(1);
    press(w, HUD_KEY_TACH, 1, 1);
    CHECK_EQ_INT(w->st.tach_flip, 1);
    CHECK_EQ_INT(w->st.use_parts, 1);   /* the map is not touched */
    CHECK_EQ_INT(w->st.cycle, 0);
    press(w, HUD_KEY_TACH, 1, 1);
    CHECK_EQ_INT(w->st.tach_flip, 0);
    w = world(1);
    w->st.armed = 0;                    /* a key still held from before acts only once let go */
    w->keys[HUD_KEY_TACH] = 1;
    const HudKeysOps ops = { NULL, labels, parts_redraw, take };
    const HudKeysInputs in = { w->keys, 0x32, 0, { 0, 0 }, 0, 0, 1, 1 };
    hud_keys(&ops, &w->hud, &w->st, &w->race, &in);
    CHECK_EQ_INT(w->st.tach_flip, 0);
    w = world(1);                       /* Stock and Restored: T is no HUD key */
    press(w, HUD_KEY_TACH, 0, 1);
    CHECK_EQ_INT(w->st.tach_flip, 0);
}

int main(void)
{
    test_tach_setting_keeps_the_radar();
    test_tach_key();
    /* the steps */
    CHECK_EQ_INT(hud_cycle_next(0), 1);
    CHECK_EQ_INT(hud_cycle_next(1), 2);
    CHECK_EQ_INT(hud_cycle_next(2), 3);
    CHECK_EQ_INT(hud_cycle_next(3), 0);
    CHECK_EQ_INT(hud_cycle_next(-1), 1);
    CHECK_EQ_INT(hud_cycle_next(9), 1);
    const int map[4] = { 0, 1, 1, 1 }, tach[4] = { 0, 0, 1, 1 }, top[4] = { 0, 0, 0, 1 };
    for (int s = 0; s < 4; s++) {
        CHECK_EQ_INT(hud_cycle_map_off(s), map[s]);
        CHECK_EQ_INT(hud_cycle_tach_off(s), tach[s]);
        CHECK_EQ_INT(hud_cycle_top_off(s), top[s]);
        CHECK_EQ_INT(hud_cycle_m_acts(s), s != 3);
    }

    /* Restomod: four presses go round; the map follows (use_parts), the exe's redraw flip is not made */
    World *w = world(1);
    for (int i = 1; i <= 4; i++) {
        press(w, HUD_KEY_REDRAW, 1, 1);
        CHECK_EQ_INT(w->st.cycle, i % 4);
        CHECK_EQ_INT(w->st.use_parts, i % 4 == 0);
        CHECK_EQ_INT(w->hud.redraw, 0);
    }

    /* M in step 1 shows the map again on its own and F7 goes on from step 1; M in step 3 does nothing */
    w = world(1);
    press(w, HUD_KEY_REDRAW, 1, 1);
    CHECK_EQ_INT(w->st.use_parts, 0);
    press(w, 0x32, 1, 1);
    CHECK_EQ_INT(w->st.use_parts, 1);
    press(w, HUD_KEY_REDRAW, 1, 1);
    CHECK_EQ_INT(w->st.cycle, 2);
    CHECK_EQ_INT(w->st.use_parts, 0);   /* the map is hidden by the step again */
    press(w, HUD_KEY_REDRAW, 1, 1);
    CHECK_EQ_INT(w->st.cycle, 3);
    press(w, 0x32, 1, 1);
    CHECK_EQ_INT(w->st.use_parts, 0);   /* a clean screen stays clean */
    CHECK_EQ_INT(w->st.armed, 1);
    press(w, HUD_KEY_REDRAW, 1, 1);
    CHECK_EQ_INT(w->st.cycle, 0);
    CHECK_EQ_INT(w->st.use_parts, 1);   /* step 0: the map as the race starts it */

    /* a race that starts with the map off (Gear lever, Hidden): step 0 keeps it off */
    w = world(0);
    press(w, HUD_KEY_REDRAW, 1, 0);
    press(w, HUD_KEY_REDRAW, 1, 0);
    press(w, HUD_KEY_REDRAW, 1, 0);
    press(w, HUD_KEY_REDRAW, 1, 0);
    CHECK_EQ_INT(w->st.cycle, 0);
    CHECK_EQ_INT(w->st.use_parts, 0);

    /* Stock and Restored: F7 is the exe's, the redraw flip, and M is the map's whatever the step */
    w = world(1);
    press(w, HUD_KEY_REDRAW, 0, 1);
    CHECK_EQ_INT(w->hud.redraw, 1);
    CHECK_EQ_INT(w->st.cycle, 0);
    CHECK_EQ_INT(w->st.use_parts, 1);
    press(w, HUD_KEY_REDRAW, 0, 1);
    CHECK_EQ_INT(w->hud.redraw, 0);
    w->st.cycle = 3;
    press(w, 0x32, 0, 1);
    CHECK_EQ_INT(w->st.use_parts, 0);
    return TEST_REPORT();
}
