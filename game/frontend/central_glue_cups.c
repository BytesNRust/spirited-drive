/* port: the Control Central glue's part for Restomod's tournaments of the port's own (tournament_pick.h): the card's state, a race's
 * conditions, and the race and the standings run on a copy of the menus' game state (tournament_cup.h). */
#include "game/frontend/central_glue_private.h"
#include "game/frontend/tournament_cup.h"
#include "game/sys/port_settings.h"
#include "formats/stock_content.h"
#include "game/sys/tournament_file.h"

#include <ctype.h>

TournamentCards cg_cards;

static uint8_t kept[GAME_STATE_SIZE];
static int racing, scored, raced_track, raced_car;
static int16_t laps_kept;

void cg_cards_open(void) { tournament_cards_open(&cg_cards, cg_edition.cars > 0 ? &cg_edition : NULL, cg_g.track); }

int cg_cup(void)
{
    return cg_g.race_type == RACE_TOURNAMENT && port_settings_profile() == PROFILE_RESTOMOD && menu_words.link_game == 0 &&
           tournament_cards_cup(&cg_cards);
}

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
    const int races = cg_cards.ini.races, done = cg_cards.progress.done;
    *out = (TrackSelectRace){ done < races ? done + 1 : 1, races, tournament_race_laps(r), (int)r->weather, (int)r->time, r->mirror, r->rally, r->reverse };
    return 1;
}

const TrackSelectCup *cg_cup_screen(void)
{
    static char name[TOURNAMENT_NAME_MAX + 1];
    static const TrackSelectCup cup = { name, cup_screen_race, NULL };
    if (!cg_cup()) return NULL;
    size_t i = 0;
    for (; cg_cards.ini.name[i] != '\0' && i < TOURNAMENT_NAME_MAX; i++) name[i] = (char)toupper((unsigned char)cg_cards.ini.name[i]);
    name[i] = '\0';
    return &cup;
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
    port_conditions_force(1, (int)r->time, (int)r->weather);   /* the file's words are in the settings' order */
    port_log("mark:cup_round=%s %s\n", cg_cards.entry[cg_cards.at].id, r->track);
    return 1;
}

void cg_cup_scored(void) { scored = racing; }

void cg_cup_end(void)
{
    if (!racing) return;
    racing = 0;
    port_conditions_force(0, 0, 0);
    cg_g.laps = laps_kept;
    tournament_cup_leave(cg_game_state, kept);
    if (!scored) return;   /* a race given up is not run */
    const TournamentRace *const r = tournament_cards_race(&cg_cards, raced_track);
    tournament_progress_race(&cg_cards.progress, &cg_cards.ini, r->track, raced_car, cg_car_points);
    if (!tournament_progress_save(cg_cards.entry[cg_cards.at].id, &cg_cards.progress)) port_log("tournament: the progress was not saved\n");
    else port_log("mark:cup_scored=%s\n", cg_cards.entry[cg_cards.at].id);
}
