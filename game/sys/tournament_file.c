/* port: see tournament_file.h. */
#include "game/sys/tournament_file.h"

#include "formats/mod_ini.h"
#include "formats/stock_content.h"
#include "game/platform/platform.h"
#include "game/sys/edition_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CARS = 8, CIRCUIT = 3, VEGAS = 8, HIDDEN = 9, SHORT_FIRST = 4, SHORT_LAPS = 6, LONG_LAPS = 8, REL_MAX = MOD_INI_ID_MAX + 48 };

/* the game's own, written as a player's file is */
static const struct {
    const char *id, *text;
    int series;   /* port (BYTES-728): a class series, listed with the '26 Series alone (TNFS_SERIES) */
} OWN[] = {
    { "circuit-masters", "name=Circuit Masters\norder=fixed\nrace=rusty time=dusk laps=8\nrace=autumn reverse laps=6\nrace=burnt mirror laps=6\n"
                         "race=vertigo weather=fog laps=6\nrace=transtropolis laps=6\n", 0 },
    { "dust-devil-rally", "name=Dust Devil Rally\nrace=rusty rally laps=8\nrace=autumn rally laps=6\nrace=burnt rally laps=6\n"
                          "race=vertigo rally laps=6\nrace=transtropolis rally laps=6\n", 0 },
    { "midnight-cup", "name=Midnight Cup\nrace=city time=night\nrace=coastal time=night\nrace=transtropolis time=night laps=6\n", 0 },
    /* the original's classes as ordinary series: each class's tracks and cars, Lost Vegas in A's */
    { "class-c-series", "name=Rising Sun Cup\ncars=rx7,nsx,supra\nrace=city time=dusk\nrace=rusty\n", 1 },
    { "class-b-series", "name=GT Cup\ncars=911,zr1,viper\nrace=coastal\nrace=autumn weather=rain\nrace=burnt time=dusk\n", 1 },
    { "class-a-series", "name=Exotics Cup\ncars=512tr,diablo\nrace=alpine time=dawn\nrace=vertigo weather=storm\nrace=transtropolis\nrace=vegas time=night\n", 1 },
};
enum { OWN_COUNT = sizeof OWN / sizeof OWN[0] };

static int own_of(const char *id)
{
    for (int i = 0; i < OWN_COUNT; i++)
        if (strcmp(OWN[i].id, id) == 0) return i;
    return -1;
}

int tournament_is_ours(const char *id) { return own_of(id) >= 0; }

int tournament_load(const char *id, TournamentIni *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    if (why_cap > 0) why[0] = '\0';
    if (!mod_ini_id_ok(id)) return snprintf(why, why_cap, "not a tournament's id"), 0;
    const int own = own_of(id);
    if (own >= 0) return tournament_ini_parse((const uint8_t *)OWN[own].text, strlen(OWN[own].text), out, why, why_cap);
    char rel[REL_MAX];
    snprintf(rel, sizeof rel, "tournaments/%s.ini", id);
    size_t size = 0;
    uint8_t *data = platform_user_read_file_at(rel, &size);
    char mod[REL_MAX];
    if (data == NULL && edition_mod_recipe(id, MOD_TYPE_TOURNAMENT, mod, sizeof mod)) data = platform_user_read_file_at(mod, &size);
    if (data == NULL) return snprintf(why, why_cap, "%s is not there", rel), 0;
    const int ok = tournament_ini_parse(data, size, out, why, why_cap);
    platform_free_file(data);
    return ok;
}

static int by_name(const void *a, const void *b) { return strcmp(a, b); }

int tournament_list(char ids[][MOD_INI_ID_MAX + 1], int cap)
{
    int n = 0;
    const int series = getenv("TNFS_SERIES") != NULL;
    for (int i = 0; i < OWN_COUNT && n < cap; i++)
        if (series || !OWN[i].series) strcpy(ids[n++], OWN[i].id);
    char dir[1024];
    if (!platform_user_dir(dir, sizeof dir) || strlen(dir) + sizeof "tournaments" >= sizeof dir) return n;
    strcat(dir, "tournaments");
    const int first = n;
    int mods = 0;
    char **installed = edition_mods_on() ? platform_user_list_dirs("mods", &mods) : NULL;
    for (int i = 0; i < mods && n < cap; i++) {   /* port (BYTES-685): the installed tournament mods, one hidden by the player's file once */
        char rel[REL_MAX];
        if (own_of(installed[i]) >= 0 || !edition_mod_recipe(installed[i], MOD_TYPE_TOURNAMENT, NULL, 0)) continue;
        snprintf(rel, sizeof rel, "tournaments/%s.ini", installed[i]);
        if (!platform_user_exists(rel)) strcpy(ids[n++], installed[i]);
    }
    platform_free_names(installed);
    int count = 0;
    char **names = platform_list_files(dir, "*.ini", &count);
    for (int i = 0; i < count && n < cap; i++) {
        const size_t len = strlen(names[i]);
        if (len <= 4 || len - 4 > MOD_INI_ID_MAX || strcmp(names[i] + len - 4, ".ini") != 0) continue;   /* (the pattern ignores case) */
        char id[MOD_INI_ID_MAX + 1], rel[REL_MAX];
        memcpy(id, names[i], len - 4), id[len - 4] = '\0';
        snprintf(rel, sizeof rel, "tournaments/%s", names[i]);
        if (!mod_ini_id_ok(id) || own_of(id) >= 0 || platform_user_is_dir(rel)) continue;
        strcpy(ids[n++], id);
    }
    platform_free_names(names);
    qsort(ids + first, (size_t)(n - first), sizeof ids[0], by_name);
    return n;
}

/* 1 when `id` is one of the `n` ids of an edition's list */
static int listed(const char (*list)[MOD_INI_ID_MAX + 1], int n, const char *id)
{
    for (int i = 0; i < n; i++)
        if (strcmp(list[i], id) == 0) return 1;
    return 0;
}

int tournament_race_laps(const TournamentRace *r)
{
    const int track = stock_track_of_id(r->track);
    if (track < CIRCUIT) return 0;
    if (r->laps != 0) return r->laps;
    return track >= SHORT_FIRST && track < VEGAS ? SHORT_LAPS : LONG_LAPS;   /* race_settings.c's middle race, the original tournament's */
}

int tournament_car_eligible(const TournamentIni *t, int car)
{
    const char *const id = stock_car_id(car);
    if (id == NULL) return 0;
    return t->cars == 0 ? car < CARS : listed(t->car, t->cars, id);   /* the Warrior only when named */
}

int tournament_playable(const TournamentIni *t, const Edition *edition, char *why, size_t why_cap)
{
    if (why_cap > 0) why[0] = '\0';
    for (int i = 0; i < t->races; i++) {
        const TournamentRace *const r = &t->race[i];
        const int track = stock_track_of_id(r->track);
        if (track < 0 || track >= HIDDEN || (edition != NULL && !listed(edition->track, edition->tracks, r->track)))
            return snprintf(why, why_cap, "the track %s is not there", r->track), 0;
        const int circuit = track >= CIRCUIT;
        if ((!circuit && (r->laps != 0 || r->reverse)) || (track == VEGAS && (r->mirror || r->rally || r->reverse)))
            return snprintf(why, why_cap, "the track %s does not take its conditions", r->track), 0;
    }
    for (int car = 0; car <= STOCK_CAR_WARRIOR; car++)
        if (tournament_car_eligible(t, car) && (edition == NULL || listed(edition->car, edition->cars, stock_car_id(car)))) return 1;
    return snprintf(why, why_cap, "no car that may enter it is there"), 0;
}
