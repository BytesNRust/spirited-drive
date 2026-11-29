/* port (Studio's Model window): lighter tones of a car's paint in its own palette. The race shines a car with its screen's palette, which holds
 * (or, with car_colours, is given) lighter tones of the paint; the Model shines it with the car file's own 256 colours, which the textures can fill,
 * so every highlight of a saturated paint is one colour. Here a few entries are freed, the unused ones the shine takes nothing from and then near
 * duplicates merged, and the lifts the envmap asks of the paint (car_envmap_want) are written into them. The caller draws a copy of the textures
 * through `remap`: the car file is untouched. */
#ifndef TNFS_CAR_TONES_H
#define TNFS_CAR_TONES_H

#include <stdint.h>

enum {
    CAR_TONES_ENTRIES = 20,    /* the entries freed for tones, at most (unused ones past this are used too, up to it) */
    CAR_TONES_MERGE_GAP = 12   /* two colours are merged only when no channel (8 bits) differs by more: three of the screen's 6-bit steps */
};

typedef struct {
    uint8_t palette[768];   /* `palette` with the tones in the freed entries */
    uint8_t remap[256];     /* the entry a texel of entry i is drawn with: i but for the merged ones */
    int tones, merged;      /* the tones written; the used entries merged into another */
} CarTones;

/* `palette` (768 bytes, 8-bit RGB of 6-bit colours), `uses[e]` the texels of entry e, `paint[e]` those of them the masks call paint (only these get
 * tones: a lamp's or a trim's colour does not), `keep[e]` 1 for an entry that must stay as it is (a flat polygon's colour); 0xfa and up are always
 * kept. A car with no saturated paint to lift, or with nothing to free, comes back as it was. */
void car_tones_make(const uint8_t palette[768], const uint32_t uses[256], const uint32_t paint[256], const uint8_t keep[256], CarTones *out);

#endif
