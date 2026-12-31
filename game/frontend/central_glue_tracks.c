/* Control Central's track screen and Best Times (central_glue.c has the rest; central_glue_private.h is what they share).
 * Split out of central_glue.c; no behaviour change. */
#include "game/sys/usage_counts.h"
#include "game/frontend/central_glue_private.h"
#include "game/frontend/card_marks.h"
#include "game/frontend/car_pick.h"
#include "game/frontend/track_pick.h"
#include "formats/stock_content.h"
#include "game/frontend/link_mode_glue.h"
#include "game/race/lobby_rules.h"
#include "game/race/weather.h"
#include "game/frontend/lunar_art.h"
#include "game/frontend/added_best_art.h"
#include "game/sys/car_pieces.h"
#include "game/sys/edition_file.h"
#include "game/sys/car_looks.h"
#include "game/sys/text.h"
#include "game/sys/track_pieces.h"
#include "game/sys/track_registry.h"
#include "game/frontend/edition_rules.h"
#include "game/frontend/net_return.h"
#include "game/frontend/unlock_level.h"
#include "game/frontend/variant_rule.h"
#include "game/frontend/tournament_variants.h"

/* 004687d0 on config.dat's image (00524df9..), the globals written to it first and read back after */
/* port (dep59 step 5, T7e2): the added track Best Times is on (BestTimesInputs.added), 0 none; cg_best_times_added sets it */
static int best_added;
/* port (dep56): the track screen's way round while it is open (its Inverse or Reverse row), so Best Times opened from it reads the
 * layout the screen shows; NULL when the screen is closed or offers none. The pick itself is stored as the screen closes. */
