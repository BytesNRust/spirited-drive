/* The Control Central glue (central_glue*.c): what its files share. The names with a cg_ prefix are the file-level
 * state and steps that central_glue.c once kept static; moving them changed no behaviour. */
#ifndef TNFS_CENTRAL_GLUE_PRIVATE_H
#define TNFS_CENTRAL_GLUE_PRIVATE_H

/* 00432ff4: the checked Control Central (central.c) over game/sys and ea_lib (glue, no oracle). Its globals are
 * shorts here, filled from config.dat's race settings on entry and put back on leaving; the race settings' checked
 * steps (race_settings.c, tournament.c) run on a RaceSettings made from them. */
#include "game/sys/track_registry.h"
#include "game/frontend/track_list.h"
#include "game/frontend/menu_glue.h"
#include "game/frontend/central_glue_ops.h"

/* 00444bb0's shorts in config.dat's image (offsets from 00524df0), all at odd addresses: copied out to aligned
 * shorts around the screen */
enum { OPT_TRANSMISSION, OPT_AUTOMATIC, OPT_ABS, OPT_TRACTION, OPT_RACE_TYPE, OPT_TRACK, OPT_OPPONENT, OPT_CAR,
       OPT_NET_CAR, OPT_LAPS, OPT_DIFFICULTY, OPT_MUSIC_VOLUME, OPT_SHORTS };
/* 00413cb0's controls: config.dat's 13 shorts from 0052ad26, copied to aligned shorts around the screen */
enum { CONTROLS_AT = 0x5f36 };
#include "game/frontend/central_split.h"

#include "game/frontend/audio_menu.h"
#include "game/frontend/best_times.h"
#include "game/frontend/best_totals_screen.h"
#include "game/frontend/circuit_results.h"
#include "game/frontend/graphics_menu.h"
#include "game/frontend/graphics_own.h"
#include "game/frontend/config_bgnd.h"
#include "game/frontend/page_arrows.h"
#include "game/frontend/title_art.h"
#include "game/sys/port_log.h"
#include "game/viewer/screen_layout.h"
#include "game/frontend/central.h"
#include "game/frontend/after_race.h"
#include "game/frontend/chat.h"
#include "game/frontend/check_options.h"
#include "game/frontend/next_segment.h"
#include "game/frontend/cheat_code.h"
#include "game/frontend/config.h"
#include "game/frontend/config_bgnd.h"
#include "formats/fsh.h"
#include "game/frontend/config_dat.h"
#include "game/frontend/control_central_art.h"
#include "game/frontend/controls_menu.h"
#include "game/frontend/extras_apply.h"
#include "game/frontend/variant_rule.h"
#include "game/sys/port_extras.h"
#include "game/sys/reverse_track.h"
#include "game/sys/port_controls.h"
#include "game/frontend/cop_stop.h"
#include "game/frontend/win_movie.h"
#include "game/frontend/credits.h"
#include "game/frontend/ea_lib.h"
#include "game/frontend/key_capture.h"
#include "game/frontend/file_list.h"
#include "game/frontend/frontend.h"
#include "game/frontend/intro_glue.h"
#include "game/frontend/game_list.h"
#include "game/frontend/key_name.h"
#include "game/frontend/link_central.h"
#include "game/frontend/link_game.h"
#include "game/frontend/link_race.h"
#include "game/frontend/load_save.h"
#include "game/frontend/load_save2.h"
#include "game/frontend/lap_times.h"
#include "game/frontend/menu_audio.h"
#include "game/frontend/menu_race.h"
#include "game/frontend/palette_put.h"
#include "game/frontend/options_menu.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/frontend/race_settings.h"
#include "game/frontend/random_pick.h"
#include "game/frontend/save_files.h"
#include "game/frontend/record_check.h"
#include "game/frontend/records_glue.h"
#include "game/frontend/results_screen.h"
#include "game/frontend/standings.h"
#include "game/frontend/stat_text.h"
#include "game/frontend/text_fit.h"
#include "game/frontend/tournament.h"
#include "game/frontend/track_results.h"
#include "game/frontend/track_select.h"
#include "game/race/race_models.h"
#include "game/sys/input.h"
#include "game/sys/key_codes.h"
#include "game/sys/pointer.h"
#include "game/sys/resource.h"
#include "game/sys/text.h"
#include "game/sys/timer.h"
#include "game/sys/video.h"
#include "game/platform/platform.h"
#include "game/viewer/drive_joy.h"
#include "game/viewer/track_viewer.h"

