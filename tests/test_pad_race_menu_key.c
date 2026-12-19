/* Pad-only play, slice 1: a pad's Race menu binding presses the Esc key (set-1 0x01) as Pause's presses P (0x19), through the same virtual-key
 * path the race reads its keys by, while its source is down on any pad and never for the other actions.
 *   test_pad_race_menu_key */
#include "game/sys/port_controls.h"
#include "platform/platform.h"

#include "test.h"

enum { SC_ESC = 0x01, SC_P = 0x19, SC_H = 0x23 };

static void test_race_menu_is_escape(void)
{
    platform_joy_virtual_set(0, 0);
    platform_joy_virtual_set(3, 0);
    CHECK(!platform_joy_virtual_down(SC_ESC));
    platform_joy_virtual_set(0, 1u << ACT_RACE_MENU);   /* Start held on the first pad */
    CHECK(platform_joy_virtual_down(SC_ESC));
    CHECK(!platform_joy_virtual_down(SC_P));
    platform_joy_virtual_set(0, 0);
    CHECK(!platform_joy_virtual_down(SC_ESC));         /* let go: the key is up again */
    platform_joy_virtual_set(3, 1u << ACT_RACE_MENU);   /* any pad's */
    CHECK(platform_joy_virtual_down(SC_ESC));
    platform_joy_virtual_set(3, 0);
}

static void test_pause_stays_p_and_does_not_press_escape(void)
{
    platform_joy_virtual_set(0, 1u << ACT_PAUSE);   /* Back held */
    CHECK(platform_joy_virtual_down(SC_P));
    CHECK(!platform_joy_virtual_down(SC_ESC));
    platform_joy_virtual_set(0, 0);
    platform_virtual_key(ACT_HORN, SC_H);
    platform_joy_virtual_set(0, 1u << ACT_HORN);
    CHECK(platform_joy_virtual_down(SC_H));
    CHECK(!platform_joy_virtual_down(SC_ESC));
    platform_joy_virtual_set(0, 0);
}

/* pad-only play, slice 3: each in-race hotkey is a virtual key of its own action, at the key's scancode (F1 0x3b .. F9 0x43, F12 0x58, M 0x32, T 0x14) */
static void test_hotkeys_press_their_keys(void)
{
    static const struct { PortAction act; int scancode; } KEYS[] = {
        { ACT_MIRROR, 0x3b }, { ACT_RADAR, 0x3c }, { ACT_VIEW_DISTANCE, 0x3d }, { ACT_SOUND, 0x3f }, { ACT_MARKERS, 0x40 },
        { ACT_HUD, 0x41 }, { ACT_TOP_ROW, 0x42 }, { ACT_REPLAY, 0x43 }, { ACT_STATS, 0x58 }, { ACT_DASH_MAP, 0x32 }, { ACT_NEXT_CAR, 0x5c }, { ACT_PREV_CAR, 0x5d }, { ACT_TACH, 0x14 } };
    for (size_t i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++) {
        platform_joy_virtual_set(1, 0);
        CHECK(!platform_joy_virtual_down(KEYS[i].scancode));
        platform_joy_virtual_set(1, 1u << KEYS[i].act);
        CHECK(platform_joy_virtual_down(KEYS[i].scancode));
        for (size_t j = 0; j < sizeof KEYS / sizeof KEYS[0]; j++)
            if (j != i) CHECK(!platform_joy_virtual_down(KEYS[j].scancode));   /* only its own key */
        CHECK(!platform_joy_virtual_down(SC_ESC));
    }
    platform_joy_virtual_set(1, 0);
}

int main(void)
{
    test_hotkeys_press_their_keys();
    test_race_menu_is_escape();
    test_pause_stays_p_and_does_not_press_escape();
    return TEST_REPORT();
}
