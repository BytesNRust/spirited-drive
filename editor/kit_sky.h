/* The sky of a whole track's stage: the values of stage<n>/info.txt (game/race/track_info.h), read and changed one line at a time, the
 * comments and the other lines kept byte for byte. The two sky colours have no field: the port fills the sky from the horizon picture.
 * Reads and writes the kit only. */
#ifndef TNFS_EDITOR_KIT_SKY_H
#define TNFS_EDITOR_KIT_SKY_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    KIT_SKY_HORIZON_OFFSET,   /* ring y offset: bigger puts the horizon further down */
    KIT_SKY_HORIZON_HEIGHT,
    KIT_SKY_RING,             /* 0 or 1: the 3D sky ring */
    KIT_SKY_RADIUS,           /* the ring's, of the far one */
    KIT_SKY_HEIGHT,
    KIT_SKY_VERT,
    KIT_SKY_Z,
    KIT_SKY_RED,              /* the midday tint: an added track races at midday */
    KIT_SKY_GREEN,
    KIT_SKY_BLUE,
    KIT_SKY_SATURATION,
    KIT_SKY_BRIGHTNESS,
    KIT_SKY_FIELDS
} KitSkyField;

enum { KIT_SKY_TEXT_MAX = 4096, KIT_SKY_STAGES = 8 };

typedef struct {
    char text[KIT_SKY_TEXT_MAX];   /* the file as read */
    size_t size;
    int value[KIT_SKY_FIELDS];
} KitSky;

/* The range a field takes. */
void kit_sky_range(KitSkyField field, int *low, int *high);

/* stage<stage>/info.txt (stage from 1). 0 with `why` filled on failure: no file, too long, or short of a field's line. */
int kit_sky_read(const char *kit, int stage, KitSky *out, char *why, size_t why_cap);

/* Writes `value` (clamped to the range) into the field's line and reads the file back into `sky`; 0 with `why` on failure. KIT_SKY_RING 0
 * also clears the last flag, which would turn the ring on again. */
int kit_sky_set(const char *kit, int stage, KitSkyField field, int value, KitSky *sky, char *why, size_t why_cap);

/* Writes `text` (a KitSky's, as read earlier) back over the file. */
int kit_sky_put_back(const char *kit, int stage, const char *text, size_t size, char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif

#endif
