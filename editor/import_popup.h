/* Import on My projects: the tracks of the player's Action Ware 6 folder (Settings > Sources), the ones ticked made into projects (aw6_list.h). */
#ifndef TNFS_EDITOR_IMPORT_POPUP_H
#define TNFS_EDITOR_IMPORT_POPUP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app.h"

#include <SDL3/SDL.h>

#ifdef __cplusplus
}
#endif

void import_popup(App *a, SDL_Renderer *ren);
// waits for a car still being converted (Studio is closing): its files are written whole
void import_popup_close(void);
/* 1 while the window says a disc or folder is still being read (it keeps drawing meanwhile) */
#ifdef __cplusplus
extern "C" {
#endif
int import_popup_reading(void);
#ifdef __cplusplus
}
#endif

#endif
