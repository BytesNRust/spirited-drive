/* The Handling editor's model (editor/car_handling.c): the settings read and written in their own units, with every other row and byte kept, the gear count, the slots that are
 * never written, the clamps, undo, the group reset and the CD cars' range over made-up PBS files (no game data). */
#include "car_handling.h"
#include "car_physics_from.h"

#include "formats/car_piece.h"
#include "formats/pbs.h"
#include "formats/slots.h"
#include "studio/fsio.h"
#include "test.h"
#include "test_tmp.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[512], kit[600];

#define KEEP "# PBS\r\n0x024\tunknown_024\ti32\t9\r\n"
#define RATIOS "0x068\tgear_ratio\ti32\t-131072\t201195\t196608\t131072\t98304\t81920\t65536\t-5\r\n"
#define DRIVE "0x2b8\tdrive_ratio\ti32\t256\t260\t270\t280\t285\t-9\r\n"
#define CURVE "0x0b8\ttorque_curve\ti32\t100\t1200\t120\t1400\t130\t1600\t110\t1800\t7\t9\r\n"
#define SHIFT "0x288\tshift_rpm\ti32\t11\t12\t13\t7000\t7000\t7000\t7000\t99999999\t-8\t-9\t256\r\n"
static const char SPECS[] = KEEP
    "0x018\tfront_drive_share\ti32\t0\r\n"
    "0x01c\tfront_brake_share\ti32\t45875\r\n"
    "0x034\tdrag\ti32\t20000\r\n"
    "0x03c\tpower\ti32\t40000\r\n"
    "0x054\twheel_rpm\ti32\t8000000\r\n"
    "0x058\tgear_limit\ti32\t7\r\n"
    RATIOS SHIFT DRIVE
    "0x0b0\tidle_rpm\ti32\t800\r\n"
    "0x088\ttorque_points\ti32\t4\r\n"
    "0x0b4\ttorque_start_rpm\ti32\t1000\r\n"
    CURVE
    "0x354\tshift_ticks\ti32\t2\r\n"
    "0x358\trpm_fall\ti32\t300\r\n"
    "0x374\tgrip_front\tbytes\t64c8ff00\r\n"
    "0x574\tgrip_rear\tbytes\t0a141e28\r\n";

static void put(const char *text)
{
    char path[900];
    ExchangeError err = { { 0 } };
    snprintf(path, sizeof path, "%s/specs/specs.tsv", kit);
    CHECK(fsio_write_file(path, (const uint8_t *)text, strlen(text), 1, &err));
}

/* the file holds `line` (a whole line) */
static int has(const char *line)
{
    char path[900];
    ExchangeError err = { { 0 } };
    size_t n = 0;
    snprintf(path, sizeof path, "%s/specs/specs.tsv", kit);
    char *got = (char *)fsio_read_file(path, &n, &err);
    char *text = got != NULL ? malloc(n + 1) : NULL;
    int found = 0;
    if (text != NULL) {
        memcpy(text, got, n), text[n] = '\0';
        found = strstr(text, line) != NULL;
    }
    free(got), free(text);
    return found;
}

static int file_is(const char *want)
{
    char path[900];
    ExchangeError err = { { 0 } };
    size_t n = 0;
    snprintf(path, sizeof path, "%s/specs/specs.tsv", kit);
    uint8_t *got = fsio_read_file(path, &n, &err);
    const int same = got != NULL && n == strlen(want) && memcmp(got, want, n) == 0;
    free(got);
    return same;
}

static double val(const CarHandling *h, int id)
{
    double v = -12345;
    CHECK(car_handling_get(h, id, &v));
    return v;
}

static int near(double a, double b) { return fabs(a - b) < 0.01; }