#include "game/frontend/boot_screen.h"
#include "tnfs_version.h"
#include "game/sys/port_stats.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* the globals 00432ff4 writes (central.h gives each address) */
typedef struct {
    int16_t race_type, opponent, track, player_car, other_car[8], net_car, laps, difficulty;
    int16_t car_flag_a, car_flag_b, variant;
    int16_t volumes[3], tournament, unlock_level, races[9];
    int32_t unlock_m, unlock_r, lost_vegas, hidden, vegas_cheat, variant_m, variant_r;
    int16_t net_player, net_player_was, was[6];
    int32_t art[7];
    int16_t nomercy, warrior, net_hover, net_self, net_second, letter_held, buttons;
    int32_t explode, inverse, nitro;
} CentralGlobals;

#include "game/frontend/central_glue_ops.h"

enum { SEGMENT_AT = 0x93 };                         /* 00524e83: a stage's segment, 0..2 (00427ae0's run) */
enum { OPTIONS_AT = 0x81 };                        /* 00524e71: the five option words the race takes and gives back */
typedef void ResultsShow(int32_t ask, const ResultsInputs *in, ResultsState *st, DialogPointer *p,
                         const ResultsOps *ops);

extern CentralGlobals cg_g;
extern uint8_t cg_game_state[GAME_STATE_SIZE];
extern uint8_t cg_screen_palette[PALETTE_PUT_BYTES];
RaceSettings cg_settings_of(void);
void cg_settings_put(const RaceSettings *s);
/* port (dep59): the added car picked and the head to head rival kept in restomod.cfg when they changed (car_looks.h) */
void cg_picks_save(void);
/* port (dep59 step 3): ControlCentralOps.load_added_card (added_card_glue.c) */
int32_t cg_load_added_card(void *ctx, int car, int rival, const uint8_t palette[768]);
/* port (dep59 step 5, T7c): ControlCentralOps.load_track_card (added_card_glue.c) */
int32_t cg_load_track_card(void *ctx, int track, const uint8_t palette[768]);
int32_t cg_load_cup_card(void *ctx, const char *id, const char *name, const uint8_t palette[768]);
int32_t cg_load_race_card(void *ctx, const uint8_t *card, int series, const uint8_t palette[768]);
/* port (dep59 step 3): ControlCentralOps.added_gallery (added_gallery_glue.c) */
int32_t cg_added_gallery(void *ctx, int16_t *car, int warrior, int rival, const uint8_t screen[768], int entry);
void cg_level_read(void);   /* port: cg_g.unlock_level from the mode in use */
void cg_level_to_image(void);
void cg_races_from_state(void);
int16_t *cg_word_52b302(void);
Unlocks cg_unlocks_of(void);
void cg_unlocks_put(const Unlocks *u);
void cg_extras_apply(void);
/* port (dep59 Lunar L2): the Lunar pick (track_pick.h) dropped unless the track in hand is Rusty's rally and the list offers Lunar */
void cg_lunar_settle(void);
/* port (dep56): a Restomod tournament's variants (tournament_variants.h) onto the settings for the track set; in Stock and
 * Restored a tournament's are the exe's (none), so a profile changed mid-run drops them until Restomod is back */
void cg_tournament_variants_apply(void);
/* port (dep65, central_glue_choice.c): Restomod's switches kept as the player's choice in the mode's file. _apply puts on the
 * globals what the track in hand runs from it (outside a tournament); _keep writes the switches the track screen left as the
 * choice (kept_m / kept_r the screen's TrackSelectPlus.kept_*, for a screen ended on Lost Vegas; reverse NULL when the row was
 * not offered). cg_reverse_offered: 1 when the Reverse row is offered (the mode's file's reverse, level 2). */
void cg_variant_choice_apply(void);
void cg_variant_choice_keep(int kept_m, int kept_r, const int *reverse);
/* ControlCentralOps.variants_chosen: a code typed in Control Central put a variant on; Restomod keeps the variants as it left them as
 * the choice, the same way as the switches, then puts on what the track runs of them */
