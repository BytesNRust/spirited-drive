/* The pop-up headlights drawn on a race's car (car_popup_of.h). */
#include "game/sys/car_popup_of.h"

#include "game/race/car_registry.h"
#include "game/sys/car_pieces.h"
#include "game/sys/data_path.h"
#include "game/sys/mod_set.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"

#include <stdio.h>

enum { CACHED = 64 };

static struct { int car, have; uint32_t generation; int has; CarPopup popup; } cache[CACHED];

static int from_file(const char *stem, CarPopup *out)
{
    char name[64], found[DATA_PATH_CANDIDATES][DATA_PATH_MAX];
    snprintf(name, sizeof name, "car_popup/%s.txt", stem);
    (void)data_path_candidates(name, found);
    for (int i = 0; i < DATA_PATH_CANDIDATES; i++) {
        if (found[i][0] == '\0' || !data_path_exists(found[i])) continue;
        FILE *const f = fopen(found[i], "rb");
        if (f == NULL) continue;
        char text[CAR_POPUP_FILE_MAX];
        const size_t n = fread(text, 1, sizeof text, f);
        fclose(f);
        if (car_popup_file(text, n, out)) return 1;
        port_log("car popup: %s has no popup= line it can read\n", found[i]);
    }
    return 0;
}

static int read_for(int car, CarPopup *out)
{
    if (car_registry_is_added(car)) {
        CarPieceCard card;
        if (!car_pieces_card(car, &card) || card.info.popup[0] == '\0') return 0;
        if (car_popup_parse(card.info.popup, out)) return 1;
        port_log("car popup: %s: popup=%s is not read\n", card.info.id, card.info.popup);
        return 0;
    }
    const char *const stem = car_registry_stem(car);
    return stem != NULL && from_file(stem, out);
}

const CarPopup *car_popup_of(int car)
{
    if (!car_registry_is_added(car) && port_settings_load().profile != PROFILE_RESTOMOD) return NULL;   /* the CD's car looks as the CD's in Stock and Restored */
    const uint32_t generation = mod_set_generation();
    const int i = (int)((unsigned)car % CACHED);
    if (!cache[i].have || cache[i].car != car || cache[i].generation != generation) {
        cache[i].has = read_for(car, &cache[i].popup);
        cache[i].car = car, cache[i].generation = generation, cache[i].have = 1;
    }
    return cache[i].has ? &cache[i].popup : NULL;
}
