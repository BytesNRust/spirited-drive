/* What Import lists from the player's Action Ware 6 folder (aw6_scan.h): a row for each project it can make (aw6_import.h), and the ticked rows imported one at a time. */
#ifndef TNFS_EDITOR_AW6_LIST_H
#define TNFS_EDITOR_AW6_LIST_H

#include "aw6_import.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int entry, tri;      /* in the list's scan: the TRI the import is asked for */
    char base[4];        /* the CD track it is made over, "" for none known */
    char stages[16];     /* the stages the disc has of it, "1, 2"; "" for a circuit */
    char state[160];     /* why it cannot be imported, "" when it can */
    char result[256];    /* what its import did, "" until it was tried */
    int ticked;
} Aw6Row;

typedef struct {
    Aw6Scan scan;
    Aw6Row *row;
    int count;
} Aw6List;

/* The rows of the folder `aw6` over the CD's files `cd`. Reads every TRI: not for every frame. 1 with `out` (aw6_list_free), 0 with `why`. */
int aw6_list_open(const char *aw6, const char *cd, Aw6List *out, char *why, size_t why_cap);
void aw6_list_free(Aw6List *list);
/* how many rows are ticked, can be imported and have not been tried */
int aw6_list_waiting(const Aw6List *list);
/* Imports the first of them into `tracks_dir` and says what happened in its `result`; 0 when there was none. */
int aw6_list_import_next(Aw6List *list, const Aw6From *from, const char *tracks_dir);

#ifdef __cplusplus
}
#endif

#endif
