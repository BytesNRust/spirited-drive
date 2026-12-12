/* The one wizard's window (wizard.h): "New project" (a car or a track, the base it starts as, a name) and "Retouch an original" (Edit tweak's list). Create and Open run the
 * same creators as before (app_new_car_named, app_new_track_named, app_export_original_track, app_tweak_open_row). */
#ifndef TNFS_EDITOR_WIZARD_POPUP_H
#define TNFS_EDITOR_WIZARD_POPUP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app.h"

#ifdef __cplusplus
}
#endif

void wizard_popup(App *a);

#endif
