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

int main(void)
{
    test_race_menu_is_escape();
    test_pause_stays_p_and_does_not_press_escape();
    return TEST_REPORT();
}
