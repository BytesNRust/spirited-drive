/* A car kit's texture as one PSD (art-source/textures): the layer "texture", painted by hand, and on body textures the layer "mask". From it
 * the bank's indexed bitmap and the mask's classes are made. A PSD holds colours, not palette indexes, and a car's palette repeats colours: the
 * indexes come back by the rules of kit_texture_indices, with the original ones (`base`) where colour alone cannot say. Pure. */
#ifndef TNFS_KIT_TEXTURES_H
#define TNFS_KIT_TEXTURES_H

#include <stddef.h>
#include <stdint.h>

/* The indexes of `n` pixels of `rgba` in the palette `pal` (256 x RGB, 8 bits): alpha under 128 is 255; else base[k] when `base` is there and its
 * colour is the pixel's (255 never is); else the lowest index 0..254 of exactly that colour; else the nearest of 0..249. */
void kit_texture_indices(const uint8_t *rgba, size_t n, const uint8_t pal[768], const uint8_t *base, uint8_t *indices);

/* 1 when those rules without a base do not give `indices` back: the originals must be kept beside the PSD */
int kit_texture_needs_base(const uint8_t *indices, size_t n, const uint8_t pal[768]);

/* The PSD of a texture: "texture" (index 255 transparent) and, with `mask_layer`, "mask" at half opacity, painted with each class's colour, or
 * empty when `classes` (w x h) is NULL. malloc'd; NULL when w or h is not 1..8192 or memory is out. */
uint8_t *kit_texture_psd(const uint8_t *indices, uint32_t w, uint32_t h, const uint8_t pal[768], int mask_layer, const uint8_t *classes, size_t *len);

typedef struct {
    uint8_t *rgba;   /* w x h x 4: the "texture" layer on the canvas, clear where it has no pixels */
    uint8_t *mask;   /* w x h classes (car_mask_codec.h); NULL when there is no "mask" layer or nothing is painted in it: no mask file */
} KitPsd;

/* Reads the PSD of a texture of w x h. 0 with `why` set (English, one line) when it is not readable, is of another size, has no "texture" layer,
 * has another layer with pixels showing (it would be ignored), or a layer mask on "texture" or "mask"; `out` then holds nothing. */
int kit_psd_read(const uint8_t *bytes, size_t len, uint32_t w, uint32_t h, KitPsd *out, char *why, size_t why_cap);

void kit_psd_free(KitPsd *psd);

#endif
