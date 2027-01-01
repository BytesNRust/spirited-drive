/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up car record over a made-up donor's records (formats/gt2_physics.h). */
#include "formats/gt2_physics.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void put(uint8_t *r, int at, int32_t v)
{
    for (int i = 0; i < 4; ++i) r[at + i] = (uint8_t)((uint32_t)v >> (8 * i));
}

static int32_t get(const uint8_t *r, int at)
{
    return (int32_t)((uint32_t)r[at] | (uint32_t)r[at + 1] << 8 | (uint32_t)r[at + 2] << 16 | (uint32_t)r[at + 3] << 24);
}

static uint8_t pbs[PBS_SIZE], pdn[PDN_SIZE];

/* a donor of 2000 kg (60 % in front), wheel_rpm 100 at final drive 2, curve factor 1, one gear with all its drive */
static void make_donor(void)
{
    memset(pbs, 0, sizeof pbs);
    memset(pdn, 0, sizeof pdn);
    put(pbs, 0x000, 1200 << 16), put(pbs, 0x004, 800 << 16), put(pbs, 0x008, 2000 << 16);
    put(pbs, 0x01c, 12345), put(pbs, 0x034, 1234), put(pbs, 0x054, 100 << 16), put(pbs, 0x05c, 2 << 16), put(pbs, 0x064, 1 << 16);
    put(pbs, 0x088, 51), put(pbs, 0x0ac, 6000), put(pbs, 0x0b0, 800), put(pbs, 0x0b4, 1000);
    for (int i = 0; i < 51; i++) put(pbs, 0x0b8 + 8 * i, 1), put(pbs, 0x0b8 + 8 * i + 4, 1000 + 200 * (i + 1));
    put(pdn, 0x014, 20 << 16);
    put(pbs, 0x058, 3), put(pbs, 0x070, 1 << 16), put(pbs, 0x2b8, 250);
    put(pdn, 0x1ac + 4 * 5, 50 << 16);
}

static Gt2Car make_car(void)
{
    Gt2Car c = { .code = "a-emn", .drive = GT2_DRIVE_FF, .mass_kg = 1000, .front_share = 0.6f, .wheelbase_m = 2.5f, .n_gears = 5,
                 .reverse = 2, .gears = { 3, 2, 1.5f, 1, 0.75f }, .final_drive = 4, .n_torque = 4, .rpm = { 1000, 3000, 5000, 7000 },
                 .torque_nm = { 100, 200, 200, 150 }, .redline_rpm = 7000, .power_ps = 200, .tire_radius_m = 0.3f };
    return c;
}

/* a refused car leaves the donor's records */
static void refused(Gt2Car car)
{
    ExchangeError err = { { 0 } };
    make_donor();
    CHECK(!gt2_physics_apply(&car, pbs, pdn, &err) && err.message[0] != '\0');
    CHECK(get(pbs, 0x008) == 2000 << 16 && pdn_i32(pdn, 0x014) == 20 << 16);
}

