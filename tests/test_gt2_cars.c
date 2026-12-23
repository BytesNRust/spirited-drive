/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Gran Turismo 2's car tables and names, read from a made-up pair of files. */
#include "formats/gt2_cars.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; fprintf(stderr, "line %d: %s\n", __LINE__, #x); } } while (0)
#define NEAR(a, b) CHECK(fabsf((float)(a) - (float)(b)) < 0.01f)

enum { T_CHASSIS = 3, T_ENGINE = 6, T_DRIVE = 13, T_GEAR = 17, T_TIRES_F = 22, T_TIRES_R = 23, T_SIZE = 24, T_CAR = 30, HEAD = 256 };

static uint8_t tables[2048], strings[256];
static size_t tables_len, strings_len;
static uint8_t *rec[31];

static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v & 0xffff); w16(p + 2, v >> 16); }

static void table(int i, size_t size)
{
    w32(tables + 8 * (i + 1), (uint32_t)tables_len);
    w32(tables + 8 * (i + 1) + 4, (uint32_t)size);
    rec[i] = tables + tables_len;
    tables_len += size;
}

static void string(const char *s)
{
    size_t n = strlen(s);
    w16(strings + strings_len, (unsigned)n); /* units with the closing 0, less one */
    strings_len += 2;
    for (size_t i = 0; i <= n; i++, strings_len += 2) w16(strings + strings_len, (unsigned char)s[i]);
    w16(strings + 8, (unsigned)strings[8] + 1u);
}

/* code "a-emn": '-' is 0, '0'..'9' 1..10, 'a'..'z' 11..36 */
static uint32_t car_id(const char *code)
{
    uint32_t v = 0;
    for (const char *p = code; *p; p++) v = v << 6 | (uint32_t)(*p == '-' ? 0 : *p <= '9' ? *p - '0' + 1 : *p - 'a' + 11);
    return v;
}

static void make(void)
{
    memset(tables, 0, sizeof tables);
    memset(strings, 0, sizeof strings);
    memcpy(tables, "GTDTl", 6);
    w16(tables + 6, 62);
    tables_len = HEAD;
    table(T_CHASSIS, 0x14); table(T_ENGINE, 0x4C); table(T_DRIVE, 0x10); table(T_GEAR, 0x24);
    table(T_TIRES_F, 0x20); table(T_TIRES_R, 0x0C); table(T_SIZE, 8); table(T_CAR, 0x48);

    uint8_t *c = rec[T_CAR];
    w32(c, car_id("a-emn"));
    w16(c + 0x30, 1);   /* front tyres: the second record */
    w16(c + 0x3C, 0); w16(c + 0x3E, 1);
    c[0x41] = 97;
    uint8_t *h = rec[T_CHASSIS];
    h[4] = 60; w16(h + 0x0C, 2390); w16(h + 0x0E, 820);
    uint8_t *e = rec[T_ENGINE];
    for (int i = 0; i < 16; i++) w16(e + 0x0C + 2 * i, 0xffff);
    w16(e + 0x0C, 900); w16(e + 0x0E, 1300); w16(e + 0x10, 1000); /* 0.01 kgf m */
    w16(e + 0x0A, 41);   /* its sound: engine/00041_*.es */
    e[0x3B] = 10; e[0x3C] = 40; e[0x3D] = 70;                  /* x 100 rpm */
    e[0x4B] = 3; e[0x3A] = 70; w16(e + 0x2E, 100);
    rec[T_DRIVE][8] = 1;   /* front wheels */
    uint8_t *g = rec[T_GEAR];
    g[9] = 5;
    static const int ratio[] = { 3214, 3416, 1842, 1290, 972, 775 };
    for (int i = 0; i < 6; i++) w16(g + 0x0A + 2 * i, (unsigned)ratio[i]);
    w16(g + 0x1A, 4105);
    rec[T_TIRES_F][0x10 + 0x0A] = 1;   /* the second size */
    rec[T_SIZE][4] = 14; rec[T_SIZE][5] = 17; rec[T_SIZE][6] = 12;   /* 175/65 R14 */

    memcpy(strings + 4, "WSDB", 4);
    strings_len = 10;
    string("Demio");
    string("A-spec(J) '97");
    w32(strings, (uint32_t)strings_len);
}