static const int *track_screen_reverse;
/* port (dep59 Lunar L5): the track screen's Lunar pick while it is open, so Best Times opened from it shows the entry it shows */
static int *track_screen_lunar;
static int32_t plus_text_width(void *ctx, const char *text);
void cg_track_select(void *ctx)
{
    (void)ctx;
    if (track_registry_is_added(cg_g.track)) {   /* port (dep59 step 5): this screen's tables are the original's nine; an added track's page is T7d's */
        port_log("track screen: track %d is an added track: its page is not made yet\n", cg_g.track);
        return;
    }
    ConfigDat *const config = config_current();
    const RaceSettings before = cg_settings_of();
    port_log("mark:screen=track_select\n");   /* port: the headless walk (tools/menu_walk.sh) waits for it */
    config_dat_set_race(config, &before);
    cg_tournament_variants_apply();   /* port (dep56): a tournament's variants on its switches */
    const int tournament = variant_switches_on() && cg_g.race_type == RACE_TOURNAMENT;
    const int32_t screen = ea_screen();
    const TrackSelectInputs in = { "", resource_kmh(), cg_g.variant_m, cg_g.variant_r, cg_g.lost_vegas, screen,
                                   ea_picture_shape(screen), &cg_edition };   /* port (dep59 step 4): its tracks the arrows walk */
    /* port: the weather row, and with the light effects the time-of-day item on its light_time; both written to port.cfg
     * when the screen leaves them changed (the race reads them there, as it does today) */
    int weather = port_weather(), light_time = port_light_time();
    int reverse = reverse_track_picked();   /* port: the mode's file's reverse offers the row; Restomod keeps the pick as its choice (dep65) */
    int laps = port_settings_load().laps;   /* port (dep55): Restomod's custom laps on the laps row, written back to port.cfg */
    const int was_laps = laps;
    const PortExtras extras = port_extras_load();
    const int reverse_offered = cg_reverse_offered();
    const PortSettings choice = port_settings_load();   /* port (dep65): the switches' choice, kept through Lost Vegas */
    TrackSelectPlus plus = { cg_g.unlock_m, cg_g.unlock_r, &cg_g.variant_m, &cg_g.variant_r,
                             extras.variant_time,   /* port: variants as entries */
                             port_settings_profile() == PROFILE_RESTOMOD, &weather, port_light_effects() || cg_cup_lit() ? &light_time : NULL, reverse_offered ? &reverse : NULL,
                             port_records_unified() ? &laps : NULL, variant_switches_on(), cg_cup() || (tournament && tournament_variants_locked(cg_g.races)),
                             choice.variant_mirror, choice.variant_rally, NULL, cg_lunar_list_of(), cg_cup_screen(),
                             port_weather_held() && !cg_cup_lit() };
    int lunar = track_pick_lunar();   /* port (dep59 Lunar L5): the screen's entry, Lunar among them */
    plus.lunar = plus.lunar_list != TRACK_LIST_LUNAR_NEVER ? &lunar : NULL;
    const int was_weather = weather, was_light_time = light_time;
    TrackSelectState st = { config->image + (0x524df9 - 0x524df0), cg_time_of_day, cg_g.inverse, cg_screen_palette, &plus };
    int x, y;
    pointer_position(&x, &y);
    DialogPointer p = { pointer_active(), 0, x, y, x, y };
    const TrackSelectOps ops = {
        cg_flush, move_to, cg_lunar_or_bank, no_inverse, music_feed, shape, set_palette, nothing, styles, cg_poll_pointer, hide,
        in_rect, select_picture, select_default, blit, blit_masked, blit_word, style, shadowed, nothing, nothing, flip,
        show_dialog, cg_mark_at, buttons, track_music, fade_in, track_play, deadline_set, sound, ticks, activate_dialog,
        cg_key, click, track_stop, track_free, fade_out, free_bank, free_handle_inverse, cg_best_times, cg_image_car_flags,
        off_dialog, music,
        cg_deadline_passed, music_fade_out, music_end, &p };
    track_screen_reverse = reverse_offered ? &reverse : NULL;
    track_screen_lunar = &lunar;
    track_select_screen(&in, &st, &p, &ops);
    track_screen_reverse = NULL, track_screen_lunar = NULL;
    if (reverse_offered) reverse_track_pick(reverse);
    if (!plus.cup && (weather != was_weather || light_time != was_light_time || laps != was_laps)) {   /* a tournament's are its own, never the player's settings */
        PortSettings saved = port_settings_load();
        if (weather != was_weather) saved.weather = weather;
        if (light_time != was_light_time) saved.light_time = light_time;
        if (laps != was_laps) saved.laps = laps;
        if (!port_settings_save(&saved)) port_log("track select: port.cfg could not be saved\n");
    }
    RaceSettings after = before;
    if (config_dat_get_race(config, &after)) {
        after.variant_m = cg_g.variant_m, after.variant_r = cg_g.variant_r;   /* port: as the screen left them (get_race zeroes them) */
        cg_settings_put(&after);
    }
    if (plus.cup) cg_cup_choose(weather, plus.light_time);
    track_pick_lunar_put(lunar);
    cg_lunar_settle();
    cg_variant_choice_keep(plus.kept_m, plus.kept_r, reverse_offered ? &reverse : NULL);   /* port (dep65): Restomod keeps them */
    const int added_next = track_select_handoff();   /* port (2026-11-18): Next / Previous went on to an added track: its page opens */
    if (added_next >= 0) {
        RaceSettings s = cg_settings_of();
        s.track = added_next, s.variant_m = 0, s.variant_r = 0;
        cg_settings_put(&s);
        track_pick_lunar_put(0);
        cg_variant_choice_apply();
        cg_lunar_settle();
    }
    if (tournament && !cg_cup() && !tournament_variants_locked(cg_g.races))   /* port (dep56): before its first race, the switches are its variants */
        tournament_variants_set(tournament_variants_follow(tournament_variants_get(), cg_g.track, cg_g.variant_m,
                                                           reverse_offered ? reverse : tournament_variants_get().inverse, cg_g.variant_r));
    cg_tournament_variants_apply();
}

void cg_fit(void *ctx, const char *text, int32_t x, int32_t y, int32_t width)
{
    (void)ctx;
    static const TextFitOps ops = { fit_width, fit_ramp, fit_draw, NULL };
    text_fit_shadowed(text, x, y, width, &ops);
}
void cg_band_text(void *ctx, const char *text, int32_t x, int32_t y_mid, int32_t room)
{
    (void)ctx;
    static const int SCALES[][2] = { { 1, 1 }, { 7, 8 }, { 3, 4 }, { 2, 3 }, { 1, 2 } };
    enum { SCALE_COUNT = (int)(sizeof SCALES / sizeof SCALES[0]) };
    int k = 0;
    while (k < SCALE_COUNT - 1 && text_width_scaled(text, SCALES[k][0], SCALES[k][1]) > room) k++;
    const int height = text_line_height() * SCALES[k][0] / SCALES[k][1];
    text_draw_smooth(text, x, y_mid - height / 2, SCALES[k][0], SCALES[k][1]);
}
void cg_average_text(void *ctx, char *out, int32_t time, int32_t distance)
{
    (void)ctx;
    stat_average_speed_text(out, resource_kmh(), time, distance);
}

