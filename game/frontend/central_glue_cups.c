/* port: the Control Central glue's part for Restomod's tournaments of the port's own (tournament_pick.h): the card's state, a race's
 * conditions, and the race and the standings run on a copy of the menus' game state (tournament_cup.h). */
#include "game/frontend/central_glue_private.h"
#include "game/frontend/tournament_cup.h"
#include "game/race/weather.h"
#include "game/sys/port_settings.h"
#include "formats/stock_content.h"
#include "game/sys/text.h"
#include "game/sys/tournament_file.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

TournamentCards cg_cards;

static uint8_t kept[GAME_STATE_SIZE];
static int racing, scored, raced_track, raced_car;
static int16_t laps_kept;

static const Edition *cards_edition(void) { return cg_edition.cars > 0 ? &cg_edition : NULL; }

/* port (BYTES-728): the '26 Series stop, hidden until its art (TNFS_SERIES): Restomod off the link, with both a class and a tournament of ours to show */
static int series_offered(void)
{
    TournamentEntry e;
    if (getenv("TNFS_SERIES") == NULL || port_settings_profile() != PROFILE_RESTOMOD || menu_words.link_game != 0) return 0;
    if (tournament_pick_entries(&e, 1, 0, cards_edition()) == 0) return 0;
    return tournament_pick_entries(&e, 1, 1, cards_edition()) > 0 && e.original;
}

int cg_series_offered(void) { return series_offered(); }

int cg_series_ids(const char *const **ids)
{
    static TournamentEntry entries[TOURNAMENT_ENTRIES];
    static const char *names[TOURNAMENT_ENTRIES];
    const int n = series_offered() ? tournament_pick_entries(entries, TOURNAMENT_ENTRIES, 0, cards_edition()) : 0;
    for (int i = 0; i < n; i++) names[i] = entries[i].id;
    *ids = names;
    return n;
}

void cg_cards_open(void)
{
    cg_cards.kind = !series_offered() ? TOURNAMENT_CARDS_ALL : port_settings_load().series_mode ? TOURNAMENT_CARDS_CUPS : TOURNAMENT_CARDS_CLASSES;
    tournament_cards_open(&cg_cards, cards_edition(), cg_g.track);
}

static void set_series(int series)
{
    PortSettings saved = port_settings_load();
    if (saved.series_mode == series) return;
    saved.series_mode = series;
    if (!port_settings_save(&saved)) port_log("series: port.cfg could not be saved\n");
    port_log("mark:series=%d\n", series);
    cg_cards_open();
    cg_cards.refit = 1;
}

int cg_series_step(int race_type, int right)
{
    if (!series_offered()) return 0;
    int series = port_settings_load().series_mode;
    const int taken = tournament_series_step(&series, race_type, right);
    set_series(series);
    return taken;
}

void cg_series_landed(int was, int now, int right)
{
    if (!series_offered()) return;
    int series = port_settings_load().series_mode;
    tournament_series_landed(&series, was, now, right);
    set_series(series);
}

int cg_cup(void)
{
    return cg_g.race_type == RACE_TOURNAMENT && port_settings_profile() == PROFILE_RESTOMOD && menu_words.link_game == 0 &&
           tournament_cards_cup(&cg_cards);
}

int cg_cup_lit(void) { return cg_cup() && tournament_cards_needs_light(&cg_cards); }

void cg_cup_variants(void)
{
    const TournamentRace *const r = tournament_cards_race(&cg_cards, cg_g.track);
    cg_g.variant_m = r != NULL && r->mirror, cg_g.variant_r = r != NULL && r->rally;
    reverse_track_pick(r != NULL && r->reverse);
}

static int cup_screen_race(void *ctx, int track, TrackSelectRace *out)
{
    (void)ctx;
    const TournamentRace *const r = tournament_cards_race(&cg_cards, track);
    if (r == NULL) return 0;
    const int races = cg_cards.ini.races;
    int time = 0, weather = 0;
    tournament_cards_conditions(&cg_cards, track, &time, &weather);
    *out = (TrackSelectRace){ tournament_cards_number(&cg_cards, track), races, tournament_race_laps(r), weather, time, r->mirror, r->rally, r->reverse };
    return 1;
}

const TrackSelectCup *cg_cup_screen(void)
{
    static char name[TOURNAMENT_NAME_MAX + 1];
    static TrackSelectCup cup = { name, cup_screen_race, NULL, 0 };
    if (!cg_cup()) return NULL;
    size_t i = 0;
    for (; cg_cards.ini.name[i] != '\0' && i < TOURNAMENT_NAME_MAX; i++) name[i] = (char)toupper((unsigned char)cg_cards.ini.name[i]);
    name[i] = '\0';
    cup.free = cg_cards.ini.conditions_free;
    return &cup;
}

