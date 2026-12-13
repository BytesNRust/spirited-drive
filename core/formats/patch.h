/* The patch files of a format 2 mod (.sdp; docs/modding/mod-format.md): what turns a file of the player's CD into the mod's own, so the zip carries only what
 * differs. Pure C: bytes in, bytes out. */
#ifndef TNFS_PATCH_H
#define TNFS_PATCH_H

#include <stddef.h>
#include <stdint.h>

/* The patch that turns `base` into `target`, malloc'd into `*out` (free it). 1, or 0 with `why` (out of memory, or a file over the limit of a zip entry). */
int patch_make(const uint8_t *base, size_t base_size, const uint8_t *target, size_t target_size, uint8_t **out, size_t *out_size, char *why, size_t why_cap);

/* The target the patch makes of `base`, malloc'd into `*out` (free it; never NULL on success). 1, or 0 with `why`: the base is not the one the patch names,
 * the patch is cut short or damaged, or what it wrote is not the target it names. Nothing is allocated for a refused patch. */
int patch_apply(const uint8_t *base, size_t base_size, const uint8_t *patch, size_t patch_size, uint8_t **out, size_t *out_size, char *why, size_t why_cap);
/* The patch alone, its base not at hand: it names a base of `base_size` bytes with the digest `base_hex`, what it makes (`target_size`) is within the
 * limit of a zip entry and its operations are sound. 1, or 0 with `why`. */
int patch_check(const uint8_t *patch, size_t patch_size, size_t base_size, const char *base_hex, size_t *target_size, char *why, size_t why_cap);

#endif
