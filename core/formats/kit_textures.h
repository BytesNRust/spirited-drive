/* A car kit's texture as one PSD (art-source/textures): the layer "texture", painted by hand, and on body textures the layer "mask". From it
 * the bank's indexed bitmap and the mask's classes are made. A PSD holds colours, not palette indexes, and a car's palette repeats colours: the
 * indexes come back by the rules of kit_texture_indices, with the original ones (`base`) where colour alone cannot say. Pure. */
#ifndef TNFS_KIT_TEXTURES_H
#define TNFS_KIT_TEXTURES_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

/* The indexes of `n` pixels of `rgba` in the palette `pal` (256 x RGB, 8 bits): alpha under 128 is 255; else base[k] when `base` is there and its
 * colour is the pixel's (255 never is); else the lowest index 0..254 of exactly that colour; else the nearest of 0..249. Returns how many pixels took
 * that last one. */
size_t kit_texture_indices(const uint8_t *rgba, size_t n, const uint8_t pal[768], const uint8_t *base, uint8_t *indices);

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

/* The same for a track texture's PSD, which may also have a "color" layer (its lit areas' night colour, psd_mask.h): not part of the texture, not refused. */
int kit_psd_read_track(const uint8_t *bytes, size_t len, uint32_t w, uint32_t h, KitPsd *out, char *why, size_t why_cap);
void kit_psd_free(KitPsd *psd);

/* The kit's textures made from their PSDs: for each NAME.psd of `src` (a name with a second dot is a saved copy, not a source), `bank`'s NAME.png
 * is written again as an indexed PNG with `pal`, the indexes by kit_texture_indices with NAME.base.png of `src` when there; a painted mask is added
 * to `masks` as LABEL<mask_suffix>_mask.png (NAME without its NNNN_: what the game reads) (mask_suffix "" near, "_lo" far). 0 with the file in `err`: a PSD that does not read, or has no texture
 * in the bank. `moved` (NULL: not asked) is increased by the pixels that took the nearest colour. */
int kit_textures_convert(FileSet *bank, const uint8_t pal[768], const FileSet *src, const char *mask_suffix, FileSet *masks, uint32_t *moved,
                         ExchangeError *err);

/* The other way, for a kit being made: each NAME.png of `bank` gets NAME.psd in `textures`, with its mask (`masks`: LABEL<mask_suffix>_mask.png)
 * painted in the "mask" layer of a body texture (or of any that has one), and NAME.base.png where the colours alone do not give its indexes back. */
int kit_textures_make(FileSet *textures, const FileSet *bank, const uint8_t pal[768], const FileSet *masks, const char *mask_suffix, ExchangeError *err);

#endif