void cg_cup_choose(int weather, const int *light_time)
{
    int time = 0, was = 0;
    if (cg_cup() && tournament_cards_conditions(&cg_cards, cg_g.track, &time, &was))
        tournament_cards_choose(&cg_cards, cg_g.track, light_time != NULL ? *light_time : time, port_weather_held() && !cg_cup_lit() ? was : weather);   /* a row held clear keeps the choice */
}

void cg_cup_standings(void *ctx, int32_t segment)
{
    if (!cg_cup()) {
        cg_standings(ctx, segment);
        return;
    }
    tournament_cup_enter(cg_game_state, kept, &cg_cards.progress);
    cg_standings(ctx, segment);
    tournament_cup_leave(cg_game_state, kept);
}

int cg_cup_begin(void)
{
    racing = 0, scored = 0;
    const TournamentRace *const r = cg_cup() ? tournament_cards_race(&cg_cards, cg_g.track) : NULL;
    if (r == NULL) return 0;
    tournament_cup_next_round(&cg_cards.progress, &cg_cards.ini);
    tournament_cup_enter(cg_game_state, kept, &cg_cards.progress);
    racing = 1, raced_track = cg_g.track, raced_car = cg_g.player_car, laps_kept = cg_g.laps;
    cg_cup_variants();
    port_log("mark:cup_laps before=%d\n", cg_g.laps);
    if (tournament_race_laps(r) != 0) cg_g.laps = (int16_t)tournament_race_laps(r);
    int time = 0, weather = 0;
    tournament_cards_conditions(&cg_cards, cg_g.track, &time, &weather);
    port_light_effects_force(cg_cup_lit());   /* a tournament with a race that is not clear by day runs under the light, all of it */
    if (port_weather_held()) weather = WEATHER_CLEAR;
    port_conditions_force(1, time, weather);   /* the file's words are in the settings' order */
    port_log("mark:cup_round=%s %s time=%d weather=%d light=%d\n", cg_cards.entry[cg_cards.at].id, r->track, time, weather, port_light_effects());
    return 1;
}

void cg_cup_scored(void) { scored = racing; }

void cg_cup_end(void)
{
    if (!racing) return;
    racing = 0;
    port_conditions_force(0, 0, 0);
    port_light_effects_force(0);
    cg_g.laps = laps_kept;
    tournament_cup_leave(cg_game_state, kept);
    if (!scored) return;   /* a race given up is not run */
    cg_cards.chosen.set = 0;
    const TournamentRace *const r = tournament_cards_race(&cg_cards, raced_track);
    tournament_progress_race(&cg_cards.progress, &cg_cards.ini, r->track, raced_car, cg_car_points);
    if (!tournament_progress_save(cg_cards.entry[cg_cards.at].id, &cg_cards.progress)) port_log("tournament: the progress was not saved\n");
    else port_log("mark:cup_scored=%s\n", cg_cards.entry[cg_cards.at].id);
}

void cg_cup_card_sides(int *left, int *right)
{
    char best[TOURNAMENT_MARK_MAX], race[TOURNAMENT_MARK_MAX];
    tournament_cards_marks(&cg_cards, best, race);
    *left = best[0] != '\0', *right = race[0] != '\0';
}

void cg_cup_marks(void *ctx, int32_t left, int32_t right, int32_t bottom)
{
    (void)ctx;
    static char logged[MOD_INI_ID_MAX + 2 * TOURNAMENT_MARK_MAX + 4];
    char best[TOURNAMENT_MARK_MAX], race[TOURNAMENT_MARK_MAX], now[sizeof logged];
    tournament_cards_marks(&cg_cards, best, race);
    snprintf(now, sizeof now, "%s %s|%s", tournament_cards_id(&cg_cards), best, race);
    if (strcmp(now, logged) != 0) {   /* for the walks */
        snprintf(logged, sizeof logged, "%s", now);
        port_log("mark:cup_card=%s\n", now);
    }
    uint8_t scratch[768];
    (void)cg_card_palette(scratch);
    text_select(TEXT_CREAM);
    if (best[0] != '\0') text_draw_smooth(best, cg_mark_x_left(best, left), cg_mark_line_y(bottom, 0), 1, 2);
    if (race[0] != '\0') text_draw_smooth(race, cg_mark_x_right(race, right), cg_mark_line_y(bottom, 0), 1, 2);
}

int32_t cg_cup_enter(void *ctx) { return tournament_cards_enter(&cg_cards, glue_two_choice, ctx); }
