/* The car page's own dashboard (studio/dash_new.h): the two pictures and dash.ini in the car's art-source/dash_own, the points its
 * window moves, and Make. */
#ifndef TNFS_EDITOR_APP_DASH_OWN_H
#define TNFS_EDITOR_APP_DASH_OWN_H

#include "app.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { DASH_OWN_SCREEN, DASH_OWN_WHEEL };

/* a->dash_own for the car open: its points (dash.ini, or where they start) on another project, which pictures it has every few seconds */
void app_dash_own_refresh(App *a);
/* the points window asked for */
void app_dash_own_open(App *a);
/* the path of the car's `which` picture into `out` */
void app_dash_own_path(const App *a, int which, char *out, size_t cap);
/* `png` kept as the car's `which` picture; 0 with the reason in a->status */
int app_dash_own_picture(App *a, int which, const char *png);
/* dash.ini written with a->dash_own.p; 0 with the reason in a->status when the points would not read back */
int app_dash_own_save(App *a);
/* the car's four dashboard files made; 0 with the reason in a->status. A car that has a dashboard is asked about first
 * (a->dash_own.ask), and made when `replace`. */
int app_dash_own_make(App *a, int replace);

#ifdef __cplusplus
}
#endif

#endif
