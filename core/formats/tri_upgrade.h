/* Action Ware 6 (1996) track geometry, .TRI version 0x10, to the CD's version 0x11 (formats/tri.h).
 *
 * 0x10, offsets from the file start: the 0x2C header of 0x11 (+0x24 = segments x 1364); 600 segment offsets and a second table (neither needed); at 0x12F8 the 2400 x 36
 * byte nodes; at 0x16478 the 600 x 3 byte brightness table; at 0x16B80 the descriptor count, the scenery slots and an "OBJS" chunk as 0x11's "SJBO" one; at 0x1B000 the
 * "TRKD" chunks, one per segment, 1364 bytes apart: a byte, the fence byte and 10 texture ids as in 0x11, then at +48 four rows of 11 points (144 bytes apart), each
 * 3 x i32 absolute 16.16. 0x11 keeps each point as int16 steps of 1/128 m from the one before it (the chain of tri.h's TriRow). */
#ifndef TNFS_TRI_UPGRADE_H
#define TNFS_TRI_UPGRADE_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    TRI_UPGRADE_OK = 0,
    TRI_UPGRADE_ERR_VERSION, /* not version 0x10 */
    TRI_UPGRADE_ERR_SHORT,   /* the file ends before what its header promises */
    TRI_UPGRADE_ERR_COUNTS,  /* segment count, ring length or terrain size out of range */
    TRI_UPGRADE_ERR_OBJECTS, /* the scenery chunk */
    TRI_UPGRADE_ERR_SEGMENT, /* a terrain chunk */
    TRI_UPGRADE_ERR_SPACE    /* dst too small */
} TriUpgradeResult;

/* What a converted track should tell its player. */
typedef struct {
    uint32_t clamped;    /* point steps over int16 (over 256 m) cut short */
    uint32_t ring_gap_m; /* a circuit whose last node is 10 m or more from its first: that distance; 0 otherwise */
} TriUpgradeReport;

/* The size of the 0x11 file for a track of `segments` segments. */
size_t tri_upgrade_size(uint32_t segments);

/* Converts `src` (untrusted) into `dst`. `word_28` is the header word at +0x28, which 0x10 leaves 0: copy it from the CD track the file is based on. On any result but
 * TRI_UPGRADE_OK, *len is not touched. The result opens with tri_open. */
TriUpgradeResult tri_upgrade(const uint8_t *src, size_t size, uint32_t word_28, uint8_t *dst, size_t cap, size_t *len, TriUpgradeReport *report);

const char *tri_upgrade_result_str(TriUpgradeResult result);

#endif
