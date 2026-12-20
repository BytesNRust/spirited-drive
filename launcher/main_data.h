#ifndef MAIN_DATA_H
#define MAIN_DATA_H
/* The Manager's data-folder steps, run from main.c's loop (main_data.c). */
#include <SDL3/SDL.h>
#include <stddef.h>

#include "game/sys/data_folder.h"
#include "manager_ui.h"

void manager_data_folder_step(Manager *m, int scripted);
void manager_copy_step(Manager *m, int scripted, int new_install, const char *data);
void manager_relocate_step(Manager *m, DataMove **move, char *player, size_t cap, const char *given);
void manager_data_choice_step(Manager *m, int scripted, char *player, size_t cap, const char *given);

/* main.c's readers and printers the steps use, and what a first start counts */
void manager_setup_read(Manager *m, const char *given);
void manager_setup_print(const Manager *m);
void manager_editions_read(Manager *m);
void manager_count_first_start(void);
extern Uint64 manager_copy_began;   /* when Setup opened, for the seconds it reports */

#endif
