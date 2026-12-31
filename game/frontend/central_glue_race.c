/* The Control Central glue's race start, tournament steps and credits (central_glue.c's third part). */
#include "game/frontend/central_glue_private.h"
#include "game/race/car_registry.h"
#include "game/sys/catalogue_used.h"
#include "game/sys/port_settings.h"
#include "game/frontend/credits_pages.h"
#include "game/frontend/edition_rules.h"
#include "game/frontend/track_pick.h"
#include "game/frontend/unlock_level.h"
#include "game/frontend/link_game.h"
#include "game/sys/edition_file.h"
#include "game/sys/race_records_tracks.h"
#include "game/sys/track_registry.h"
#include "game/frontend/track_page.h"

/* 0047310c for 00427ae0's screen: the last one freed first (the original leaves it) */
static int32_t race_picture(void *ctx, int32_t w, int32_t h, int32_t flags)
{
    (void)ctx, (void)flags;
    int32_t *const slot = ea_screen_slot();
    if (*slot != 0) ea_picture_free(*slot);
    return *slot = ea_picture_new(w, h);
}
static void reset_tournament(void *ctx)
{
    (void)ctx;
    RaceSettings s = cg_settings_of();
    tournament_reset(cg_game_state, &s);
    cg_settings_put(&s);
    cg_extras_apply();   /* port: the tournament's start clears the variants; the switch comes back */
}
static int32_t pick(void *ctx)
{
    static uint32_t rand_state;
    (void)ctx;
    return random_pick_of_three((uint32_t)time(NULL), &rand_state);
}
static void cops(void *ctx)
{
    const int16_t movie_on = glue_movies();
    const int16_t german = (int16_t)resource_german();
    const CopStopState st = { &movie_on, &german, ea_screen_slot() };
    cop_stop(&st, &(const CopStopOps){ picture_new, screen_file, picture_free, pick, movie, ctx });
}
/* 004283c4 (win_movie.c) on the drive's racers and finishers */
static void won(void *ctx)
{
    const WinMovieState st = { cg_game_state, cg_last_drive.player, cg_last_drive.racers, link_view_only(), cg_last_drive.dropped, cg_g.race_type,
                               cg_g.track, cg_g.player_car, cg_g.lost_vegas, ea_screen_slot() };
    win_movie(&st, &(const CopStopOps){ picture_new, screen_file, picture_free, pick, movie, ctx });
}
static void points(void *ctx) { (void)ctx; tournament_points(cg_game_state, cg_car_points); cg_cup_scored(); }
static void no_reset(void *ctx) { (void)ctx; }   /* port: a tournament of ours ends without a new game */
static int32_t champion(void *ctx, int32_t player) { (void)ctx; return !cg_cup() && tournament_champion(cg_game_state, player); }   /* ours unlock nothing */

/* the short 004c5cc4 while 00427ae0 runs */
static int32_t race_warrior;

/* 00432e48 at a tournament won: the unlocks raised to the mode's level (unlock_level.h), as 00427ae0 just set it */
static void raise_unlocks(void *ctx)
{
    (void)ctx;
    Unlocks u = cg_unlocks_of();
    u.warrior = race_warrior;
    unlocks_raise(&u, unlock_level_get(config_current()));
    Edition own;
    if (edition_in_use(&own) != NULL) u.warrior = edition_unlocks(&own).warrior;   /* port (dep59 step 4): an edition's Warrior is its cars= */
    cg_unlocks_put(&u);
    race_warrior = cg_g.warrior;
}

/* 00427ae0 (menu_race.c) on config.dat's image and the menus' game state: alone, this machine's player 0; in a link
 * game, the link game's words */