static void values(void)
{
    char why[300];
    put(SPECS);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    CHECK(near(val(h, CH_POWER), 100) && near(val(h, CH_FINAL_DRIVE), 100));
    CHECK(near(val(h, CH_GEARS), 5) && near(val(h, CH_RATIO_R), 2.0) && near(val(h, CH_RATIO_1), 3.0) && near(val(h, CH_RATIO_5), 1.0));
    CHECK(near(val(h, CH_DRIVE_1), 256 / 256.0) && near(val(h, CH_SHIFT_RPM), 7000) && near(val(h, CH_SHIFT_4), 7000));
    CHECK(near(val(h, CH_FRONT_BRAKE), 70) && near(val(h, CH_FRONT_DRIVE), 0) && near(val(h, CH_GRIP_FRONT), 100));
    double v;
    CHECK(!car_handling_get(h, CH_RATIO_6, &v) && !car_handling_get(h, CH_SHIFT_5, &v) && !car_handling_get(h, CH_RPM_RISE, &v));   // past the box; a row the file has not got
    CHECK(!car_handling_set(h, CH_RATIO_6, 1.0, why, sizeof why) && file_is(SPECS));

    CHECK(car_handling_set(h, CH_POWER, 150, why, sizeof why) && has("0x03c\tpower\ti32\t60000\r\n") && has(KEEP));
    CHECK(car_handling_set(h, CH_POWER, 1000, why, sizeof why) && has("\tpower\ti32\t80000\r\n"));   // held to 200 %
    CHECK(car_handling_set(h, CH_RATIO_1, 2.5, why, sizeof why) && has("\t-131072\t201195\t163840\t131072\t"));
    CHECK(car_handling_set(h, CH_RATIO_R, 1.5, why, sizeof why) && has("\t-98304\t201195\t163840\t"));   // reverse stays negative
    CHECK(car_handling_set(h, CH_FRONT_DRIVE, 150, why, sizeof why) && has("\tfront_drive_share\ti32\t65536\r\n"));
    CHECK(car_handling_set(h, CH_FRONT_BRAKE, 50, why, sizeof why) && has("\tfront_brake_share\ti32\t32768\r\n"));
    CHECK(!car_handling_set(h, CH_FRONT_BRAKE, 50, why, sizeof why));   // the same value
    CHECK(car_handling_set(h, CH_SHIFT_RPM, 6000, why, sizeof why));
    CHECK(has("\tshift_rpm\ti32\t11\t12\t13\t6000\t6000\t6000\t6000\t99999999\t-8\t-9\t256\r\n"));   // slots 0-2 and 8-10 kept
    CHECK(car_handling_set(h, CH_SHIFT_2, 6500, why, sizeof why) && has("\t13\t6000\t6500\t6000\t6000\t99999999\t"));
    CHECK(car_handling_set(h, CH_GRIP_FRONT, 150, why, sizeof why) && has("\tgrip_front\tbytes\t96ffff00\r\n") && near(val(h, CH_GRIP_FRONT), 150));
    CHECK(car_handling_set(h, CH_GRIP_FRONT, 50, why, sizeof why) && has("\tgrip_front\tbytes\t32648000\r\n"));   // from the opened table, not from the last one
    CHECK(has("\tgrip_rear\tbytes\t0a141e28\r\n"));
    car_handling_free(h);
}

/* 5 gears to 6 and back: the junk of the sixth gear's slots is given numbers, and nothing else moves */
static void gears(void)
{
    char why[300];
    put(SPECS);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    CHECK(car_handling_set(h, CH_GEARS, 6, why, sizeof why) && has("\tgear_limit\ti32\t8\r\n"));
    CHECK(near(val(h, CH_RATIO_6), 0.85) && near(val(h, CH_DRIVE_6), 285 / 256.0) && near(val(h, CH_SHIFT_5), 7000));
    CHECK(has("\t-131072\t201195\t196608\t131072\t98304\t81920\t65536\t55706\r\n"));
    CHECK(has("\t13\t7000\t7000\t7000\t7000\t7000\t-8\t-9\t256\r\n"));
    CHECK(has("\tdrive_ratio\ti32\t256\t260\t270\t280\t285\t285\r\n"));
    CHECK(car_handling_set(h, CH_GEARS, 5, why, sizeof why) && has("\tgear_limit\ti32\t7\r\n"));
    CHECK(has("\t65536\t55706\r\n"));   // kept
    CHECK(car_handling_set(h, CH_GEARS, 3, why, sizeof why) == 0);   // already 5: the least
    car_handling_free(h);
}

