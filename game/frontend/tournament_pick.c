/* port: see tournament_pick.h. */
#include "game/frontend/tournament_pick.h"

#include "formats/stock_content.h"
#include "game/sys/port_log.h"

#include <stdio.h>
#include <string.h>

enum { TRACKS = 9, VEGAS = 8, CARS = STOCK_CAR_WARRIOR + 1 };

/* by the menus' track number; the original's own car limit (central.c): class C drives cars 0..2, B 3..5, A 6..7 */
static const int CLASS_OF[TRACKS] = { 2, 1, 0, 2, 1, 1, 0, 0, 0 };
static const int CLASS_CAR[3][2] = { { 6, 7 }, { 3, 5 }, { 0, 2 } };

int tournament_pick_class(int track) { return track >= 0 && track < TRACKS ? CLASS_OF[track] : -1; }

int tournament_pick_entries(TournamentEntry *out, int cap, int original, const Edition *edition)
{
    int n = 0;
    for (int cls = 0; original && cls < 3 && n < cap; cls++) out[n++] = (TournamentEntry){ .original = 1, .cls = cls };
    char ids[TOURNAMENT_ENTRIES][MOD_INI_ID_MAX + 1];
    const int count = tournament_list(ids, TOURNAMENT_ENTRIES);
    for (int i = 0; i < count && n < cap; i++) {
        TournamentIni t;
        char why[160];
        if (!tournament_load(ids[i], &t, why, sizeof why) || !tournament_playable(&t, edition, why, sizeof why)) continue;
        out[n] = (TournamentEntry){ 0 };
        snprintf(out[n].id, sizeof out[n].id, "%s", ids[i]);
        n++;
    }
    return n;
}

int tournament_pick_step(int n, int at, int direction) { return n > 0 ? (at + direction + n) % n : 0; }

int tournament_pick_tracks(const TournamentEntry *e, const TournamentIni *t, const TournamentProgress *p, int lost_vegas,
                           int out[TOURNAMENT_ENTRY_TRACKS])
{
    int n = 0;
    if (e->original) {
        for (int track = 0; track < TRACKS; track++)
            if (CLASS_OF[track] == e->cls && (track != VEGAS || lost_vegas)) out[n++] = track;
        return n;
    }
    const int next = tournament_progress_next(p, t);
    const int over = p->done >= t->races;
    for (int i = 0; i < t->races; i++) {
        const int track = stock_track_of_id(t->race[i].track);
        if (track < 0) continue;
        if (over || next < 0 || i == next || tournament_progress_ran(p, t->race[i].track)) out[n++] = track;
    }
    return n;
}

static int index_of(const int *tracks, int n, int track)
{
    for (int i = 0; i < n; i++)
        if (tracks[i] == track) return i;
    return -1;
}

int tournament_pick_fit_track(const int *tracks, int n, int track)
{
    return n == 0 || index_of(tracks, n, track) >= 0 ? track : tracks[0];
}

int tournament_pick_track_step(const int *tracks, int n, int track, int direction)
{
    if (n == 0) return track;
    const int at = index_of(tracks, n, track);
    return tracks[at < 0 ? 0 : tournament_pick_step(n, at, direction)];
}

static int takes(const TournamentEntry *e, const TournamentIni *t, const TournamentProgress *p, const Edition *edition, int car)
{
    if (e->original) return car >= CLASS_CAR[e->cls][0] && car <= CLASS_CAR[e->cls][1];
    if (t->car_locked && p->done > 0 && p->done < t->races && p->car >= 0) return car == p->car;
    if (!tournament_car_eligible(t, car)) return 0;
    if (edition == NULL) return 1;
    for (int i = 0; i < edition->cars; i++)
        if (strcmp(edition->car[i], stock_car_id(car)) == 0) return 1;
    return 0;
}

int tournament_pick_car(const TournamentEntry *e, const TournamentIni *t, const TournamentProgress *p, const Edition *edition, int car,
                        int direction)
{
    if (direction == 0) {
        if (car >= 0 && car < CARS && takes(e, t, p, edition, car)) return car;
        for (int c = 0; c < CARS; c++)
            if (takes(e, t, p, edition, c)) return c;
        return car;
    }
    for (int i = 1, c = car; i <= CARS; i++) {
        c = tournament_pick_step(CARS, c, direction);
        if (takes(e, t, p, edition, c)) return c;
    }
    return car;
}

static void show(TournamentCards *c, int at)
{
    c->at = at;
    c->ini = (TournamentIni){ 0 };
    c->progress = (TournamentProgress){ .car = -1 };
    char why[160];
    if (!tournament_cards_cup(c) || !tournament_load(c->entry[at].id, &c->ini, why, sizeof why)) return;
    c->progress = tournament_progress_load(c->entry[at].id);
}

static const TournamentCardsOps OPS = {
    tournament_cards_step, tournament_cards_cup, tournament_cards_name, tournament_cards_tracks, tournament_pick_fit_track,
    tournament_pick_track_step, tournament_cards_car, tournament_cards_ran, tournament_cards_id };

