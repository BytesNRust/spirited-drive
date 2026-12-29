/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See tournaments_model.h. */
#include "launcher/tournaments_model.h"

#include "formats/card_art.h"
#include "formats/png.h"
#include "formats/stock_content.h"
#include "game/platform/platform.h"
#include "game/sys/port_log.h"
#include "game/sys/tournament_file.h"
#include "game/sys/tournament_store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CD_CARS = 8, STOCK_CARS = STOCK_CAR_WARRIOR + 1 };

static int refuse(TournamentsModel *m, const char *why)
{
    snprintf(m->why, sizeof m->why, "%s", why);
    return 0;
}

/* the shown tournament read; one that cannot be read has no race */
static void show(TournamentsModel *m)
{
    m->made[0] = '\0';
    char why[TOURNAMENTS_WHY_MAX];
    if (!tournament_load(m->list[m->selected].id, &m->tournament, why, sizeof why)) refuse(m, why);
}

/* the list read again, with the tournament `id` shown (the first when it is not there) */
static void read_list(TournamentsModel *m, const char *id)
{
    static char ids[TOURNAMENTS_MAX][MOD_INI_ID_MAX + 1];
    static TournamentIni t;
    char why[TOURNAMENTS_WHY_MAX];
    const int n = tournament_list(ids, TOURNAMENTS_MAX);
    m->count = 0, m->selected = 0;
    m->revision++;
    for (int i = 0; i < n; i++) {
        TournamentsEntry *const entry = &m->list[m->count];
        snprintf(entry->id, sizeof entry->id, "%s", ids[i]);
        /* one that cannot be read is listed by its id, so it can be deleted */
        snprintf(entry->name, sizeof entry->name, "%s", tournament_load(ids[i], &t, why, sizeof why) ? t.name : ids[i]);
        entry->ours = tournament_is_ours(ids[i]);
        if (strcmp(ids[i], id) == 0) m->selected = m->count;
        m->count++;
    }
    show(m);
}

void tournaments_model_load(TournamentsModel *m)
{
    char id[MOD_INI_ID_MAX + 1] = "";
    if (m->selected < m->count) snprintf(id, sizeof id, "%s", m->list[m->selected].id);
    m->why[0] = '\0';
    read_list(m, id);
}

void tournaments_model_select(TournamentsModel *m, int index)
{
    if (index < 0 || index >= m->count) return;
    m->selected = index, m->why[0] = '\0';
    show(m);
}

int tournaments_model_car_on(const TournamentsModel *m, int car)
{
    return m->tournament.races > 0 && tournament_car_eligible(&m->tournament, car);
}

int tournaments_model_race_of(const TournamentsModel *m, int track)
{
    const char *const id = stock_track_id(track);
    for (int i = 0; id != NULL && i < m->tournament.races; i++)
        if (strcmp(m->tournament.race[i].track, id) == 0) return i;
    return -1;
}

/* `stem`, or `stem` with the first number that no tournament has, cut to fit a name */
static void free_name(const TournamentsModel *m, const char *stem, char out[TOURNAMENT_NAME_MAX + 1])
{
    for (int n = 1; n <= TOURNAMENTS_MAX; n++) {
        char tail[8] = "";
        if (n > 1) snprintf(tail, sizeof tail, " %d", n);
        snprintf(out, TOURNAMENT_NAME_MAX + 1, "%.*s%s", TOURNAMENT_NAME_MAX - (int)strlen(tail), stem, tail);
        int taken = 0;
        for (int i = 0; i < m->count; i++) taken |= strcmp(m->list[i].name, out) == 0;
        if (!taken) return;
    }
}

/* `t` under a new id and a free name from `stem`, and shown */
static int add(TournamentsModel *m, TournamentIni *t, const char *stem)
{
    char id[MOD_INI_ID_MAX + 1];
    if (m->count >= TOURNAMENTS_MAX) return refuse(m, "There is no room for more tournaments");
    free_name(m, stem, t->name);
    tournament_store_new_id(t->name, id);
    if (!tournament_store_save(id, t, m->why, sizeof m->why)) return 0;
    read_list(m, id);
    return 1;
}

int tournaments_model_new(TournamentsModel *m)
{
    static TournamentIni t;
    memset(&t, 0, sizeof t);
    t.races = 1;
    snprintf(t.race[0].track, sizeof t.race[0].track, "%s", stock_track_id(stock_track_of_id("rusty")));
    m->why[0] = '\0';
    return add(m, &t, "Tournament");
}

/* the pictures of the game's own (data/tournament_cards), embedded */
static const uint8_t CARD_CIRCUIT_MASTERS[] = {
#include "card_circuit-masters.inc"
};
static const uint8_t CARD_MIDNIGHT_CUP[] = {
#include "card_midnight-cup.inc"
};
static const uint8_t CARD_DUST_DEVIL_RALLY[] = {
#include "card_dust-devil-rally.inc"
};

