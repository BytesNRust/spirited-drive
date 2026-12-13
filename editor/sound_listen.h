/* The car's Sound from with «Listen»: the game mixes that engine into <kit>/build/listen/<word>.wav (tnfs --engine-sound, engine_audition.h) in the background,
 * and Studio plays it when it is done. */
#ifndef TNFS_TRACK_EDITOR_SOUND_LISTEN_H
#define TNFS_TRACK_EDITOR_SOUND_LISTEN_H

#include "app.h"

#ifdef __cplusplus
extern "C" {
#endif

/* starts it for the sound_from word `word`; what happens is told in a->status */
void sound_listen_start(App *a, const char *word);
/* each frame: 1 while the game still runs; when it ends the sound is played (or the reason told) */
int sound_listen_poll(App *a);

#ifdef __cplusplus
}
#endif

#endif
