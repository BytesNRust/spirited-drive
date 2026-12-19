#include "car_base_diff.h"

#include "car_new_kit.h"
#include "car_physics_from.h"
#include "formats/car_piece.h"
#include "studio/car_new.h"
#include "studio/fsio.h"

#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PATH = 4096 };

int car_base_born(const char *cd, const char *cars_dir, const char *word, CarBorn *born)
{
    memset(born, 0, sizeof *born);
    const int model = car_template_model(word);
    const char *stem = car_physics_stem(word);
    if (model < 0 || stem == NULL || cd[0] == '\0') return 0;
    char paths[CAR_PIECE_FILES][CAR_PIECE_PATH], path[PATH], why[300];
    car_piece_paths(stem, paths);
    if (snprintf(path, sizeof path, "%s/%s", cd, paths[2]) >= (int)sizeof path) return 0;
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *pbs = fsio_read_file(path, &size, &err);
    if (pbs == NULL) return 0;
    snprintf(born->value[CE_ABS], sizeof born->value[0], "%s", car_piece_assist("", pbs, size, CAR_PIECE_PBS_ABS) ? "yes" : "no");
    snprintf(born->value[CE_TRACTION], sizeof born->value[0], "%s", car_piece_assist("", pbs, size, CAR_PIECE_PBS_TRACTION) ? "yes" : "no");
    free(pbs);
    snprintf(born->value[CE_SOUND_FROM], sizeof born->value[0], "%s", word);
    return car_new_donor_paints(cars_dir, model, born->paints, sizeof born->paints, why, sizeof why);
}

static void add(CarBaseRow *rows, int *n, int cap, int field, int setting, const char *fmt, ...)
{
    if (*n >= cap) return;
    CarBaseRow *row = &rows[(*n)++];
    row->field = field, row->setting = setting;
    va_list args;
    va_start(args, fmt);
    vsnprintf(row->text, sizeof row->text, fmt, args);
    va_end(args);
}

static void paints_line(const CarEditState *now, char *out, size_t cap)
{
    size_t n = 0;
    out[0] = '\0';
    for (int i = 0; i < now->paint_count && n < cap; ++i)
        n += (size_t)snprintf(out + n, cap - n, "%s%s:%02x%02x%02x", i > 0 ? "," : "", now->paints[i].name, now->paints[i].rgb[0], now->paints[i].rgb[1], now->paints[i].rgb[2]);
}

static void card_rows(const CarEditState *now, const CarBorn *born, CarBaseRow *rows, int *n, int cap)
{
    for (int f = 0; f < CE_FIELDS; ++f) {
        const char *have = now->value[f], *was = born->value[f];
        const int assist = f == CE_ABS || f == CE_TRACTION;   /* "" leaves the car's own file to say, which is the base's */
        if (f == CE_VERSION || f == CE_PHOTOS || (assist && have[0] == '\0') || strcmp(have, was) == 0) continue;
        add(rows, n, cap, f, -1, "%s %.60s -> %.60s", car_edit_label(f), was[0] != '\0' ? was : "(none)", have[0] != '\0' ? have : "(none)");
    }
    static char paints[sizeof born->paints];
    paints_line(now, paints, sizeof paints);
    if (strcmp(paints, born->paints) != 0) add(rows, n, cap, CE_PAINTS, -1, "Colors changed");
}

static void handling_rows(const CarHandling *h, CarBaseRow *rows, int *n, int cap)
{
    for (int id = 0; id < CH_COUNT; ++id) {
        double now, base;
        if (id == CH_SHIFT_RPM || !car_handling_get(h, id, &now) || !car_handling_base_get(h, id, &base) || fabs(now - base) < 1e-6) continue;   /* each gear's own row says it */
        const CarHandlingInfo *info = car_handling_info(id);
        if (id == CH_POWER || id == CH_FINAL_DRIVE || id == CH_GRIP_FRONT || id == CH_GRIP_REAR)   /* percents count from each file: against the base is what says something */
            add(rows, n, cap, -1, id, "%s %.0f %% of the base's", info->label, base != 0 ? 100.0 * now / base : 0.0);
        else
            add(rows, n, cap, -1, id, "%s %.*f -> %.*f", info->label, info->decimals, base, info->decimals, now);
    }
    int torque[CAR_HANDLING_CURVE], base[CAR_HANDLING_CURVE], start = 0;
    const int count = car_handling_curve(h, torque, CAR_HANDLING_CURVE, &start), m = car_handling_base_curve(h, base, CAR_HANDLING_CURVE);
    for (int i = 0; m > 0 && i < count; ++i)
        if (torque[i] != base[i < m ? i : m - 1]) {
            add(rows, n, cap, -1, CH_COUNT, "Torque curve redrawn");
            break;
        }
}

int car_base_diff(const CarEditState *now, const CarBorn *born, const CarHandling *h, CarBaseRow *rows, int cap)
{
    int n = 0;
    card_rows(now, born, rows, &n, cap);
    if (h != NULL && car_handling_base(h) != NULL) handling_rows(h, rows, &n, cap);
    return n;
}