/* Weight is in kg: the masses, their inverses and 0x014 (1 / the total, 16.16: what the torque and the drag go by) move together */
static void weight(void)
{
    static const char MASSES[] =
        "0x000\tmass_front\ti32\t52428800\r\n"          /* 800 kg */
        "0x004\tmass_rear\ti32\t45875200\r\n"           /* 700 kg */
        "0x008\tmass_total\ti32\t98304000\r\n"
        "0x00c\tinverse_mass_front\ti32\t82\r\n"
        "0x010\tinverse_mass_rear\ti32\t94\r\n"
        "0x014\tmass\ti32\t44\r\n";
    char why[300];
    put(MASSES);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    double v = 0;
    CHECK(car_handling_get(h, CH_MASS, &v) && v == 1500);
    CHECK(car_handling_set(h, CH_MASS, 3000, why, sizeof why));
    CHECK(car_handling_get(h, CH_MASS, &v) && v == 3000);
    CHECK(has("\tmass_front\ti32\t104857600\r\n") && has("\tmass_rear\ti32\t91750400\r\n") && has("\tmass_total\ti32\t196608000\r\n"));
    CHECK(has("\tinverse_mass_front\ti32\t41\r\n") && has("\tinverse_mass_rear\ti32\t47\r\n") && has("\tmass\ti32\t22\r\n"));   /* heavier: less of the torque */
    CHECK(car_handling_set_base(h, "BASE", MASSES, strlen(MASSES)) && !car_handling_at_base(h, CH_MASS));
    CHECK(car_handling_to_base(h, CH_MASS, why, sizeof why) && file_is(MASSES) && car_handling_at_base(h, CH_MASS));
    CHECK(car_handling_set(h, CH_MASS, 3000, why, sizeof why) && car_handling_reset_group(h, CH_GROUP_BODY, MASSES, strlen(MASSES), why, sizeof why) && file_is(MASSES));
    car_handling_free(h);
}

static void undo_and_reset(void)
{
    char why[300];
    put(SPECS);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    CHECK(car_handling_undo_seq(h) == 0 && !car_handling_undo(h));
    CHECK(car_handling_set(h, CH_POWER, 150, why, sizeof why));
    const unsigned long first = car_handling_undo_seq(h);
    CHECK(car_handling_set(h, CH_MASS, 40, why, sizeof why) == 0);   // no mass row
    CHECK(car_handling_set(h, CH_IDLE_RPM, 900, why, sizeof why) && car_handling_undo_seq(h) > first);
    CHECK(car_handling_undo(h) && has("\tidle_rpm\ti32\t800\r\n") && has("\tpower\ti32\t60000\r\n"));
    CHECK(car_handling_redo_seq(h) != 0);
    CHECK(car_handling_undo(h) && file_is(SPECS));
    CHECK(car_handling_redo(h) && has("\tpower\ti32\t60000\r\n"));
    CHECK(car_handling_set(h, CH_IDLE_RPM, 950, why, sizeof why) && car_handling_redo_seq(h) == 0);

    static const char OTHER[] = "0x03c\tpower\ti32\t50000\n0x0b0\tidle_rpm\ti32\t500\n0x354\tshift_ticks\ti32\t1\n";
    CHECK(car_handling_reset_group(h, CH_GROUP_ENGINE, OTHER, strlen(OTHER), why, sizeof why));
    CHECK(has("\tpower\ti32\t50000\r\n") && has("\tidle_rpm\ti32\t500\r\n") && has("\tshift_ticks\ti32\t2\r\n"));   // the gearbox's row is not the engine's
    CHECK(car_handling_undo(h) && has("\tidle_rpm\ti32\t950\r\n"));
    car_handling_free(h);

    snprintf(kit, sizeof kit, "%s/nothing", root);
    CHECK(car_handling_open(kit, why, sizeof why) == NULL && why[0] != '\0');
    snprintf(kit, sizeof kit, "%s/kit", root);
}

