/* What Import lists from the player's Need for Speed III disc (studio/nfs3.h): a row for each of its cars, and the ticked rows made into
 * projects one at a time (car_new_kit.h). */
#ifndef TNFS_EDITOR_NFS3_LIST_H
#define TNFS_EDITOR_NFS3_LIST_H

#include "studio/nfs3.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { NFS3_LIST_CARS = 128 };

typedef struct {
    Nfs3Entry car;
    char result[256];    /* what its import did, "" until it was tried */
    int ticked;
} Nfs3Row;

typedef struct {
    Nfs3Row *row;
    int count;
} Nfs3List;

/* The rows of the disc at `disc`. Reads every car: not for every frame. 1 with `out` (nfs3_list_free), 0 with `why`. */
int nfs3_list_open(const char *disc, Nfs3List *out, char *why, size_t why_cap);
void nfs3_list_free(Nfs3List *list);
/* how many rows are ticked, can be imported and have not been tried */
int nfs3_list_waiting(const Nfs3List *list);
/* Imports the first of them into `cars_dir` over the car of `donor` and says what happened in its `result`; 0 when there was none. */
int nfs3_list_import_next(Nfs3List *list, const char *disc, const char *cd, const char *port, const char *cars_dir, const char *donor, int wheel_size);

#ifdef __cplusplus
}
#endif

#endif
