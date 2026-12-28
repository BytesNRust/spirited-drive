/* The car page's wide dashboard picture (studio/wide_dash_kit.h): what the page shows and what its buttons do. */
#ifndef TNFS_EDITOR_APP_WIDE_DASH_H
#define TNFS_EDITOR_APP_WIDE_DASH_H

#include "app.h"

#ifdef __cplusplus
extern "C" {
#endif

/* a->wide_own (the car has a dashboard of its own) and a->wide_has (and a wide picture), looked at again for another project
 * and every few seconds: no disk on every frame */
void app_wide_dash_refresh(App *a);
void app_wide_dash_template(App *a);
/* 0 with the reason in a->status */
int app_wide_dash_apply(App *a, const char *png);
void app_wide_dash_remove(App *a);
/* art-source/dash_wide/<STEM>.psd, to paint what is lit at night on the wide sides (dash_psd.h); its mask is made again when it is saved */
void app_wide_dash_mask_psd(App *a);

/* the wipers' window: the lines the picture has, read again on opening */
void app_wide_wipers_open(App *a);
/* a click on the picture at (x, y) of the art: pivot, tip at rest, tip at the top; the third writes the blade. Two blades at most */
void app_wide_wipers_click(App *a, float x, float y);
void app_wide_wipers_clear(App *a);

#ifdef __cplusplus
}
#endif

#endif