static const struct {
    const char *id;
    const uint8_t *png;
    size_t size;
} OUR_CARDS[] = {
    { "circuit-masters", CARD_CIRCUIT_MASTERS, sizeof CARD_CIRCUIT_MASTERS },
    { "midnight-cup", CARD_MIDNIGHT_CUP, sizeof CARD_MIDNIGHT_CUP },
    { "dust-devil-rally", CARD_DUST_DEVIL_RALLY, sizeof CARD_DUST_DEVIL_RALLY },
};

static uint8_t *copy_of(const uint8_t *from, size_t n, size_t *size)
{
    uint8_t *const out = malloc(n);
    if (out == NULL) return NULL;
    memcpy(out, from, n);
    *size = n;
    return out;
}

uint8_t *tournaments_model_picture(const TournamentsModel *m, size_t *size)
{
    *size = 0;
    if (m->selected >= m->count) return NULL;
    const TournamentsEntry *const entry = &m->list[m->selected];
    if (entry->ours) {
        for (size_t i = 0; i < sizeof OUR_CARDS / sizeof OUR_CARDS[0]; i++)
            if (strcmp(entry->id, OUR_CARDS[i].id) == 0) return copy_of(OUR_CARDS[i].png, OUR_CARDS[i].size, size);
        return NULL;
    }
    char rel[sizeof entry->id + 32];
    snprintf(rel, sizeof rel, "tournaments/%s.png", entry->id);
    size_t n = 0;
    uint8_t *const file = platform_user_read_file_at(rel, &n);
    if (file == NULL) return NULL;
    uint8_t *const out = n <= CARD_ART_MAX ? copy_of(file, n, size) : NULL;
    platform_free_file(file);
    return out;
}

int tournaments_model_export(TournamentsModel *m, const char *id, const char *version, const char *author)
{
    m->why[0] = '\0', m->made[0] = '\0';
    if (m->selected >= m->count || m->list[m->selected].ours) return refuse(m, "The game's own tournaments are the game's: duplicate it first");
    const ModExportCard card = { id, version, author };
    return mod_export(MOD_TYPE_TOURNAMENT, m->list[m->selected].id, &card, m->made, m->why, sizeof m->why);
}

int tournaments_model_duplicate(TournamentsModel *m)
{
    static TournamentIni t;
    m->why[0] = '\0';
    if (m->tournament.races == 0) return refuse(m, "That tournament cannot be read");
    t = m->tournament;
    size_t size = 0;
    uint8_t *const png = tournaments_model_picture(m, &size);   /* the copy takes the picture along */
    const int ok = add(m, &t, m->list[m->selected].name);
    if (ok && png != NULL && !tournament_store_save_art(m->list[m->selected].id, png, size, m->why, sizeof m->why))
        port_log("tournaments_model: the copy has no picture: %s\n", m->why);
    free(png);
    return ok;
}

int tournaments_model_delete(TournamentsModel *m)
{
    m->why[0] = '\0';
    if (!tournament_store_delete(m->list[m->selected].id, m->why, sizeof m->why)) return 0;
    read_list(m, "");
    return 1;
}

/* a copy of the shown one to change into `t`; 0 when it is not the player's to change */
static int editing(TournamentsModel *m, TournamentIni *t)
{
    m->why[0] = '\0';
    if (m->list[m->selected].ours) return refuse(m, "The game's own tournaments cannot be changed: duplicate it first");
    if (m->tournament.races == 0) return refuse(m, "That tournament cannot be read");
    *t = m->tournament;
    return 1;
}

/* the changed tournament written, unless the game could not race it */
static int save(TournamentsModel *m, const TournamentIni *t)
{
    if (!tournament_playable(t, NULL, m->why, sizeof m->why)) return 0;
    if (!tournament_store_save(m->list[m->selected].id, t, m->why, sizeof m->why)) return 0;
    m->tournament = *t;
    snprintf(m->list[m->selected].name, sizeof m->list[m->selected].name, "%s", t->name);
    m->revision++;
    return 1;
}

int tournaments_model_rename(TournamentsModel *m, const char *name)
{
    static TournamentIni t;
    if (!editing(m, &t)) return 0;
    int printable = name[0] != '\0' && strlen(name) <= TOURNAMENT_NAME_MAX;
    for (const char *p = name; printable && *p != '\0'; p++) printable = (unsigned char)*p >= 0x20 && (unsigned char)*p <= 0x7e;
    if (!printable) return refuse(m, "A name is 1 to 24 characters of plain text");
    snprintf(t.name, sizeof t.name, "%s", name);
    return save(m, &t);
}

int tournaments_model_car(TournamentsModel *m, int car)
{
    static TournamentIni t, out;
    if (stock_car_id(car) == NULL || !editing(m, &t)) return 0;
    out = t, out.cars = 0;
    for (int i = 0; i < t.cars; i++)   /* an added car the file names stays */
        if (stock_car_of_id(t.car[i]) < 0) snprintf(out.car[out.cars++], sizeof out.car[0], "%s", t.car[i]);
    const int added = out.cars;
    int stock = 0, warrior = 0;
    for (int i = 0; i < STOCK_CARS && out.cars < TOURNAMENT_CARS_MAX; i++) {
        if (tournament_car_eligible(&t, i) == (i == car)) continue;
        snprintf(out.car[out.cars++], sizeof out.car[0], "%s", stock_car_id(i));
        stock++, warrior |= i == STOCK_CAR_WARRIOR;
    }
    if (stock + added == 0) return refuse(m, "A tournament needs at least one car");
    if (added == 0 && stock == CD_CARS && !warrior) out.cars = 0;   /* any car */
    return save(m, &out);
}