void tournament_cards_open(TournamentCards *c, const Edition *edition, int track)
{
    c->ops = &OPS;
    const int had = c->n > 0;
    const TournamentEntry was = had ? c->entry[c->at] : (TournamentEntry){ 0 };
    c->n = tournament_pick_entries(c->entry, TOURNAMENT_ENTRIES, 1, edition);
    const int cls = tournament_pick_class(track);
    int at = cls > 0 ? cls : 0;
    for (int i = 0; had && i < c->n; i++)
        if (c->entry[i].original == was.original && c->entry[i].cls == was.cls && strcmp(c->entry[i].id, was.id) == 0) at = i;
    show(c, at);
}

void tournament_cards_step(TournamentCards *c, int direction)
{
    show(c, tournament_pick_step(c->n, c->at, direction));
}

static int in_progress(const TournamentCards *c) { return c->progress.done > 0 && c->progress.done < c->ini.races; }

static void race_words(const TournamentCards *c, char out[TOURNAMENT_MARK_MAX])
{
    snprintf(out, TOURNAMENT_MARK_MAX, "Race %d of %d", c->progress.done + 1, c->ini.races);
}

void tournament_cards_marks(const TournamentCards *c, char best[TOURNAMENT_MARK_MAX], char race[TOURNAMENT_MARK_MAX])
{
    static const char *const ENDS[3] = { "st", "nd", "rd" };
    best[0] = race[0] = '\0';
    if (!tournament_cards_cup(c)) return;
    const int place = c->progress.best;
    if (place > 0) snprintf(best, TOURNAMENT_MARK_MAX, "Best: %d%s", place, place <= 3 ? ENDS[place - 1] : "th");
    if (in_progress(c)) race_words(c, race);
}

int tournament_cards_enter(TournamentCards *c, TournamentCardsAsk ask, void *ctx)
{
    if (!tournament_cards_cup(c)) return 1;
    const char *const id = c->entry[c->at].id;
    int restart = 0;
    if (c->progress.done >= c->ini.races) {
        if (ask(ctx, "Tournament finished\nStart it again ?", "Yes", "No", 1) != 0) return 0;
        restart = 1;
    } else if (in_progress(c) && strcmp(c->entered, id) != 0) {
        char title[64];
        snprintf(title, sizeof title, "Tournament in progress:\nrace %d of %d", c->progress.done + 1, c->ini.races);
        const int answer = ask(ctx, title, "Continue", "Start again", 0);
        if (answer < 0) return 0;
        restart = answer == 1;
    }
    snprintf(c->entered, sizeof c->entered, "%s", id);
    if (!restart) return 1;
    tournament_progress_restart(&c->progress);
    if (!tournament_progress_save(id, &c->progress)) port_log("tournament: the progress was not saved\n");
    return 0;
}

int tournament_cards_cup(const TournamentCards *c) { return c->n > 0 && !c->entry[c->at].original; }

const char *tournament_cards_id(const TournamentCards *c) { return tournament_cards_cup(c) ? c->entry[c->at].id : ""; }

const char *tournament_cards_name(const TournamentCards *c)
{
    static const char *const CLASSES[3] = { "Class A", "Class B", "Class C" };
    if (c->n == 0) return "";
    return tournament_cards_cup(c) ? c->ini.name : CLASSES[c->entry[c->at].cls];
}

int tournament_cards_tracks(const TournamentCards *c, int lost_vegas, int out[TOURNAMENT_ENTRY_TRACKS])
{
    return c->n > 0 ? tournament_pick_tracks(&c->entry[c->at], &c->ini, &c->progress, lost_vegas, out) : 0;
}

int tournament_cards_car(const TournamentCards *c, const Edition *edition, int car, int direction)
{
    return c->n > 0 ? tournament_pick_car(&c->entry[c->at], &c->ini, &c->progress, edition, car, direction) : car;
}

const TournamentRace *tournament_cards_race(const TournamentCards *c, int track)
{
    for (int i = 0; tournament_cards_cup(c) && i < c->ini.races; i++)
        if (stock_track_of_id(c->ini.race[i].track) == track) return &c->ini.race[i];
    return NULL;
}

int tournament_cards_number(const TournamentCards *c, int track)
{
    const TournamentRace *const r = tournament_cards_race(c, track);
    if (r == NULL) return 0;
    for (int i = 0; i < c->progress.done; i++)
        if (strcmp(c->progress.track[i], r->track) == 0) return i + 1;
    return c->progress.done < c->ini.races ? c->progress.done + 1 : c->ini.races;
}

int tournament_cards_conditions(const TournamentCards *c, int track, int *time, int *weather)
{
    const TournamentRace *const r = tournament_cards_race(c, track);
    if (r == NULL) return 0;
    const int own = c->ini.conditions_free && c->chosen.set && c->chosen.track == track && strcmp(c->chosen.id, tournament_cards_id(c)) == 0;
    *time = own ? c->chosen.time : (int)r->time, *weather = own ? c->chosen.weather : (int)r->weather;
    return 1;
}

void tournament_cards_choose(TournamentCards *c, int track, int time, int weather)
{
    if (tournament_cards_race(c, track) == NULL) return;
    snprintf(c->chosen.id, sizeof c->chosen.id, "%s", tournament_cards_id(c));
    c->chosen.set = 1, c->chosen.track = track, c->chosen.time = time, c->chosen.weather = weather;
}

int tournament_cards_ran(const TournamentCards *c, int track)
{
    const TournamentRace *const r = tournament_cards_race(c, track);
    return r != NULL && c->progress.done < c->ini.races && tournament_progress_ran(&c->progress, r->track);
}
