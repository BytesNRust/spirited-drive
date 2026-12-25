/* A preview's files (car_preview.h PreviewFiles) read off the window's thread before the preview is made: the car file and the masks are read into the files kept by a job, so the panel's own
 * car_preview_make / model_scene_open_painted that follows reads nothing from the disk (a slow or network disk must never freeze the window). No window. */
#ifndef TNFS_TRACK_EDITOR_PREVIEW_WARM_H
#define TNFS_TRACK_EDITOR_PREVIEW_WARM_H

#include "car_preview.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PreviewWarm PreviewWarm;   /* one a PreviewFiles */

PreviewWarm *preview_warm_new(void);
void preview_warm_free(PreviewWarm *w);   /* waits for a read going on */
/* 1: `files` holds what `in` reads (or the read cannot be done apart): make the picture now. 0: being read, ask again next frame; until then `files` is the job's own: not stamped, not read.
 * `stamp` as preview_files_stamp takes it, which this calls. A quick disk answers 1 at once. `in` is copied (its edit must be NULL). */
int preview_warm(PreviewWarm *w, PreviewFiles *files, const char *stamp, const PreviewIn *in);

#ifdef __cplusplus
}
#endif
#endif
