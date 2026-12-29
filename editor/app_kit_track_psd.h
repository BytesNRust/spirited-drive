/* A whole track's texture PSDs while the kit is open (kit_track_psd.h): made from the Look step, and followed in the background when one is saved. */
#ifndef TNFS_EDITOR_APP_KIT_TRACK_PSD_H
#define TNFS_EDITOR_APP_KIT_TRACK_PSD_H

#include "app.h"

#ifdef __cplusplus
extern "C" {
#endif

/* every frame, `now` in seconds: looks at the stages' art-source/textures now and then and makes what a save left behind (kit_track_psd_sync). 1 while working */
int app_kit_track_psd_poll(App *a, double now);
/* The PSD of every texture of stage `stage` that has none, in the background. 0 with why in the status. */
int app_kit_track_psd_make_all(App *a, int stage);
/* waits for work in hand: the editor closes, or something else is about to write the kit's pictures or masks */
void app_kit_track_psd_stop(App *a);
int app_kit_track_psd_working(void);   /* 1 while work in hand may still write the kit */
/* The PSD of `name` ("slot_07", "scenery_02") from the open stage's own pictures, for the Masks panel. 0 with why. */
int app_kit_track_psd_make_one(App *a, int stage, const char *name, char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif
#endif
