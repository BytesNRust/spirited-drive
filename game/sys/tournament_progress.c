/* port: see tournament_progress.h. */
#include "game/sys/tournament_progress.h"

#include "formats/stock_content.h"
#include "game/platform/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { REL_MAX = MOD_INI_ID_MAX + 48, POINTS_MAX = 9999 };

#define DIR_REL "tournaments/progress"

static TournamentProgress start(void)
{
    TournamentProgress p;
    memset(&p, 0, sizeof p);
    p.car = -1;
    return p;
}

int tournament_progress_ran(const TournamentProgress *p, const char *track)
{
    for (int i = 0; i < p->done; i++)
        if (strcmp(p->track[i], track) == 0) return 1;
    return 0;
}

/* a decimal number 0..`max` at `*s`, moved past it; -1 when there is none */
static int number(const char **s, int max)
{
    int n = 0;
    const char *p = *s;
    if (*p < '0' || *p > '9') return -1;
    for (; *p >= '0' && *p <= '9'; p++) {
        n = n * 10 + (*p - '0');
        if (n > max) return -1;
    }
    *s = p;
    return n;
}

/* one line of the file into `p`; 0 when it is not one this file writes */
static int take_line(char *line, TournamentProgress *p)
{
    char *const eq = strchr(line, '=');
    if (eq == NULL) return 0;
    *eq = '\0';
    const char *v = eq + 1;
    if (strcmp(line, "done") == 0) {
        while (*v != '\0') {
            const size_t n = strcspn(v, ",");
            char id[MOD_INI_ID_MAX + 1];
            if (n == 0 || n > MOD_INI_ID_MAX || p->done == TOURNAMENT_RACES_MAX) return 0;
            memcpy(id, v, n), id[n] = '\0';
            if (!mod_ini_id_ok(id) || tournament_progress_ran(p, id)) return 0;
            strcpy(p->track[p->done++], id);
            v += n + (v[n] == ',');
        }
        return 1;
    }
    if (strcmp(line, "points") == 0) {
        for (int i = 0; i < TOURNAMENT_RACERS; i++) {
            if (i > 0 && *v++ != ',') return 0;
            if ((p->points[i] = number(&v, POINTS_MAX)) < 0) return 0;
        }
        return *v == '\0';
    }
    if (strcmp(line, "car") == 0) return (p->car = stock_car_of_id(v)) >= 0;
    if (strcmp(line, "best") == 0) return (p->best = number(&v, TOURNAMENT_RACERS)) >= 0 && *v == '\0';
    return 1;   /* a key of a later version */
}

int tournament_progress_parse(const char *text, size_t size, TournamentProgress *p)
{
    char copy[TOURNAMENT_PROGRESS_TEXT_MAX + 1];
    *p = start();
    int ok = size <= TOURNAMENT_PROGRESS_TEXT_MAX && memchr(text, '\0', size) == NULL;
    if (ok) memcpy(copy, text, size), copy[size] = '\0';
    for (char *line = copy; ok && *line != '\0';) {
        char *const end = line + strcspn(line, "\n");
        char *const next = *end != '\0' ? end + 1 : end;
        *end = '\0';
        if (end > line && end[-1] == '\r') end[-1] = '\0';
        if (*line != '\0') ok = take_line(line, p);
        line = next;
    }
    if (!ok) *p = start();
    return ok;
}

size_t tournament_progress_text(const TournamentProgress *p, char text[TOURNAMENT_PROGRESS_TEXT_MAX])
{
    const size_t max = TOURNAMENT_PROGRESS_TEXT_MAX;
    int at = snprintf(text, max, "done=");
    for (int i = 0; i < p->done; i++) at += snprintf(text + at, max - (size_t)at, "%s%s", i > 0 ? "," : "", p->track[i]);
    at += snprintf(text + at, max - (size_t)at, "\npoints=");
    for (int i = 0; i < TOURNAMENT_RACERS; i++) at += snprintf(text + at, max - (size_t)at, "%s%d", i > 0 ? "," : "", p->points[i]);
    at += snprintf(text + at, max - (size_t)at, "\n");
    if (p->car >= 0 && stock_car_id(p->car) != NULL) at += snprintf(text + at, max - (size_t)at, "car=%s\n", stock_car_id(p->car));
    at += snprintf(text + at, max - (size_t)at, "best=%d\n", p->best);
    return (size_t)at;
}

TournamentProgress tournament_progress_load(const char *id)
{
    if (!mod_ini_id_ok(id)) return start();
    char rel[REL_MAX];
    snprintf(rel, sizeof rel, DIR_REL "/%s.ini", id);
    size_t size = 0;
    uint8_t *data = platform_user_read_file_at(rel, &size);
    if (data == NULL) return start();
    TournamentProgress p;
    tournament_progress_parse((const char *)data, size, &p);
    platform_free_file(data);
    return p;
}

int tournament_progress_save(const char *id, const TournamentProgress *p)
{
    if (!mod_ini_id_ok(id)) return 0;
    char text[TOURNAMENT_PROGRESS_TEXT_MAX];
    const size_t size = tournament_progress_text(p, text);
    char rel[REL_MAX];
    snprintf(rel, sizeof rel, DIR_REL "/%s.ini", id);
    return platform_user_mkdirs(DIR_REL) && platform_user_write_file_at(rel, (const uint8_t *)text, size);
}

int tournament_progress_next(const TournamentProgress *p, const TournamentIni *t)
{
    return t->order_fixed && p->done < t->races ? p->done : -1;
}

int tournament_progress_place(const TournamentProgress *p)
{
    int place = 1;
    for (int i = 1; i < TOURNAMENT_RACERS; i++) place += p->points[i] > p->points[0];
    return place;
}

int tournament_progress_race(TournamentProgress *p, const TournamentIni *t, const char *track, int car,
                             const int16_t points[TOURNAMENT_RACERS])
{
    int race = -1;
    for (int i = 0; i < t->races; i++)
        if (strcmp(t->race[i].track, track) == 0) race = i;
    const int next = tournament_progress_next(p, t);
    if (race < 0 || p->done >= t->races || tournament_progress_ran(p, track) || (next >= 0 && race != next)) return 0;
    if (p->done == 0) p->car = car;
    strcpy(p->track[p->done++], track);
    for (int i = 0; i < TOURNAMENT_RACERS; i++) {
        const int sum = p->points[i] + points[i];
        p->points[i] = sum < 0 ? 0 : sum > POINTS_MAX ? POINTS_MAX : sum;
    }
    if (p->done < t->races) return 0;
    const int place = tournament_progress_place(p);
    if (p->best == 0 || place < p->best) p->best = place;
    return 1;
}

void tournament_progress_restart(TournamentProgress *p)
{
    const int best = p->best;
    *p = start();
    p->best = best;
}