int main(void)
{
    ExchangeError err = { { 0 } };
    Gt2Car car = make_car();
    make_donor();
    CHECK(gt2_physics_apply(&car, pbs, pdn, &err));

    CHECK(abs(get(pbs, 0x000) - (600 << 16)) <= 2 && abs(get(pbs, 0x004) - (400 << 16)) <= 2 && get(pbs, 0x008) == 1000 << 16);
    CHECK(get(pbs, 0x018) == 1 << 16);   /* front drive */
    CHECK(get(pbs, 0x01c) == 12345 && get(pbs, 0x0b0) == 800 && get(pbs, 0x334) == 0);   /* the donor's */
    CHECK(get(pbs, 0x040) == 163840);
    CHECK(get(pbs, 0x058) == 7 && get(pbs, 0x05c) == 4 << 16);
    CHECK(get(pbs, 0x068) == -(2 << 16) && get(pbs, 0x070) == 3 << 16 && get(pbs, 0x080) == 49152);
    for (int g = 0; g < 5; g++) CHECK(get(pbs, 0x2b8 + 4 * g) == 250);   /* the donor's one gear's, for all */
    /* engine rpm per m/s through the final drive: 4 x 60 / (2 pi 0.3) */
    const double wheel_rpm = 4.0 * 60.0 / (2.0 * 3.14159265358979 * 0.3);
    CHECK(fabs(get(pbs, 0x054) - wheel_rpm * 65536) <= 16);
    CHECK(abs(get(pbs, 0x064) - (int)lround(65536 * (wheel_rpm / 4) / 50.0)) <= 2);
    /* the curve every 200 rpm from the middle of each bin, the end points held */
    CHECK(get(pbs, 0x0b8) == 105);   /* 1100 rpm */
    CHECK(get(pbs, 0x0b8 + 8 * 20) == 198);   /* 5100 rpm, a twentieth of the way down to 150 */
    CHECK(get(pbs, 0x0b8 + 8 * 50) == 150);
    CHECK(get(pbs, 0x0ac) == 7000);
    for (int slot = 3; slot < 7; slot++) CHECK(get(pbs, 0x288 + 4 * slot) == 6900);
    const float top = gt2_car_top_speed(&car);
    CHECK(fabs(get(pbs, 0x038) - (double)top * 65536) <= 16);
    CHECK(get(pbs, 0x034) != 1234);
    CHECK(pdn_i32(pdn, 0x014) == 20 << 16 && pdn_i32(pdn, 0x1c4) == 7000 << 16);   /* the bend tolerance stays the donor's: it is no weight */
    CHECK(fabs(pdn_i32(pdn, 0x1ac) - 7000.0 / (wheel_rpm * 3) * 65536) <= 16);
    CHECK(fabs(pdn_i32(pdn, 0x1ac + 4 * 5) - (double)top * 65536) <= 16);

    car = make_car(), car.drive = GT2_DRIVE_4WD;
    make_donor();
    CHECK(gt2_physics_apply(&car, pbs, pdn, &err) && get(pbs, 0x018) == 32768);
    car.drive = GT2_DRIVE_MR;
    make_donor();
    CHECK(gt2_physics_apply(&car, pbs, pdn, &err) && get(pbs, 0x018) == 0);
    /* seven gears: the race has six */
    car = make_car(), car.n_gears = 7, car.gears[5] = 0.6f, car.gears[6] = 0.5f;
    make_donor();
    CHECK(gt2_physics_apply(&car, pbs, pdn, &err) && get(pbs, 0x058) == 8);

    /* a race car's record has no ratios (-0.001 each): the donor's gearbox and final drive with the disc's engine and weight */
    car = make_car();
    for (int g = 0; g < car.n_gears; g++) car.gears[g] = -0.001f;
    car.reverse = -0.001f;
    car.power_ps = 2000;   /* so much that the air is not what stops it */
    make_donor();
    put(pbs, 0x058, 4), put(pbs, 0x068, -(2 << 16)), put(pbs, 0x070, 2 << 16), put(pbs, 0x074, 1 << 16);
    CHECK(gt2_physics_apply(&car, pbs, pdn, &err) && get(pbs, 0x008) == 1000 << 16 && get(pbs, 0x0ac) == 7000);
    CHECK(get(pbs, 0x058) == 4 && get(pbs, 0x05c) == 2 << 16 && get(pbs, 0x070) == 2 << 16 && get(pbs, 0x074) == 1 << 16 && get(pbs, 0x068) == -(2 << 16));
    /* the donor's longest gear, 1:1, through final drive 2 ends at the redline */
    CHECK(fabs(get(pbs, 0x038) - 7000.0 / (2.0 * 60.0 / (2.0 * 3.14159265358979 * 0.3)) * 65536) <= 16);
    Gt2Car bad = make_car();
    bad.n_torque = 1, refused(bad);
    bad = make_car(), bad.tire_radius_m = 0, refused(bad);
    bad = make_car(), bad.gears[0] = 0, refused(bad);
    bad = make_car(), bad.mass_kg = 0, refused(bad);
    bad = make_car(), bad.front_share = 1, refused(bad);

    printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