/* the torque curve: the first word of each pair, the rpm words and whatever is past torque_points kept as they were */
static void curve(void)
{
    char why[300];
    int t[CAR_HANDLING_CURVE], start = 0;
    put(SPECS);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    CHECK_EQ_INT(car_handling_curve(h, t, CAR_HANDLING_CURVE, &start), 4);
    CHECK(start == 1000 && t[0] == 100 && t[1] == 120 && t[2] == 130 && t[3] == 110);
    t[1] = 150, t[3] = 9000;
    CHECK(car_handling_set_curve(h, t, 4, why, sizeof why));
    CHECK(has("0x0b8\ttorque_curve\ti32\t100\t1200\t150\t1400\t130\t1600\t2000\t1800\t7\t9\r\n"));   // held to the most
    CHECK(!car_handling_set_curve(h, t, 3, why, sizeof why) && why[0] != '\0');   // the points' count stays
    CHECK(car_handling_undo(h) && file_is(SPECS));
    CHECK(car_handling_redo(h) && has("\t150\t1400\t"));

    static const char OTHER[] = "0x088\ttorque_points\ti32\t2\n0x0b8\ttorque_curve\ti32\t200\t1200\t220\t1400\n";
    CHECK(car_handling_reset_group(h, CH_GROUP_ENGINE, OTHER, strlen(OTHER), why, sizeof why));
    CHECK(has("0x0b8\ttorque_curve\ti32\t200\t1200\t220\t1400\t220\t1600\t220\t1800\t7\t9\r\n"));   // a shorter curve goes on flat
    car_handling_free(h);

    put("0x03c\tpower\ti32\t40000\n");
    h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL && car_handling_curve(h, t, CAR_HANDLING_CURVE, &start) == 0);
    car_handling_free(h);
}

/* past 30 points the curve goes on in pad_1a8, as little-endian bytes (the CD cars have 41..51 points) */
static void long_curve(void)
{
    char why[300], text[4096];
    int t[CAR_HANDLING_CURVE], start = 0;
    size_t n = (size_t)snprintf(text, sizeof text, "0x088\ttorque_points\ti32\t32\n0x0b8\ttorque_curve\ti32");
    for (int i = 0; i < 30; ++i) n += (size_t)snprintf(text + n, sizeof text - n, "\t%d\t%d", 100 + i, 1200 + 200 * i);
    n += (size_t)snprintf(text + n, sizeof text - n, "\n0x1a8\tpad_1a8\tbytes\t2c010000201c0000" "2d010000e81c0000");   /* 300 at 7200, 301 at 7400 */
    for (int i = 16; i < 224; ++i) n += (size_t)snprintf(text + n, sizeof text - n, "ab");
    snprintf(text + n, sizeof text - n, "\n");
    put(text);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    CHECK_EQ_INT(car_handling_curve(h, t, CAR_HANDLING_CURVE, &start), 32);
    CHECK(t[0] == 100 && t[29] == 129 && t[30] == 300 && t[31] == 301);
    t[29] = 500, t[31] = 999;
    CHECK(car_handling_set_curve(h, t, 32, why, sizeof why));
    CHECK(has("\tpad_1a8\tbytes\t2c010000201c0000e7030000e81c0000abab") && has("\t500\t7000\n"));
    car_handling_free(h);
}

/* a file changed by something else (an editor of text, Physics from) is taken as it is: a later change keeps it, and the old steps do not write over it */
static void changed_outside(void)
{
    char why[300];
    put(SPECS);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    CHECK(car_handling_set(h, CH_POWER, 150, why, sizeof why));
    put("0x03c\tpower\ti32\t40000\n0x0b0\tidle_rpm\ti32\t800\n0x358\trpm_fall\ti32\t777\n");
    CHECK(car_handling_set(h, CH_IDLE_RPM, 900, why, sizeof why));
    CHECK(has("\trpm_fall\ti32\t777\n") && has("\tpower\ti32\t40000\n") && has("\tidle_rpm\ti32\t900\n"));
    CHECK(car_handling_undo(h) && has("\tidle_rpm\ti32\t800\n") && has("\trpm_fall\ti32\t777\n"));
    CHECK(!car_handling_undo(h));   // the step before the outside change is gone
    put("0x03c\tpower\ti32\t12345\n");
    CHECK(!car_handling_redo(h) && has("\tpower\ti32\t12345\n"));
    car_handling_free(h);
}

