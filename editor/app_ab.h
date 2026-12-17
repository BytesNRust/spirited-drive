/* "A/B with the original" of a car or of a whole track (Studio M3): the In-game photo of the project, then the same photo of the game's own car (same track, time, look and ticks, so the same
 * camera), kept as a pair that one window flips between. Included by app.h, which declares the app_ab_* calls. */
#ifndef TNFS_TRACK_EDITOR_APP_AB_H
#define TNFS_TRACK_EDITOR_APP_AB_H

#include "car_export.h"

#include <stdint.h>

typedef enum { AB_IDLE = 0, AB_PROJECT, AB_ORIGINAL } AbStep;   /* which photo the race job is taking */
typedef struct { uint8_t *rgba; int w, h; } AbPhoto;
typedef struct {
    AbStep step;
    const ExportCar *car;   /* the game's car of the pair */
    char stem[8];       /* a whole track's pair: the CD stage it was cloned from ("" for a car's pair) */
    unsigned node;      /* and that stage's node the original's photo is taken at */
    int light;          /* a retouched light's pair: the photos are the Track light window's job (LightUi::ab) */
    AbPhoto photo[2];   /* [0] the original, [1] the project; rgba NULL for none */
    int open;           /* the window is up, both photos taken */
    int project;        /* the one shown: 1 the project's, 0 the original's */
    int serial;         /* changes when the photos do (the window's textures) */
} AppAb;

#endif