void cg_variants_chosen(void *ctx);
int cg_reverse_offered(void);
int16_t cg_image_short(int at);
void cg_palette_set(void *ctx, uint8_t *rgb, int32_t first, int32_t count, const uint8_t *src, int32_t mode);
void cg_flush(void *ctx);
extern int *cg_stage_in;  /* the running screen's inputs' copy of it (results_screen.h, standings.h) */
int32_t cg_deadline_passed(void *ctx);
int32_t cg_key(void *ctx);
void cg_poll_pointer(void *ctx);
void cg_mark_at(void *ctx, DialogPointer *p);
extern int32_t cg_time_of_day[10];
void cg_fit(void *ctx, const char *text, int32_t x, int32_t y, int32_t width);
/* port: results_screen.h's band_text: the font's size, or the largest smaller one that fits `room` */
void cg_band_text(void *ctx, const char *text, int32_t x, int32_t y_mid, int32_t room);
void cg_average_text(void *ctx, char *out, int32_t time, int32_t distance);
extern int32_t cg_race_times[MENU_RACE_TIMES];
extern int16_t cg_car_points[GAME_STATE_PLAYERS];
extern TrackViewerResults cg_last_drive;
void cg_drive(void *ctx, int32_t argc, char *const *argv);
/* port (dep59 step 5, T7e2): Best Times on the added track `track` (menu number 16..79; 0 or another: Coastal's), its records by id; T7d's page opens it; `ctx` is its DialogPointer (never NULL), as best_times's; the arrows inside also write the laps choice: call it from the page, not mid-tournament */
int32_t cg_best_times_added(void *ctx, int track);
/* port (dep59 step 5, T7d): the added track's page (track_page_glue.c) for the pick `cg_g.track`, from Control Central's palette; 0 when it is left */
int32_t cg_track_page(void *ctx, const uint8_t screen[768]);
/* Control Central's track arrows: the pick stepped by `dir` (1 forward, -1 back) */
void cg_track_arrow(int dir);
/* every track the player has (the edition's, else the standard list), for a car's RECORDS screen */
void cg_records_tracks(TrackList *l);
/* 1 when the added track has rally art (NTRACKFM/<STEM>n_R01.FAM in its folder): the page offers the Rally row */
int cg_track_has_rally_art(const TrackPiece *t);
void cg_segment_results(void *ctx, int32_t mode);
void cg_track_results(void *ctx, int32_t ask);
void cg_circuit_results(void *ctx, int32_t ask);
void cg_standings(void *ctx, int32_t segment);
void cg_race(void *ctx);
/* central_glue_cups.c: Restomod's tournament card and the port's own tournaments */
extern TournamentCards cg_cards;
/* port (BYTES-728): the '96 Tournament kept by itself (central_glue_auto.c): read once at the first Control Central, then written or removed as it stands */
void cg_auto_restore(void);
void cg_auto_sync(void);
void cg_auto_drop(void);
void cg_cards_open(void);
/* port (BYTES-728): tournament_series_step / _landed on the saved setting, the cards read again when it changes; 0 and nothing without the stop */
int cg_series_step(int race_type, int right);
int cg_series_offered(void);
/* the ids of the series there are, into `*ids`; how many (0 when the stop is not offered) */
int cg_series_ids(const char *const **ids);
void cg_series_landed(int was, int now, int right);
int cg_cup(void);             /* 1 when the card shows a tournament of the port's */
void cg_cup_variants(void);   /* its race's mirror, rally and reverse on the track */
const TrackSelectCup *cg_cup_screen(void);   /* the track screen's conditions; NULL outside one */
void cg_cup_choose(int weather, const int *light_time);   /* what the track screen left them at, for its next race (light_time NULL: not offered); nothing when fixed */
void cg_cup_standings(void *ctx, int32_t segment);
int cg_cup_lit(void);   /* 1 on a tournament of ours that runs under the light effects whatever the setting */
int cg_cup_begin(void);       /* before a race: 1 when it is one of the port's tournaments' */
void cg_cup_scored(void);     /* the race was scored */
void cg_cup_end(void);        /* after it: the progress kept, the original's game state back */
extern int32_t cg_credits_idle;
extern uint32_t cg_credits_last;
void cg_credits_tick(void *ctx);
void cg_credits(void *ctx, int32_t mode);
void cg_chat(void *ctx);
void cg_after_race(void *ctx);
int32_t cg_next_segment(void *ctx);