/* The car the clone was made from: its values in this car's own units (percents against the file as opened), one value or the curve put back with its exact cells, one step each */
static void base_car(void)
{
    static const char BASE[] = "0x03c\tpower\ti32\t50000\n0x0b0\tidle_rpm\ti32\t950\n0x058\tgear_limit\ti32\t6\n0x288\tshift_rpm\ti32\t0\t0\t0\t6100\t6200\t6300\t6400\t6500\n"
                               "0x374\tgrip_front\tbytes\t32648000\n0x088\ttorque_points\ti32\t2\n0x0b8\ttorque_curve\ti32\t200\t1200\t220\t1400\n";
    char why[300];
    int t[CAR_HANDLING_CURVE];
    double v = 0;
    put(SPECS);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    CHECK(car_handling_base(h) == NULL && !car_handling_base_get(h, CH_IDLE_RPM, &v) && car_handling_base_curve(h, t, CAR_HANDLING_CURVE) == 0);
    CHECK(!car_handling_to_base(h, CH_IDLE_RPM, why, sizeof why) && !car_handling_curve_to_base(h, why, sizeof why) && file_is(SPECS));
    CHECK(car_handling_set_base(h, "zr1", BASE, strlen(BASE)));
    CHECK(car_handling_base(h) != NULL && strcmp(car_handling_base(h), "zr1") == 0);
    CHECK(car_handling_base_get(h, CH_IDLE_RPM, &v) && near(v, 950));
    CHECK(car_handling_base_get(h, CH_POWER, &v) && near(v, 125));      /* 50000 against the 40000 it was opened with */
    CHECK(!car_handling_base_get(h, CH_MASS, &v));                      /* a row the base file has not got */
    CHECK(car_handling_base_curve(h, t, CAR_HANDLING_CURVE) == 2 && t[0] == 200 && t[1] == 220);

    CHECK(car_handling_to_base(h, CH_IDLE_RPM, why, sizeof why) && has("\tidle_rpm\ti32\t950\r\n") && near(val(h, CH_IDLE_RPM), 950));
    CHECK(!car_handling_to_base(h, CH_IDLE_RPM, why, sizeof why) && why[0] == '\0');   /* already there: no step */
    CHECK(car_handling_undo(h) && file_is(SPECS) && !car_handling_undo(h));
    CHECK(car_handling_to_base(h, CH_POWER, why, sizeof why) && has("\tpower\ti32\t50000\r\n"));
    CHECK(car_handling_to_base(h, CH_GRIP_FRONT, why, sizeof why) && has("\tgrip_front\tbytes\t32648000\r\n"));
    CHECK(car_handling_to_base(h, CH_GEARS, why, sizeof why) && near(val(h, CH_GEARS), 4));
    CHECK(car_handling_to_base(h, CH_SHIFT_RPM, why, sizeof why) && near(val(h, CH_SHIFT_1), 6100) && near(val(h, CH_SHIFT_3), 6300));
    /* first gear as the base's, the others not: not "as the base" */
    CHECK(car_handling_set(h, CH_SHIFT_RPM, 6100, why, sizeof why) && near(val(h, CH_SHIFT_RPM), 6100));
    CHECK(!car_handling_at_base(h, CH_SHIFT_RPM));
    CHECK(car_handling_to_base(h, CH_SHIFT_RPM, why, sizeof why) && near(val(h, CH_SHIFT_3), 6300));
    CHECK(car_handling_at_base(h, CH_SHIFT_RPM) && car_handling_at_base(h, CH_IDLE_RPM) == 0);
    CHECK(car_handling_curve_to_base(h, why, sizeof why));
    CHECK(has("0x0b8\ttorque_curve\ti32\t200\t1200\t220\t1400\t220\t1600\t220\t1800\t7\t9\r\n"));
    CHECK(car_handling_undo(h) && has("\t100\t1200\t120\t1400\t"));
    car_handling_free(h);
}

