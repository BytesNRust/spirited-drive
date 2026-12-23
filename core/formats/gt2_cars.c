/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the cars of Gran Turismo 2 (gt2_cars.h) */
#include "formats/gt2_cars.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TABLES = 31, T_CHASSIS = 3, T_ENGINE = 6, T_DRIVE = 13, T_GEAR = 17, T_TIRES_F = 22, T_TIRES_R = 23, T_SIZE = 24, T_CAR = 30 };
enum { CARS_MAX = 4096, STRINGS_MAX = 8192 };

typedef struct {
    const uint8_t *at;
    size_t record, n;
} Table;

typedef struct {
    const uint8_t *at; /* the UTF-16 units */
    size_t units;
} String;

static unsigned u16(const uint8_t *p) { return (unsigned)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)u16(p) | (uint32_t)u16(p + 2) << 16; }

static int refuse(ExchangeError *err, const char *what)
{
    exchange_fail(err, "Gran Turismo 2 car tables: %s", what);
    return 0;
}

static int table_read(const uint8_t *d, size_t len, int i, size_t record, Table *t)
{
    uint32_t at = u32(d + 8 * (i + 1)), size = u32(d + 8 * (i + 1) + 4);
    if (at > len || size > len - at || size % record) return 0;
    *t = (Table){ d + at, record, size / record };
    return 1;
}

static const uint8_t *row(const Table *t, unsigned i) { return i < t->n ? t->at + t->record * i : NULL; }

static int strings_read(const uint8_t *d, size_t len, String **out, size_t *n, ExchangeError *err)
{
    if (len < 10 || memcmp(d + 4, "WSDB", 4)) return refuse(err, "not the names");
    size_t count = u16(d + 8), p = 10;
    if (count > STRINGS_MAX) return refuse(err, "too many names");
    String *s = calloc(count ? count : 1, sizeof *s);
    if (!s) return refuse(err, "no memory");
    for (size_t i = 0; i < count; i++) {
        if (len - p < 2) break;
        size_t units = (size_t)u16(d + p) + 1;
        p += 2;
        if (units > (len - p) / 2) break;
        s[i] = (String){ d + p, units };
        p += units * 2;
        if (i + 1 == count) *n = count;
    }
    if (count && *n != count) {
        free(s);
        return refuse(err, "a name is cut");
    }
    *out = s;
    return 1;
}

/* appends the string as UTF-8, as far as the room goes; a whole character or none */
static void append(char *out, size_t room, String s)
{
    size_t n = strlen(out);
    for (size_t i = 0; i < s.units; i++) {
        unsigned c = u16(s.at + 2 * i);
        if (!c) break;
        if (c < 0x20 || (c >= 0xd800 && c < 0xe000)) c = '?';
        size_t need = c < 0x80 ? 1 : c < 0x800 ? 2 : 3;
        if (n + need >= room) break;
        if (need == 1) out[n++] = (char)c;
        else if (need == 2) {
            out[n++] = (char)(0xc0 | c >> 6);
            out[n++] = (char)(0x80 | (c & 63));
        } else {
            out[n++] = (char)(0xe0 | c >> 12);
            out[n++] = (char)(0x80 | (c >> 6 & 63));
            out[n++] = (char)(0x80 | (c & 63));
        }
    }
    out[n] = '\0';
}

static int car_code(uint32_t id, char code[6])
{
    static const char alphabet[] = "-0123456789abcdefghijklmnopqrstuvwxyz";
    for (int i = 0; i < 5; i++) {
        unsigned c = id >> (6 * (4 - i)) & 63;
        if (c >= sizeof alphabet - 1) return 0;
        code[i] = alphabet[c];
    }
    code[5] = '\0';
    return 1;
}

static float ratio(const uint8_t *p) { return (float)(int16_t)u16(p) / 1000.0f; }

