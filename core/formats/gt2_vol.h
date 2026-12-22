/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the files of Gran Turismo 2's GT2.VOL (magic GTFS), read only. Its layout: u16 offsets and u16 names at byte 8; from byte 16 one u32
 * per offset, whose low 11 bits are the unused bytes at that file's end; offset 1 is the table of names, 32 bytes each (i32 date, i16 offset
 * number, flags 1 directory, 0x80 last of its list, a name of 25 bytes). The lists follow one another, a folder's subfolders first. */
#ifndef TNFS_GT2_VOL_H
#define TNFS_GT2_VOL_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { GT2_VOL_PATH = 96 };

/* `n` bytes from `off` of the volume into `buf`; 1, or 0 when they cannot all be read */
typedef int (*Gt2VolRead)(void *ctx, uint64_t off, void *buf, size_t n);

typedef struct {
    char path[GT2_VOL_PATH];   /* "carobj/a-a7r.cdo.gz", as the volume spells it */
    uint32_t at, size;         /* where its bytes are in the volume */
} Gt2VolEntry;

typedef struct {
    Gt2VolRead read;
    void *ctx;
    Gt2VolEntry *entries;
    size_t count;
} Gt2Vol;

/* The list of the files of a volume of `size` bytes; `read` and `ctx` are kept for gt2_vol_get. */
int gt2_vol_open(Gt2VolRead read, void *ctx, uint64_t size, Gt2Vol *out, ExchangeError *err);
void gt2_vol_close(Gt2Vol *vol);

/* the file at `path`, matched without regard to case, or NULL */
const Gt2VolEntry *gt2_vol_find(const Gt2Vol *vol, const char *path);

/* The file's bytes (malloc'd), a gzip one ("*.gz") unpacked. NULL with a reason in `err`. */
uint8_t *gt2_vol_get(const Gt2Vol *vol, const Gt2VolEntry *e, size_t *len, ExchangeError *err);

#endif