/* a CD of the eight cars whose idle_rpm is 100 x (1 + its place) */
static void range(void)
{
    char cd[600];
    double lo = 0, hi = 0;
    snprintf(cd, sizeof cd, "%s/cd", root);
    CHECK(!car_handling_range(cd, CH_IDLE_RPM, &lo, &hi));
    for (int m = 0; m < 8; ++m) {
        static uint8_t record[PBS_SIZE], file[4096];
        size_t len = 0;
        memset(record, 0, sizeof record);
        record[0xb0] = (uint8_t)(100 * (m + 1)), record[0xb1] = (uint8_t)((100 * (m + 1)) >> 8);
        CHECK_EQ_INT(pbs_pack(record, file, sizeof file, &len), QFS_OK);
        char paths[CAR_PIECE_FILES][CAR_PIECE_PATH], path[900];
        ExchangeError err = { { 0 } };
        car_piece_paths(slot_stems(SLOT_CAR)[m], paths);
        snprintf(path, sizeof path, "%s/%s", cd, paths[2]);
        CHECK(fsio_write_file(path, file, len, 1, &err));
    }
    CHECK(car_handling_range(cd, CH_IDLE_RPM, &lo, &hi) && near(lo, 100) && near(hi, 800));
    CHECK(!car_handling_range(cd, CH_POWER, &lo, &hi));
}

/* the base is read from the kit's studio/origin.ini and the CD's files: the CD here is range()'s, idle_rpm 100 x (1 + place). None without a record, or for a base that is not a car of the CD */
static void base_from_disc(void)
{
    char why[300], cd[600], path[900], text[64];
    double v = 0;
    ExchangeError err = { { 0 } };
    snprintf(cd, sizeof cd, "%s/cd", root);
    snprintf(path, sizeof path, "%s/studio/origin.ini", kit);
    put(SPECS);
    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return;
    CHECK(!car_handling_load_base(h, kit, cd) && car_handling_base(h) == NULL);
    char studio[900];
    snprintf(studio, sizeof studio, "%s/studio", kit);
    CHECK(mkdir(studio, 0755) == 0);
    CHECK(fsio_write_file(path, (const uint8_t *)"origin=clone\nbase=my-own-car\n", 28, 1, &err));
    CHECK(!car_handling_load_base(h, kit, cd) && car_handling_base(h) == NULL);
    const int n = snprintf(text, sizeof text, "origin=clone\nbase=%s\n", slot_stems(SLOT_CAR)[2]);
    CHECK(fsio_write_file(path, (const uint8_t *)text, (size_t)n, 1, &err));
    CHECK(!car_handling_load_base(h, kit, "") && car_handling_base(h) == NULL);
    const char *words[CAR_PHYSICS_WORDS];
    CHECK(car_physics_words(words, CAR_PHYSICS_WORDS) > 2);
    CHECK(car_handling_load_base(h, kit, cd) && car_handling_base(h) != NULL && strcmp(car_handling_base(h), words[2]) == 0);
    CHECK(car_handling_base_get(h, CH_IDLE_RPM, &v) && near(v, 300));
    car_handling_free(h);
}

int main(void)
{
    char made[256];
    test_tmp_template(made, sizeof made, "tnfs_handling_XXXXXX");
    if (mkdtemp(made) == NULL) return perror("mkdtemp"), 1;
    snprintf(root, sizeof root, "%s", made);
    snprintf(kit, sizeof kit, "%s/kit", root);
    values();
    gears();
    weight();
    undo_and_reset();
    changed_outside();
    curve();
    long_curve();
    range();
    base_car();
    base_from_disc();
    return TEST_REPORT();
}