int tournaments_model_track(TournamentsModel *m, int track)
{
    static TournamentIni t;
    if (stock_track_id(track) == NULL || !editing(m, &t)) return 0;
    const int at = tournaments_model_race_of(m, track);
    if (at >= 0) {
        if (t.races == 1) return refuse(m, "A tournament needs at least one race");
        memmove(&t.race[at], &t.race[at + 1], (size_t)(t.races - at - 1) * sizeof t.race[0]);
        memset(&t.race[--t.races], 0, sizeof t.race[0]);
    } else {
        if (t.races == TOURNAMENT_RACES_MAX) return refuse(m, "There is no room for more races");
        memset(&t.race[t.races], 0, sizeof t.race[0]);
        snprintf(t.race[t.races++].track, sizeof t.race[0].track, "%s", stock_track_id(track));
    }
    return save(m, &t);
}

/* a copy of the shown one to change and its race `race`, NULL when there is none */
static TournamentRace *race_of(TournamentsModel *m, TournamentIni *t, int race)
{
    return editing(m, t) && race >= 0 && race < t->races ? &t->race[race] : NULL;
}

int tournaments_model_move(TournamentsModel *m, int race, int step)
{
    static TournamentIni t;
    const int to = race + step;
    if (race_of(m, &t, race) == NULL || (step != -1 && step != 1) || to < 0 || to >= t.races) return 0;
    const TournamentRace moved = t.race[race];
    t.race[race] = t.race[to], t.race[to] = moved;
    return save(m, &t);
}

int tournaments_model_time(TournamentsModel *m, int race, int step)
{
    static TournamentIni t;
    TournamentRace *const r = race_of(m, &t, race);
    if (r == NULL) return 0;
    r->time = (TournamentTime)(((int)r->time + (step < 0 ? 3 : 1)) % 4);
    return save(m, &t);
}

int tournaments_model_weather(TournamentsModel *m, int race, int step)
{
    static TournamentIni t;
    TournamentRace *const r = race_of(m, &t, race);
    if (r == NULL) return 0;
    r->weather = (TournamentWeather)(((int)r->weather + (step < 0 ? 3 : 1)) % 4);
    return save(m, &t);
}

int tournaments_model_laps(TournamentsModel *m, int race, int step)
{
    static TournamentIni t;
    TournamentRace *const r = race_of(m, &t, race);
    if (r == NULL) return 0;
    const int laps = tournament_race_laps(r);
    if (laps == 0) return refuse(m, "Only a circuit has laps");
    if (laps + step < 1 || laps + step > TOURNAMENT_LAPS_MAX) return 0;
    r->laps = laps + step;
    return save(m, &t);
}

int tournaments_model_variant(TournamentsModel *m, int race, TournamentsVariant variant)
{
    static TournamentIni t;
    TournamentRace *const r = race_of(m, &t, race);
    if (r == NULL) return 0;
    int *const on = variant == TOURNAMENTS_MIRROR ? &r->mirror : variant == TOURNAMENTS_REVERSE ? &r->reverse : &r->rally;
    *on = !*on;
    return save(m, &t);
}

int tournaments_model_rule(TournamentsModel *m, TournamentsRule rule)
{
    static TournamentIni t;
    if (!editing(m, &t)) return 0;
    int *const on = rule == TOURNAMENTS_ORDER ? &t.order_fixed : rule == TOURNAMENTS_CAR_CHANGE ? &t.car_locked : &t.conditions_free;
    *on = !*on;
    return save(m, &t);
}

int tournaments_model_has_picture(const TournamentsModel *m)
{
    if (m->selected >= m->count || m->list[m->selected].ours) return 0;
    size_t size = 0;
    uint8_t *const png = tournaments_model_picture(m, &size);
    free(png);
    return png != NULL;
}

int tournaments_model_set_picture(TournamentsModel *m, const uint8_t *rgba)
{
    uint8_t *png = NULL;
    size_t size = 0;
    m->why[0] = '\0';
    if (png_write_rgba(rgba, CARD_ART_W, CARD_ART_H, &png, &size) != PNG_OK) return refuse(m, "That picture cannot be used as a card");
    const int ok = tournament_store_save_art(m->list[m->selected].id, png, size, m->why, sizeof m->why);
    png_free(png);
    if (ok) m->revision++;
    return ok;
}

int tournaments_model_default_picture(TournamentsModel *m)
{
    m->why[0] = '\0';
    if (!tournament_store_remove_art(m->list[m->selected].id, m->why, sizeof m->why)) return 0;
    m->revision++;
    return 1;
}