static void race_finished(void *ctx);
static int race_ran_to_end;   /* port: set by race_finished, cleared by each race that starts and by a run stopped at a checkpoint */
static void race_drive(void *ctx, int32_t argc, char *const *argv)
{
    race_ran_to_end = 0;
    cg_drive(ctx, argc, argv);
}
static int32_t race_next_segment(void *ctx)
{
    const int32_t go_on = cg_next_segment(ctx);
    if ((int16_t)go_on == 0) race_ran_to_end = 0;   /* the run stops here: not run to its end */
    return go_on;
}
static int32_t race_alone(void *ctx);
void cg_race(void *ctx)
{
    (void)ctx;
    cg_picks_save();   /* port (dep59): the pick is kept before the race, whatever comes of it */
    cg_extras_apply();   /* port: a tournament's start (central_select.c) clears rally, explode, warrior and turbo */
    cg_tournament_variants_apply();   /* port (dep56): a Restomod tournament runs its variants, whatever 00433c58 cleared */
    cg_lunar_settle();   /* port (dep59 Lunar L2): the race runs the moon on Lunar's entry alone */
    const int before_cup = cg_g.laps;
    const int cup = cg_cup_begin();   /* port: a tournament of ours: its conditions, its standings */
    const TrackPiece *const made = !cup && menu_words.link_game == 0 ? track_registry_piece(cg_g.track) : NULL;
    const int made_for = made != NULL ? track_page_made_for(made->spec.times, port_light_time()) : -1;
    if (made_for >= 0) port_conditions_force(1, made_for, port_weather());   /* port: an added track made for a time is raced at it, under the light */
    ConfigDat *const config = config_current();
    const RaceSettings before = cg_settings_of();
    config_dat_set_race(config, &before);
    cg_level_to_image();
    ea_select_default();
    ea_screen_release();  /* Control Central freed it; a picture it left is freed here, not lost from the pool */
    static int32_t ghost[MENU_RACE_GHOST];
    static const int16_t no_link = 0;
    static const int32_t player = 0, font = 0, host = 0;
    int16_t link_done = 0;
    const int level_in = port_settings_profile();   /* port (online): an older host's mode can be forced while the race runs */
    const int level_kept = unlock_level_own();
    int16_t own_level = (int16_t)unlock_level_get(config);   /* port: Restomod's, raised by a tournament won (menu_race.h) */
    race_warrior = cg_g.warrior;
    const int linked = menu_words.link_game != 0;
    const MenuRaceState st = {
        config->image, cg_game_state, cg_word_52b302(), cg_race_times, ghost,
        linked ? &menu_words.link_game : &no_link, linked ? &menu_words.link_lost : &no_link, pointer_active_word(),
        linked ? &menu_words.single : &player, &font, ea_screen_slot(), &race_warrior, &cg_g.unlock_m, &cg_g.unlock_r,
        &cg_g.lost_vegas, linked ? &menu_words.intro_seen : &host, linked ? &link_game.flags_a[7] : &link_done,
        level_kept ? &own_level : NULL };
    const MenuRaceOps ops = {
        no_mode, hide, nothing, clip, nothing, race_drive, no_mode, nothing, set_palette, no_two, no_three, no_mode,
        nothing, music_pick, cops, won, sound_load, race_picture, cg_circuit_results, cg_segment_results, cg_standings, cg_track_results,
        points, cg_after_race, race_next_segment, reset_tournament, champion, raise_unlocks, cup ? no_reset : game_reset, ctx, race_finished, race_alone };
    /* port (dep59 step 5, T7g): an added track's records are kept by its id (race_records_tracks.h) from the race to the end of its results, which
     * the menus check after the drive returns */
    const TrackPiece *const piece = track_registry_piece(before.track);
    /* the moon's race holds its id the same way: the drive sets it too, but clears it when it ends, and the results and Best Times then read Rusty's rally table */
    const char *const held = piece != NULL ? piece->id : track_pick_records_id(before.track, before.variant_r, track_pick_lunar());
    if (held != NULL) race_records_tracks_race_set(held);
    race_ran_to_end = 0;
    menu_race(&st, &ops);
    cg_cup_end();
    if (made_for >= 0) port_conditions_force(0, 0, 0);
    link_say_others();   /* port: the others who left, once */
    if (race_ran_to_end) link_reopen_after_race();   /* port: only a race run to its end; one stopped has its own ways out */
    race_records_tracks_race_set(NULL);   /* also a guest's, whose moon race the drive left set (lunar_records_outlive_drive) */
    cg_g.warrior = (int16_t)race_warrior;
    int32_t *const slot = ea_screen_slot();
    if (*slot != 0) ea_picture_free(*slot);  /* Control Central makes its own next */
    *slot = 0;
    RaceSettings after = before;
    if (config_dat_get_race(config, &after)) {
        if (cup) {   /* port: a tournament file's laps= are its race's, not the player's setting */
            after.laps = before_cup;
            config_dat_set_race(config, &after);
        }
        cg_settings_put(&after);
    }
    if (level_kept) unlock_level_put_back(config, own_level, level_in);
    cg_level_read();
    cg_races_from_state();
    cg_extras_apply();   /* port: get_race zeroes the variants; the next race from the same Control Central keeps them */
    cg_tournament_variants_apply();
    RaceSettings left = after;
    if (cup && config_dat_get_race(config, &left)) port_log("mark:cup_laps after=%d\n", left.laps);
}

/* port: the host's last guest left the race: it stays in its game (link_reopen_alone) */
static int32_t race_alone(void *ctx)
{
    (void)ctx;
    return link_reopen_alone();
}

/* port: a race run to its end (not one given up or lost): the first one of an install is counted, and the first with a catalogue mod in use, if the switch is On */
static void race_finished(void *ctx)
{
    (void)ctx;
    race_ran_to_end = 1;
    link_say_others();   /* port: the others who left during this race, before its results */
    port_stats_event(STATS_FIRST_RACE);
    const CarPiece *const car = car_registry_piece(cg_g.player_car);
    const TrackPiece *const track = track_registry_piece(cg_g.track);
    if (catalogue_used_in_race(car != NULL ? car->id : NULL, track != NULL ? track->id : NULL)) port_stats_event(STATS_CATALOGUE_RACE);
}

/* 004bb8dc: counted up by the timer (0043b9e8); here by the ticks gone between two of 004166e0's music calls */
int32_t cg_credits_idle;
uint32_t cg_credits_last;
void cg_credits_tick(void *ctx)
{
    (void)ctx;
    const uint32_t now = timer_ticks();
    cg_credits_idle += (int32_t)(now - cg_credits_last);
    cg_credits_last = now;
    menu_audio_music_service();
}

static void credits_extra(void *ctx)
{
    (void)ctx;
    credits_pages_show(TNFS_VERSION, credits_service);
}

/* 00463e7c for 004166e0: a page's fade in, its time in the log (port: what a headless walk measures the pages by) */
static void credits_fade_in(void *ctx, int32_t first, int32_t count, const uint8_t *rgb)
{
    port_log("mark:credits_page at=%u\n", (unsigned)timer_ticks());
    fade_in(ctx, first, count, rgb);
}

/* 004166e0 from Options */
void cg_credits(void *ctx, int32_t mode)
{
    (void)mode;
    const CreditsOps ops = { load_art, shape, cg_palette_set, music_feed, select_picture, blit, select_default,
                             picture_shape, blit_at, nothing, flip, credits_fade_in, cg_credits_tick, read_buttons, cg_key, fade_out,
                             free_handle_inverse, music_fade_out, music_end, free_bank, mark, ctx, credits_extra };
    const CreditsState st = { ea_screen_slot(), pointer_active_word(), &cg_g.buttons, stage_word(), &cg_credits_idle, 1 };
    cg_credits_last = timer_ticks();
    credits_show(&st, &ops);
}

