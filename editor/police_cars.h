/* The police cars a track can name (its card's police_car=, track_piece.h): the police=yes cars among the workspace's projects, and the list
 * of ids ticked and unticked. Pure C; no window. */
#ifndef TNFS_EDITOR_POLICE_CARS_H
#define TNFS_EDITOR_POLICE_CARS_H

#include "formats/mod_ini.h"

#include <stddef.h>

typedef struct {
    char id[MOD_INI_ID_MAX + 1];
    char name[96];
} PoliceCarRow;

/* the police cars of <workspace>/cars, by name; at most `cap`. Reads the disk: not for every frame. */
int police_cars_scan(const char *workspace, PoliceCarRow *rows, int cap);

/* `list` is ids after commas, as the card has it */
int police_list_count(const char *list);
int police_list_has(const char *list, const char *id);
/* `id` named (`on`) or not: 0 and `list` as it was when the card takes no more */
int police_list_set(char *list, size_t cap, const char *id, int on);

#endif
