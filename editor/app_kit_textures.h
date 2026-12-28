/* A car kit's texture PSDs saved while the car is open: the banks and masks of art-generated are made from them again, in the background (car_kit.h). */
#ifndef TNFS_EDITOR_APP_KIT_TEXTURES_H
#define TNFS_EDITOR_APP_KIT_TEXTURES_H

#include "app.h"

/* every frame, `now` in seconds: looks at art-source/textures now and then, converts what a save left behind and reads the car's lists again. 1 while converting */
int app_kit_textures_poll(App *a, double now);
/* waits for a conversion in hand: the editor closes, or something else is about to write art-generated */
void app_kit_textures_stop(App *a);
/* 1 while a conversion's thread may still write art-generated (not joined yet) */
int app_kit_textures_writing(void);

#endif
