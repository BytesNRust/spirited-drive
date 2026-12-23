/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the cars of Gran Turismo 2, read only: the tables of carparam/<language>_gtmode_data.dat (container "GTDTl", 31 tables of fixed records)
 * and the strings of carparam/<language>_unistrdb.dat ("WSDB"), both already unpacked. A car record names by index the stock part in each
 * table; only those are read. Every index and size is bounded before use: the files come from outside. */
#ifndef TNFS_GT2_CARS_H
#define TNFS_GT2_CARS_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { GT2_GEARS = 7, GT2_TORQUE_POINTS = 16 };

typedef enum { GT2_DRIVE_FR, GT2_DRIVE_FF, GT2_DRIVE_4WD, GT2_DRIVE_MR, GT2_DRIVE_RR } Gt2Drive;

typedef struct {
    char code[6];   /* the car's five letters: carobj/<code>.cdo */
    char name[96];  /* UTF-8, without the maker */
    int year;       /* two digits; 0 for a race car */
    Gt2Drive drive;
    float mass_kg, front_share /* 0..1 of the weight */, wheelbase_m;
    int n_gears;    /* forward */
    float reverse, gears[GT2_GEARS], final_drive;
    int n_torque;
    float rpm[GT2_TORQUE_POINTS], torque_nm[GT2_TORQUE_POINTS];
    float redline_rpm;
    int power_ps;
    int sound_id;        /* engine/NNNNN_*.es; 0 for none */
    float tire_radius_m; /* of a driven wheel */
} Gt2Car;

typedef struct {
    Gt2Car *cars;
    int n_cars;
} Gt2Cars;

/* 1, or 0 with a reason in `err` (and nothing to free) */
int gt2_cars_read(const uint8_t *tables, size_t tables_len, const uint8_t *strings, size_t strings_len, Gt2Cars *out, ExchangeError *err);
void gt2_cars_free(Gt2Cars *cars);
/* m/s, estimated: the game keeps no top speed. The lower of the redline in the longest gear and what the power pushes against the air. */
float gt2_car_top_speed(const Gt2Car *car);

#endif
