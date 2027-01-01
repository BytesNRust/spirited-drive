/* What the files of test_control_map share. */
#ifndef TNFS_TESTS_CONTROL_MAP_TEST_H
#define TNFS_TESTS_CONTROL_MAP_TEST_H

#include "game/sys/control_map.h"
#include "test.h"

#include "game/platform/platform.h"
#include "game/sys/steer_curve.h"

#include <stdlib.h>
#include <string.h>

/* SDL_Gamepad's numbers */
enum { SOUTH = 0, EAST = 1, WEST = 2, NORTH = 3, BACK = 4, START = 6, LEFT_STICK = 7, RIGHT_STICK = 8, LEFT_SHOULDER = 9,
       RIGHT_SHOULDER = 10, DPAD_UP = 11, DPAD_DOWN = 12, DPAD_LEFT = 13, DPAD_RIGHT = 14, PAD_BUTTON_COUNT = 26 };
enum { LEFTX = 0, LEFTY = 1, RIGHTX = 2, RIGHTY = 3, LEFT_TRIGGER = 4, RIGHT_TRIGGER = 5, PAD_AXIS_COUNT = 6 };
enum { TOP = 0xffff, MIDDLE = 0x8000 };

static inline RawPad pad(void)
{
    RawPad r;
    memset(&r, 0, sizeof r);
    r.gamepad = 1, r.buttons = PAD_BUTTON_COUNT, r.axes = PAD_AXIS_COUNT;
    return r;
}

static inline RawPad wheel(int buttons, int axes)
{
    RawPad r;
    memset(&r, 0, sizeof r);
    r.buttons = buttons, r.axes = axes;
    return r;
}

/* the tests main() runs, by file */
void test_defaults_are_the_pad_as_it_was(void);
void test_defaults_buttons(void);
void test_a_wheel_pedal_resting_at_an_end(void);
void test_a_pedal_axis_not_yet_reported_is_released(void);
void test_a_wheel_in_the_menus(void);
void test_half_axes_steer_in_proportion(void);
void test_a_pushed_half_binds_the_other_side(void);
void test_the_default_stick_is_two_halves(void);
void test_sources_the_device_lacks_are_ignored(void);
void test_dead_zone_and_sensitivity_stay_in_range(void);
void test_low_sensitivity_keeps_full_lock(void);
void test_the_end_stop_is_the_full_steer(void);
void test_a_wheel_leaves_its_fine_steering(void);
void test_the_rotation_is_the_software_end_stop_of_a_wheel(void);
void test_the_rotation_reaches_a_wheel_with_bindings_too(void);
void test_a_wheels_own_turn_is_used_as_it_reports(void);
void test_a_pad_and_a_stick_at_the_default_rotation_steer_as_before(void);
void test_the_rotation_below_360_reaches_a_stick_too(void);
void test_the_device_type_overrides_sdls(void);
void test_which_wheels_sdl_sets_the_range_of(void);
void test_the_end_stop_reaches_a_wheel_without_a_file(void);
void test_the_named_curves_steer_through_their_linearity(void);
void test_auto_is_linear_for_a_wheel_and_original_for_a_pad(void);
void test_a_chosen_curve_is_kept_on_either_device(void);
void test_speed_sensitivity_eases_any_device_and_curve(void);
void test_race_menu_and_pause_defaults(void);
void test_hotkeys_have_no_default_button(void);
void test_virtual_keys(void);
void test_nitro_is_a_virtual_key(void);
void test_look_back_is_a_virtual_key(void);
void test_a_wheel_without_a_file_passes_through(void);
void test_a_wheel_with_a_file_keeps_its_other_buttons(void);
void test_invert_two_sources_and_thresholds(void);
void test_a_wheel_with_a_file_keeps_the_second_axis(void);
void test_a_wheels_menu_vertical_is_its_hat(void);
void test_a_pedal_axis_is_not_the_menus_vertical(void);
void test_detect_a_wheel_pedal_resting_at_an_end(void);
void test_detect_a_gamepad_trigger_and_steering(void);
void test_detect_ignores_drift_and_needs_a_press(void);
void test_detect_a_hat_and_the_most_moved_axis(void);
void test_swap_gives_the_taker_what_the_action_gave_up(void);
void test_assign_takes_the_source_from_the_other_action(void);
void test_a_menu_button_may_be_a_race_button_too(void);
void test_a_menu_button_of_its_own_wins_over_the_other_default(void);
void test_assign_slots_compact_and_keep_two(void);
void test_assign_hats_differ_by_direction(void);
void test_source_names(void);
void test_binding_text_joins_the_sources(void);
void test_the_minimum_force_lifts_the_weak_levels(void);
void test_strong_forces_hide_each_other(void);
void test_force_strength_scales_the_games_level(void);
void test_a_wheel_pedal_dead_zone_end_stop_and_linearity(void);
void test_a_pedals_tuning_applies_under_any_curve(void);
void test_a_bound_pedal_axis_is_shaped_too(void);
void test_invert_leaves_a_bound_pedal_alone(void);
void test_a_pads_trigger_is_shaped_too(void);
void test_the_default_pedal_tuning_changes_nothing(void);
void test_a_wheels_forces_are_mirrored_by_default(void);
void test_known_wheels_by_id(void);

/* each file counts its own checks: it adds them to the run's */
void control_map_steering_tally(int *checks, int *failures);
void control_map_bindings_tally(int *checks, int *failures);

#endif
