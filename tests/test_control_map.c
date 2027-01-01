/* control_map: the virtual joystick from the bindings. With the defaults a gamepad gives what platform_joy_sdl3.c's
 * pad_read gave; a wheel's pedal that rests at an end is released at rest; a source the device lacks is ignored. */
#include "control_map_test.h"

/* port_controls.c, which the defaults come from, reaches the platform's files; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { free(data); }

int main(void)
{
    test_the_minimum_force_lifts_the_weak_levels();
    test_strong_forces_hide_each_other();
    test_force_strength_scales_the_games_level();
    test_source_names();
    test_binding_text_joins_the_sources();
    test_detect_a_wheel_pedal_resting_at_an_end();
    test_detect_a_gamepad_trigger_and_steering();
    test_detect_ignores_drift_and_needs_a_press();
    test_detect_a_hat_and_the_most_moved_axis();
    test_assign_takes_the_source_from_the_other_action();
    test_a_menu_button_may_be_a_race_button_too();
    test_a_menu_button_of_its_own_wins_over_the_other_default();
    test_assign_slots_compact_and_keep_two();
    test_assign_hats_differ_by_direction();
    test_swap_gives_the_taker_what_the_action_gave_up();
    test_invert_two_sources_and_thresholds();
    test_a_wheel_with_a_file_keeps_the_second_axis();
    test_a_wheels_menu_vertical_is_its_hat();
    test_a_pedal_axis_is_not_the_menus_vertical();
    test_defaults_are_the_pad_as_it_was();
    test_defaults_buttons();
    test_a_wheel_pedal_resting_at_an_end();
    test_a_pedal_axis_not_yet_reported_is_released();
    test_a_wheel_leaves_its_fine_steering();
    test_a_wheel_in_the_menus();
    test_half_axes_steer_in_proportion();
    test_the_default_stick_is_two_halves();
    test_a_pushed_half_binds_the_other_side();
    test_sources_the_device_lacks_are_ignored();
    test_dead_zone_and_sensitivity_stay_in_range();
    test_low_sensitivity_keeps_full_lock();
    test_the_end_stop_is_the_full_steer();
    test_the_rotation_is_the_software_end_stop_of_a_wheel();
    test_the_rotation_reaches_a_wheel_with_bindings_too();
    test_a_wheels_own_turn_is_used_as_it_reports();
    test_a_pad_and_a_stick_at_the_default_rotation_steer_as_before();
    test_the_rotation_below_360_reaches_a_stick_too();
    test_the_device_type_overrides_sdls();
    test_known_wheels_by_id();
    test_which_wheels_sdl_sets_the_range_of();
    test_the_end_stop_reaches_a_wheel_without_a_file();
    test_the_named_curves_steer_through_their_linearity();
    test_auto_is_linear_for_a_wheel_and_original_for_a_pad();
    test_a_chosen_curve_is_kept_on_either_device();
    test_speed_sensitivity_eases_any_device_and_curve();
    test_a_wheel_pedal_dead_zone_end_stop_and_linearity();
    test_a_pedals_tuning_applies_under_any_curve();
    test_a_bound_pedal_axis_is_shaped_too();
    test_a_pads_trigger_is_shaped_too();
    test_invert_leaves_a_bound_pedal_alone();
    test_the_default_pedal_tuning_changes_nothing();
    test_virtual_keys();
    test_hotkeys_have_no_default_button();
    test_race_menu_and_pause_defaults();
    test_nitro_is_a_virtual_key();
    test_look_back_is_a_virtual_key();
    test_a_wheel_without_a_file_passes_through();
    test_a_wheel_with_a_file_keeps_its_other_buttons();
    test_a_wheels_forces_are_mirrored_by_default();
    control_map_steering_tally(&test_checks, &test_failures);
    control_map_bindings_tally(&test_checks, &test_failures);
    return TEST_REPORT();
}
