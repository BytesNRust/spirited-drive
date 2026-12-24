#include "game/race/police_look.h"

#include "game/race/car_registry.h"

#include <string.h>

/* a number from the race's seed and the slot, apart from the race's own generator, which it must not move */
static uint32_t mix(uint32_t seed, int slot)
{
    uint32_t h = (seed ^ ((uint32_t)slot * 0x9e3779b9u)) * 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    return h ^ (h >> 16);
}

/* whether `id` is one of `list`'s, ids after commas */
static int named(const char *list, const char *id)
{
    const size_t length = strlen(id);
    for (const char *at = list; *at != '\0';) {
        const size_t n = strcspn(at, ",");
        if (n == length && memcmp(at, id, n) == 0) return 1;
        at += n;
        if (*at == ',') at++;
    }
    return 0;
}

int police_look_car(const char *choice, const char *track, uint32_t seed, int slot)
{
    const int random = strcmp(choice, POLICE_LOOK_RANDOM) == 0;
    if (!random && choice[0] != '\0') {
        const int car = car_registry_find(choice);
        return car >= 0 && car_registry_police(car) ? car : -1;
    }
    int16_t cars[POLICE_LOOK_MAX];
    const int count = car_registry_cars(cars, POLICE_LOOK_MAX);
    int police = 0;
    for (int i = 0; i < count; i++)
        if (car_registry_police(cars[i]) && (random || named(track, car_registry_piece(cars[i])->id))) cars[police++] = cars[i];
    return police > 0 ? cars[mix(seed, slot) % (uint32_t)police] : -1;
}
