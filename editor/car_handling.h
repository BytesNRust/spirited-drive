/* The Handling step's values: one number of one row of a car kit's specs/specs.tsv (pdn 0, the PBS performance record) or specs/pdn.tsv (pdn 1), and what the game's eight cars
 * hold in that place. A row is "offset, name, type, values..." (formats/record_exchange.h); `index` picks one value of an array row. Byte rows (the grip tables) have no number. */
#ifndef TNFS_EDITOR_CAR_HANDLING_H
#define TNFS_EDITOR_CAR_HANDLING_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 1 with *value; 0 when the kit has no such file, row or place in the row. */
int car_handling_get(const char *kit, int pdn, const char *name, int index, long long *value);

/* Writes `value` there and leaves every other byte of the file as it is. 0 with `why`, the file as it was, when there is no such place or the row's type cannot hold the value. */
int car_handling_set(const char *kit, int pdn, const char *name, int index, long long value, char *why, size_t why_cap);

/* The smallest and largest that place holds over the eight cars in the game's files `cd`. 0 when none of them has it. */
int car_handling_range(const char *cd, int pdn, const char *name, int index, long long *lo, long long *hi);

#ifdef __cplusplus
}
#endif

#endif
