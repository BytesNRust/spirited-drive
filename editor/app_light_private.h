/* What app_light.c (the session and its files) and app_light_run.c (the runs of the game) share. */
#ifndef TNFS_APP_LIGHT_PRIVATE_H
#define TNFS_APP_LIGHT_PRIVATE_H

#include "app.h"

void app_light_error(App *a, const char *text);
void app_light_masks(App *a);
void app_light_changed(App *a);

#endif