void cg_image_car_flags(void *ctx);
extern int16_t cg_opt[OPT_SHORTS];
void cg_opt_out(void);
void cg_setup_get(int *transmission, int *abs, int *traction);   /* port (dep59 showcase): Options' three settings for SETUP */
void cg_setup_put(int transmission, int abs, int traction);
void cg_car_marks(void *ctx, int car, int32_t left, int32_t right, int32_t bottom);
/* the screen's own palette for a card's pixels and words: a card is drawn before its fade, when the display's is black or half faded (card_overlay_glue.c);
 * it also has the text styles built from it */
const uint8_t *cg_card_palette(uint8_t scratch[768]);
int cg_mark_line_y(int floor_row, int lines_below);   /* the badge lines' rows, equal margins (car_card_marks.c) */
void cg_car_card_sides(int car, int *left, int *right);   /* how many badge lines the player's card shows now on each side (car_card_marks.c) */
void cg_track_card_sides(int *left, int *right);    /* and the track's (central_glue.c) */
void cg_cup_card_sides(int *left, int *right);      /* and a tournament's (central_glue_cups.c) */
void cg_cup_marks(void *ctx, int32_t left, int32_t right, int32_t bottom);
int32_t cg_cup_enter(void *ctx);
void cg_card_sides(int32_t kind, int32_t id, int *left, int *right);   /* either, 0 and 0 for any other card (card_overlay_glue.c) */
int cg_mark_x_left(const char *word, int left);
int cg_mark_x_right(const char *word, int right);
int32_t cg_card_overlay(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h, int32_t kind, int32_t id);   /* the cards' gradient strip (card_overlay_glue.c) */
void cg_setup_get_for(int car, int *transmission, int *abs, int *traction);   /* the settings as the page of `car` offers them */
void cg_opt_in(void);
void cg_opt_car_flags(void *ctx);
int32_t cg_key_read(void *ctx);
void cg_controls(void *ctx, int32_t mode);
void cg_audio(void *ctx, int32_t mode);
void cg_plus_text(void *ctx, int32_t style_id, const char *text, int32_t x, int32_t y);
void cg_plus_panel(void *ctx, const uint8_t *rgb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t framed);
void cg_plus_save(void *ctx, const PortSettings *settings);
int32_t cg_own_bgnd(uint8_t pixels[640 * 480], uint8_t palette[768]);
int32_t cg_own_bgnd_shape(void *ctx, const uint8_t pixels[640 * 480], const uint8_t palette[768]);
void cg_own_note_text(void *ctx, const char *text, int32_t x, int32_t y);
int32_t cg_display_dark(void *ctx);
void cg_own_subtitle_text(void *ctx, const char *text, int32_t x, int32_t y);
void cg_volumes_sync(void);
void cg_net_service(void *ctx);
/* port (net_setup.h): ControlCentralOps.net_setup (central_glue_net_setup.c) */
int32_t cg_net_setup(void *ctx, int car, const uint8_t palette[768]);
/* the three volumes the menus keep (menu_audio_kept) */
#define KEPT_VOLUMES { menu_audio_kept()[0], menu_audio_kept()[2], menu_audio_kept()[3] }
void cg_load_save(void *ctx, int32_t mode);
void cg_load_save2(void *ctx, int32_t mode);

/* central_glue.c's, used by central_glue_setup.c */
FrontendSession cg_session_of(void);
void cg_session_put(const FrontendSession *f);
void cg_car_flags(void *ctx);
void cg_tournament_leave_closed(void);
/* central_glue_setup.c's, used by glue_central */
extern int cg_central_up;
void cg_options(void *ctx);
void cg_load(void);
void cg_showcase(void *ctx);
void cg_showcase_rival(void *ctx);
int32_t cg_showcase_carousel(void *ctx, int rival, int entry);

extern Edition cg_edition;
const TrackList *cg_edition_tracks(TrackList *l);
int cg_lunar_list_of(void);
int32_t cg_lunar_or_bank(void *ctx, const char *path, int32_t flags);
int32_t cg_lunar_or_art(void *ctx, const char *name);
void cg_track_select(void *ctx);
int32_t cg_best_times(void *ctx);

#endif
