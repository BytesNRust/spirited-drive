/* What Import lists from one of the player's car discs (studio/nfs3.h, studio/nfs2.h, studio/od1.h, studio/gt2.h): a row for each of its cars, and the ticked rows made into
 * projects one at a time (car_new_kit.h). */
#ifndef TNFS_EDITOR_DISC_LIST_H
#define TNFS_EDITOR_DISC_LIST_H

#include "car_new_kit.h"
#include "studio/disc_car.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { DISC_LIST_CARS = 1024 };
enum { DISC_NFS3, DISC_NFS2, DISC_OD1, DISC_GT2, DISC_KINDS };

typedef struct {
    DiscCar car;
    char result[256];    /* what its import did, "" until it was tried */
    int ticked;
} DiscRow;

typedef struct {
    DiscRow *row;
    int count;
    int kind;            /* DISC_* */
} DiscList;

/* The rows of the disc at `disc`. Reads every car: not for every frame. 1 with `out` (disc_list_free), 0 with `why`. */
int disc_list_open(int kind, const char *disc, DiscList *out, char *why, size_t why_cap);
void disc_list_free(DiscList *list);
/* how many rows are ticked, can be imported and have not been tried */
int disc_list_waiting(const DiscList *list);
/* Imports the first of them into `cars_dir` over the car of `donor` and says what happened in its `result`; 0 when there was none.
 * `wheel_size` is for the Need for Speed discs, `interior` for High Stakes cars. */
int disc_list_import_next(DiscList *list, const char *disc, const char *cd, const char *port, const char *cars_dir, const char *donor, int wheel_size,
                          const CarInterior *interior);

#ifdef __cplusplus
}
#endif

#endif
