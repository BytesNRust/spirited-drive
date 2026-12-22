/* What the race's dashboard load needs of a cockpit bank (SIMDATA/DASH/<stem>DH.FSH), checked before a car piece that brings its own is
 * taken (car_piece_check): a bank that passes is one cockpit_load takes and the HUD draws. */
#ifndef TNFS_COCKPIT_BANK_H
#define TNFS_COCKPIT_BANK_H

#include <stddef.h>
#include <stdint.h>

/* 1 when the `size` bytes at `data` are a cockpit: a shape bank (shape_bank_valid) with the 640 x 480 'dash', its ten points inside it
 * (the first two the mirror's corners) and its palette ('!pal', or the block after its pixels), 'tach' and 'sped' with their marks, 'gate'
 * with its 7 to 9 places, 'gbak', 'smlt', 'smdk', 'bglt', 'bgdk' and 'wstr'; with `digits`, 'num0'..'num9' and 'numb' too. 0 with what
 * is missing (English) in `why`. */
int cockpit_bank_check(const uint8_t *data, size_t size, int digits, char *why, size_t why_cap);
/* only what the race refuses when it loads a dashboard's bank: shape_bank_valid and, with a 'dash' shape, its ten points */
int cockpit_bank_load_check(const uint8_t *data, size_t size, char *why, size_t why_cap);

#endif