static int car_read(const uint8_t *r, const Table *t, const String *s, size_t n_strings, Gt2Car *c)
{
    const uint8_t *chassis = row(&t[T_CHASSIS], u16(r + 0x0A)), *engine = row(&t[T_ENGINE], u16(r + 0x10));
    const uint8_t *drive = row(&t[T_DRIVE], u16(r + 0x1E)), *gear = row(&t[T_GEAR], u16(r + 0x28));
    const uint8_t *front = row(&t[T_TIRES_F], u16(r + 0x30)), *rear = row(&t[T_TIRES_R], u16(r + 0x32));
    unsigned name = u16(r + 0x3C), more = u16(r + 0x3E);
    if (!chassis || !engine || !drive || !gear || !front || !rear || name >= n_strings || more >= n_strings) return 0;
    if (!car_code(u32(r), c->code) || drive[8] > GT2_DRIVE_RR) return 0;
    c->drive = (Gt2Drive)drive[8];
    append(c->name, sizeof c->name, s[name]);
    if (s[more].units > 1 && u16(s[more].at)) {
        append(c->name, sizeof c->name, (String){ (const uint8_t *)" \0", 1 });
        append(c->name, sizeof c->name, s[more]);
    }
    c->year = r[0x41];

    c->front_share = (float)chassis[4] / 100.0f;
    c->wheelbase_m = (float)u16(chassis + 0x0C) / 1000.0f;
    c->mass_kg = (float)u16(chassis + 0x0E);

    c->n_gears = gear[9];
    if (c->n_gears < 1 || c->n_gears > GT2_GEARS) return 0;
    c->reverse = ratio(gear + 0x0A);
    for (int i = 0; i < c->n_gears; i++) c->gears[i] = ratio(gear + 0x0C + 2 * i);
    c->final_drive = ratio(gear + 0x1A);

    c->n_torque = engine[0x4B];
    if (c->n_torque < 1 || c->n_torque > GT2_TORQUE_POINTS) return 0;
    for (int i = 0; i < c->n_torque; i++) {
        int16_t t100 = (int16_t)u16(engine + 0x0C + 2 * i); /* 0.01 kgf m */
        if (t100 < 0) return 0;
        c->torque_nm[i] = (float)t100 * 0.0980665f;
        c->rpm[i] = (float)engine[0x3B + i] * 100.0f;
    }
    c->redline_rpm = (float)engine[0x3A] * 100.0f;
    c->power_ps = (int)u16(engine + 0x2E);
    c->sound_id = (int)u16(engine + 0x0A);

    /* the size's index: byte 0x0A of a front tyre, byte 6 of a rear one */
    int front_driven = c->drive == GT2_DRIVE_FF || c->drive == GT2_DRIVE_4WD;
    const uint8_t *size = row(&t[T_SIZE], front_driven ? front[0x0A] : rear[6]);
    if (!size) return 0;
    float width_m = (float)(size[1] * 10 + 5) / 1000.0f, profile = (float)(5 * (size[2] + 1)) / 100.0f;
    c->tire_radius_m = (float)size[0] * 0.0254f / 2.0f + width_m * profile;
    return 1;
}

int gt2_cars_read(const uint8_t *tables, size_t tables_len, const uint8_t *strings, size_t strings_len, Gt2Cars *out, ExchangeError *err)
{
    static const struct { int i; size_t record; } WANTED[] = { { T_CHASSIS, 0x14 }, { T_ENGINE, 0x4C }, { T_DRIVE, 0x10 }, { T_GEAR, 0x24 },
        { T_TIRES_F, 0x10 }, { T_TIRES_R, 0x0C }, { T_SIZE, 4 }, { T_CAR, 0x48 } };
    *out = (Gt2Cars){ 0 };
    if (tables_len < 8 * (TABLES + 1) || memcmp(tables, "GTDTl", 6)) return refuse(err, "not the tables");
    Table t[TABLES] = { 0 };
    for (size_t i = 0; i < sizeof WANTED / sizeof *WANTED; i++)
        if (!table_read(tables, tables_len, WANTED[i].i, WANTED[i].record, &t[WANTED[i].i])) return refuse(err, "a table is cut");
    size_t n = t[T_CAR].n, n_strings = 0;
    if (!n || n > CARS_MAX) return refuse(err, "no cars, or too many");
    String *s = NULL;
    if (!strings_read(strings, strings_len, &s, &n_strings, err)) return 0;
    out->cars = calloc(n, sizeof *out->cars);
    int ok = out->cars != NULL;
    for (size_t i = 0; ok && i < n; i++) ok = car_read(row(&t[T_CAR], (unsigned)i), t, s, n_strings, &out->cars[i]);
    free(s);
    if (!ok) {
        gt2_cars_free(out);
        return refuse(err, "a car's record points at nothing");
    }
    out->n_cars = (int)n;
    return 1;
}

void gt2_cars_free(Gt2Cars *cars)
{
    free(cars->cars);
    *cars = (Gt2Cars){ 0 };
}

float gt2_car_top_speed(const Gt2Car *car)
{
    static const float PI = 3.14159265f, PS_W = 735.5f, EFFICIENCY = 0.85f, AIR = 1.2f, DRAG_AREA = 0.65f;
    float air = cbrtf(2.0f * (float)car->power_ps * PS_W * EFFICIENCY / (AIR * DRAG_AREA));
    float turns = car->n_gears > 0 ? car->gears[car->n_gears - 1] * car->final_drive : 0.0f;
    if (turns <= 0.0f) return air;
    float gearing = car->redline_rpm / 60.0f * 2.0f * PI * car->tire_radius_m / turns;
    return gearing < air ? gearing : air;
}
