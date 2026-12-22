/* port: see tournament_pick.h. */
#include "game/frontend/tournament_pick.h"

#include "formats/stock_content.h"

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
        if (over || (next >= 0 ? i == next : !tournament_progress_ran(p, t->race[i].track))) out[n++] = track;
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
