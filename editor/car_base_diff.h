/* What a car clone changed against the car it was cloned from: the card as the clone was born with it and the base's handling (car_handling.h), one row each, for the
 * Changes panel. */
#ifndef TNFS_EDITOR_CAR_BASE_DIFF_H
#define TNFS_EDITOR_CAR_BASE_DIFF_H

#include "car_edit.h"
#include "car_handling.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the card a clone of `base` starts with: "" for what it does not write; colors as the card's paints= line */
typedef struct {
    char value[CE_FIELDS][64];
    char paints[2048];
} CarBorn;

typedef struct {
    int field;    /* CE_* (CE_PAINTS for the colors), -1 for a handling row */
    int setting;  /* CH_*, CH_COUNT for the torque curve, -1 for a card row */
    char text[200];
} CarBaseRow;

enum { CAR_BASE_ROWS = CE_FIELDS + 1 + CH_COUNT + 1 };

/* the card a clone of the car `word` (car_physics_words) is born with, from the game's files `cd`; the colors as car_new_kit writes them in the workspace's cars folder
 * `cars_dir`. 0 when it cannot be told. */
int car_base_born(const char *cd, const char *cars_dir, const char *word, CarBorn *born);

/* the rows that differ, card first; `h` (NULL: no handling rows) holds its base (car_handling_load_base). Returns how many. */
int car_base_diff(const CarEditState *now, const CarBorn *born, const CarHandling *h, CarBaseRow *rows, int cap);

#ifdef __cplusplus
}
#endif

#endif