static void reads_a_car(void)
{
    make();
    Gt2Cars cars;
    ExchangeError err = { "" };
    CHECK(gt2_cars_read(tables, tables_len, strings, strings_len, &cars, &err));
    CHECK(cars.n_cars == 1);
    const Gt2Car *c = cars.cars;
    CHECK(!strcmp(c->code, "a-emn"));
    CHECK(!strcmp(c->name, "Demio A-spec(J) '97"));
    CHECK(c->year == 97 && c->drive == GT2_DRIVE_FF && c->power_ps == 100);
    NEAR(c->mass_kg, 820); NEAR(c->front_share, 0.60); NEAR(c->wheelbase_m, 2.39);
    CHECK(c->n_gears == 5);
    NEAR(c->reverse, 3.214); NEAR(c->gears[0], 3.416); NEAR(c->gears[4], 0.775); NEAR(c->final_drive, 4.105);
    CHECK(c->n_torque == 3);
    CHECK(c->sound_id == 41);
    NEAR(c->rpm[1], 4000); NEAR(c->torque_nm[1], 1300 * 0.0980665);
    NEAR(c->redline_rpm, 7000);
    NEAR(c->tire_radius_m, 14 * 0.0254 / 2 + 0.175 * 0.65);
    gt2_cars_free(&cars);
}

static void top_speed_is_the_lower_limit(void)
{
    Gt2Car c = { .n_gears = 1, .gears = { 1.0f }, .final_drive = 4.0f, .redline_rpm = 6000, .tire_radius_m = 0.3f, .power_ps = 1000 };
    NEAR(gt2_car_top_speed(&c), 6000.0 / 60 * 2 * 3.14159265 * 0.3 / 4.0); /* the gearing */
    c.power_ps = 100;
    c.redline_rpm = 9000; /* the gearing would now allow 70 m/s */
    NEAR(gt2_car_top_speed(&c), cbrt(2 * 100 * 735.5 * 0.85 / (1.2 * 0.65))); /* the air */
}

static int refused(size_t tlen, size_t slen)
{
    Gt2Cars cars;
    ExchangeError err = { "" };
    int ok = gt2_cars_read(tables, tlen, strings, slen, &cars, &err);
    if (ok) gt2_cars_free(&cars);
    return !ok && err.message[0];
}

static void refuses_what_is_not_the_tables(void)
{
    make(); tables[0] = 'X';
    CHECK(refused(tables_len, strings_len));
    make();
    CHECK(refused(100, strings_len));                 /* the index cut */
    CHECK(refused(tables_len - 1, strings_len));      /* the last table cut */
    CHECK(refused(tables_len, strings_len - 3));      /* a string cut */
    CHECK(refused(tables_len, 6));
    make(); w16(rec[T_CAR] + 0x10, 9);
    CHECK(refused(tables_len, strings_len));          /* an engine that is not there */
    make(); w16(rec[T_CAR] + 0x3C, 9);
    CHECK(refused(tables_len, strings_len));          /* a name that is not there */
    make(); rec[T_TIRES_F][0x10 + 0x0A] = 9;
    CHECK(refused(tables_len, strings_len));
    make(); rec[T_ENGINE][0x4B] = 17;
    CHECK(refused(tables_len, strings_len));
    make(); rec[T_GEAR][9] = 8;
    CHECK(refused(tables_len, strings_len));
    make(); rec[T_DRIVE][8] = 5;
    CHECK(refused(tables_len, strings_len));
}

int main(void)
{
    reads_a_car();
    top_speed_is_the_lower_limit();
    refuses_what_is_not_the_tables();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
