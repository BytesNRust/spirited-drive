/* An added car with dash_from has that car's digital speed: cockpit_load reads the num shapes for the dashboard's model, not the car's own number. */
#include "formats/car_piece.h"
#include "game/race/car_registry.h"
#include "game/race/car_struct.h"
#include "game/race/cockpit.h"

#include "test.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { ZR1 = 3, SHAPES = 64, SHAPE_BYTES = 16 };

static uint8_t bank[0x10 + SHAPES * (8 + SHAPE_BYTES) + 0x300 + 0x10];

/* a bank holding every name find_shapes asks for; the shapes are blank */
static size_t make_bank(void)
{
    static const char *const names[] = { "!pal", "dash", "tach", "sped", "smlt", "smdk", "bglt", "bgdk", "gate", "gbak", "wstr", "wl06", "wl14",
        "wl22", "wl32", "wl45", "wr06", "wr14", "wr22", "wr32", "wr45", "num0", "num1", "num2", "num3", "num4", "num5", "num6", "num7", "num8", "num9", "numb" };
    const size_t n = sizeof names / sizeof names[0], data = 0x10 + 8 * n;
    bank[8] = (uint8_t)n;
    for (size_t i = 0; i < n; i++) {
        uint8_t *e = bank + 0x10 + 8 * i;
        const size_t at = data + i * SHAPE_BYTES;
        memcpy(e, names[i], 4);
        e[4] = (uint8_t)at, e[5] = (uint8_t)(at >> 8);
    }
    return sizeof bank;
}

static int load(int32_t car_number, Cockpit *c)
{
    static Car car;
    static CockpitWorld world;
    static HudState hud;
    static RaceState race;
    int32_t camera = 0;
    memset(&car, 0, sizeof car), memset(c, 0, sizeof *c);
    car.model = car_number;
    race.cars[race_slot(race.player)] = &car;
    return cockpit_load(c, &world, &hud, &race, &camera, bank, make_bank(), NULL, "X", 1, 0);
}

int main(void)
{
    static Cockpit c;
    car_registry_clear();
    CarPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "digits");
    snprintf(p.stem, sizeof p.stem, "DIGITS");
    p.ai = (CarAiTuning){ CAR_AI_PACE_MIN, CAR_AI_COAST_DEFAULT }, p.dash_model = ZR1;
    char why[160];
    const int added = car_registry_add(&p, why, sizeof why);
    CHECK(added >= 0);
    CHECK_EQ_INT(load(ZR1, &c), 0);
    CHECK_EQ_INT(c.digits_on, 1);
    CHECK_EQ_INT(load(added, &c), 0);
    CHECK_EQ_INT(c.digits_on, 1);
    CHECK(c.digits[0] != NULL);
    CHECK_EQ_INT(load(0, &c), 0);
    CHECK_EQ_INT(c.digits_on, 0);
    car_registry_clear();
    return TEST_REPORT();
}