/* port (dep55): the letters' rows, for the records' conditions block */
static void letters_ink(void *ctx, const char *text, int32_t num, int32_t den, int32_t *top, int32_t *bottom)
{
    (void)ctx;
    int t, b;
    text_ink_scaled(text, num, den, &t, &b);
    *top = t, *bottom = b;
}

/* 004676d8 from the track screen on config.dat's image and its records; ctx is the track screen's pointer */
int32_t cg_best_times(void *ctx)
{
    uint8_t *const image = config_current()->image;
    const int32_t screen = ea_screen();
    port_log("mark:screen=best_times\n");   /* port: the headless walk (tools/menu_walk.sh) waits for it */
    if (track_screen_reverse != NULL) reverse_track_pick(*track_screen_reverse);   /* port (dep56): the screen's layout as it shows it */
    TrackList l;
    int lunar_own = track_pick_lunar();   /* port (dep59 Lunar L5): the entry's pick, the track screen's while it is open */
    int *const lunar = track_screen_lunar != NULL ? track_screen_lunar : &lunar_own;
    const BestTimesInputs in = { "", resource_german(), cg_g.lost_vegas, screen, ea_picture_shape(screen),
                                 image + (0x524f8f - 0x524df0), cg_edition_tracks(&l), lunar, &best_added };
    BestTimesState st = { image + (0x524df9 - 0x524df0), cg_g.inverse, cg_screen_palette,
                          records_glue_best_plus(image, cg_g.variant_m, cg_g.variant_r, cg_g.explode, cg_g.nitro, (menu_cheats.keys_506 & 8) != 0,
                                                 cg_g.player_car) };   /* port (dep55): Restomod's pages; NULL the exe's screen */
    const BestTimesOps ops = {
        move_to, cg_lunar_or_art, no_inverse, music_feed, shape, cg_flush, set_palette, nothing, styles, cg_poll_pointer, cg_mark_at,
        in_rect, select_picture, blit, blit_masked, blit_word, style, cg_fit, time_text, speed_text, shadowed,
        select_default, hide, nothing, nothing, flip, show_dialog, buttons, fade_in, deadline_set, sound, ticks,
        activate_dialog, cg_key, click, cg_image_car_flags, fade_out, free_handle_inverse, free_bank, cg_lunar_or_bank, off_dialog,
        music,
        cg_deadline_passed, music_fade_out, music_end, ctx, cg_plus_text, plus_text_width, glue_plus_text_scaled, glue_plus_text_width_scaled,
        letters_ink };   /* port (dep55): the pages' words */
    input_page_keys(st.plus != NULL);   /* port (dep55): Page Up / Page Down turn the pages */
    const int32_t result = best_times_screen(&in, &st, ctx, &ops);
    input_page_keys(0);
    if (track_screen_lunar == NULL) {   /* port (dep59 Lunar L5): opened from Control Central, the pick is put back as it left it */
        track_pick_lunar_put(lunar_own);
        cg_lunar_settle();
    }
    return result;
}
int32_t cg_best_times_added(void *ctx, int track)
{
    uint8_t *const word = config_current()->image + (0x524df9 - 0x524df0) + TRACK_SELECT_TRACK;   /* the screen's track word, a short */
    const uint8_t was_low = word[0], was_high = word[1];
    const int was_added = best_added;
    word[0] = 1, word[1] = 0;   /* Coastal's stage layout, the added track's (best_times.h) */
    best_added = track_registry_is_added(track) ? track : 0;
    const int32_t result = cg_best_times(ctx);
    best_added = was_added;
    word[0] = was_low, word[1] = was_high;
    return result;
}
