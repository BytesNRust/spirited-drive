/* The exhaust pipes of a race's car (car_pipes_of.h). */
#include "game/sys/car_pipes_of.h"

#include "game/race/car_registry.h"
#include "game/sys/car_pieces.h"
#include "game/sys/data_path.h"
#include "game/sys/mod_set.h"
#include "game/sys/port_log.h"

#include <stdio.h>

enum { CACHED = 64 };

static struct { int car, have; uint32_t generation; CarPipes pipes; } cache[CACHED];

static int from_file(const char *stem, CarPipes *out)
{
    char name[64], found[DATA_PATH_CANDIDATES][DATA_PATH_MAX];
    snprintf(name, sizeof name, "car_pipes/%s.txt", stem);
    (void)data_path_candidates(name, found);
    for (int i = 0; i < DATA_PATH_CANDIDATES; i++) {
        if (found[i][0] == '\0' || !data_path_exists(found[i])) continue;
        FILE *const f = fopen(found[i], "rb");
        if (f == NULL) continue;
        char text[CAR_PIPES_FILE_MAX];
        const size_t n = fread(text, 1, sizeof text, f);
        fclose(f);
        if (car_pipes_file(text, n, out)) return 1;
        port_log("car pipes: %s has no pipes= line it can read\n", found[i]);
    }
    return 0;
}

static CarPipes read_for(int car)
{
    CarPipes p = car_pipes_default();
    if (car_registry_is_added(car)) {
        CarPieceCard card;
        if (car_pieces_card(car, &card) && card.info.pipes[0] != '\0' && !car_pipes_parse(card.info.pipes, &p))
            port_log("car pipes: %s: pipes=%s is not read\n", card.info.id, card.info.pipes);
    } else {
        const char *const stem = car_registry_stem(car);
        if (stem != NULL) (void)from_file(stem, &p);
    }
    return p;
}

const CarPipes *car_pipes_of(int car)
{
    const int i = (car >= 0 ? car : 0) % CACHED;
    const uint32_t generation = mod_set_generation();
    if (!cache[i].have || cache[i].car != car || cache[i].generation != generation) {
        cache[i].pipes = read_for(car);
        cache[i].car = car, cache[i].generation = generation, cache[i].have = 1;
    }
    return &cache[i].pipes;
}
