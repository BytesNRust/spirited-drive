/* The EXTRAS screen (extras_menu.c): two pages of switches driven from config.cfg and to it on Done. The plan's steps
 * are exercised with fake ops and a key script, the same shape as test_graphics_plus.c. */
#include "extras_rig.h"
#include "game/race/car_registry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The CD's files are not read by this test (the tables start as the built-in defaults). */
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

#include "extras_menu_screens.h"
#include "extras_menu_rows.h"
#include "extras_menu_hub.h"

int main(void)
{
    test_an_edition_holds_its_unlock_rows();
    test_check_for_updates_switch();
    test_no_variant_rows();
    test_the_radar_row_name();
    test_the_mode_holds_its_rows();
    test_restore_takes_two_returns();
    test_miscellaneous_screen();
    test_extras_has_open_log_folder_row();
    test_the_log_folder_row_without_the_op();
    test_extras_has_a_star_us_row();
    test_escape_restores_input();
    test_a_hub_row_opens_its_screen();
    test_warrior_row_is_fixed_by_the_level();
    test_warrior_row_toggles_at_level_zero();
    test_page_two_switches_saved();
    test_start_screen_values();
    test_the_graphics_settings_are_gone();
    test_every_screen_shows_its_rows();
    test_the_hub_lists_screens_and_actions();
    test_second_livery_row_is_saved_on_done();
    test_race_switch_rows_save_with_done();
    test_lunar_row_is_saved_on_done();
    test_lunar_row_waits_for_level_two();
    test_gravity_steps_through_three_values();
    test_follow_camera_row_toggles_and_saves();
    test_follow_camera_row_escape_restores();
    test_ghost_row_toggles_saves_and_is_held();
    test_card_badges_row_toggles_saves_and_escapes();
    test_on_screen_keyboard_row_toggles_saves_and_escapes();
    test_difficulty_row_cycles_saves_and_escapes();
    test_radar_beep_row();
    test_traffic_and_police_rows();
    test_police_car_row();
    test_single_race_traffic_row();
    test_police_car_row_without_police_cars();
    test_right_panel_and_rev_counter_rows();
    test_mirrors_row_offers_inside_and_hidden();
    test_mirrors_row_steps_through_its_four_values_with_the_switch();
    test_body_shine_row_cycles_and_saves();
    test_vhs_replay_row_cycles_and_saves();
    test_vhs_display_row_cycles_and_saves();
    test_particle_effects_row_toggles_and_saves();
    test_speed_units_row_reads_mph_in_english();
    test_speed_units_toggle_saves_kmh();
    test_intro_video_reads_the_other_way();
    test_unlock_steps_through_three_values();
    test_up_from_cancel_reaches_the_last_switch();
    test_right_from_done_reaches_cancel();
    test_page_down_turns_no_page();
    test_escape_on_page_one_restores();
    test_done_writes_extras_cfg();
    test_a_hosts_game_holds_its_rows();
    test_the_hub_rows_have_summaries();
    test_stock_marks_its_held_screens_restomod_only();
    test_a_wholly_held_screen_is_held_on_the_hub();
    test_the_right_button_goes_back();
    test_a_sub_screens_done_saves();
    return TEST_REPORT();
}
