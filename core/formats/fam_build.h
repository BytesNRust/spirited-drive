/* A track's art file (FAM) built from pictures: the terrain textures of a stage, its horizon and its scenery textures. The file is the
 * "wwww" tree of formats/chunk.h: child 0 the terrain (a table with one SHPI bank per texture id, the bank n filling the slots n*3+L),
 * child 1 the scenery (a table, one bank per scenery texture), child 2 the horizon (one SHPI bank with its "horz" picture), child 3 the
 * scenery objects (a table of "wwww" {ORIP, SHPI} pairs, empty unless the source gives one). Every bank is laid out by shpi_build (formats/shpi_build.h) and holds the stage's palette as its
 * "!pal" entry; the palette is shared, one 256-colour palette quantised from every picture (fam_image.h). A terrain bank has the
 * letters A, B and C, each with the variants 000 to 007 at the sizes of the CD's own stage (fam_build.c); the variants are the one
 * texture resampled, so the far ones are small. A stage needs two terrain banks at least: with one the game takes it for a circuit. */
#ifndef TNFS_FAM_BUILD_H
#define TNFS_FAM_BUILD_H

#include "formats/exchange.h"
#include "formats/fam_image.h"
#include "formats/fam_spec.h"   /* FAM_LETTER_* */

#include <stddef.h>
#include <stdint.h>

enum { FAM_VARIANTS = 8, FAM_LETTERS = 3, FAM_FENCE_VARIANTS = 2 };
enum { FAM_BANK_FILLER = 2 };   /* FamSource.terrain_fence */

typedef struct {
    const FamPicture *terrain;   /* terrain[i] is texture id i */
    size_t terrain_count;
    const FamPicture *scenery;   /* scenery[i] is the scenery texture i; may be empty */
    size_t scenery_count;
    const FamPicture *horizon;   /* the sky and the background: required */
    const unsigned *terrain_letters;   /* terrain_letters[i]: the FAM_LETTER_ bits (fam_spec.h) bank i holds; NULL: all three for every bank */
    const unsigned char *terrain_fence;   /* terrain_fence[i] 1: bank i is a fence's, each letter 000 at 64 x 64 and 001 at 80 x 40 as the CD's AL1
                                             bank 16 (the game takes 001 for the 002..007 it does not find, track_art.c); NULL: none.
                                             FAM_BANK_FILLER: a fence's bank no row draws, kept only for the banks after it: 8 x 8 */
    const uint8_t *objects;      /* child 3 of another FAM, copied as it is (its offsets are its own); NULL: an empty table */
    size_t objects_size;
    int per_letter;              /* 1: terrain holds three pictures a bank, terrain[n * 3 + letter] (terrain_count stays the banks') */
    int16_t horizon_place[4];    /* the horizon entry's four header words, as another FAM stores them: [1] is the sky's rows above the
                                    horizon line (game/race/horizon.h) */
    int small_terrain;           /* 1: a terrain picture no wider than 64 (a disc's own small texture) keeps its near variant 000 at 64 x 128 and has no
                                    001 (the game takes 000 for it): the upscaled 128 x 256 is 32 KB a letter of the file's room */
    int added;                   /* 1: an added track's art, read by the port whole: up to PIECE.FILE_SIZE, not the CD's FAM.FILE_SIZE */
    const FamPicture *seen;      /* pictures shown on the stage that are no bitmap of it (its objects'): the palette keeps their saturated colours */
    size_t seen_count;
} FamSource;

/* The FAM bytes (malloc'd, free with free()). 0 with the reason in `err`: no horizon, fewer than 2 terrain textures, more than the
 * game holds (terrain 48, scenery 63, both 96: validate limits, formats/limits.h), or a file over the 0x162400 bytes the game reads. */
int fam_build(const FamSource *src, uint8_t **out, size_t *out_len, ExchangeError *err);
/* The FAM `fam` with the scenery object `pair` (a "wwww" of an ORIP and its SHPI) after the ones it has: the new object's number is the old
 * count, its pictures told in the stage's palette (the game paints a model with it,
 * whatever the model's bank says). The terrain, scenery and horizon are the same bytes. 0 with why in `err`: not a FAM or an object, more objects than an added track's art
 * holds (PIECE.OBJECTS; both callers make one), or a file over PIECE.FILE_SIZE. *out is malloc'd. */
int fam_object_add(const uint8_t *fam, size_t len, const uint8_t *pair, size_t pair_len, uint8_t **out, size_t *out_len, ExchangeError *err);

#endif
