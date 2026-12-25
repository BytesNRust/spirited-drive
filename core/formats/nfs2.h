/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the cars of a Need for Speed II SE disc as the player's own copy carries them, for Studio's importer. GAMEDATA/SIM/CARDATA/CARDATA.VIV is a BIGF
 * archive (the one formats/psx_bigf.h reads) with, for each car, <code>.geo (the mesh) and <code>.dat (524 bytes of physics); its traffic and police cars
 * have other sizes of .dat. The names are FEDATA/PC/TEXT/TEXT.<lang>'s. Read only; nothing of the disc is in the repo, and the tests build their own bytes. */
#ifndef TNFS_NFS2_H
#define TNFS_NFS2_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { NFS2_CARS = 40, NFS2_CODE = 8, NFS2_DAT_BYTES = 524 };

/* The disc's traffic (the list after "TRAF" in the game's program) has a mesh and textures and no physics: listed with dat NULL. It has no police. */
typedef struct {
    char code[NFS2_CODE];        /* the member's name without its extension, in lower case: "f355" */
    const uint8_t *geo, *dat;    /* into the archive; geo is NULL when the archive has no mesh for it */
    size_t geo_size, dat_size;
} Nfs2Car;

/* The playable cars of CARDATA.VIV (a .dat of NFS2_DAT_BYTES) and its traffic vehicles (a .geo alone), by code, up to `cap`: how many. 0 with `err` when it is not such an archive or holds none.
 * The archive repeats its cars' .dat members; the first of each is the one taken. The member names are matched without regard to case. */
int nfs2_viv_cars(const uint8_t *viv, size_t size, Nfs2Car *out, int cap, ExchangeError *err);

/* the car's place in the disc's menu, which its menu name and its dashboard (DSHnn.QFS) go by; -1 when the car has none */
int nfs2_menu_place(const char *code);
/* The menu name of the car `code` from TEXT.<lang> into `name` (at most `cap` bytes with its end, plain ASCII with no ':' or ','). 1 when the file gives
 * one; 0 (name "") when the car is not one whose place in the file is known or the file is not a text file. */
int nfs2_car_name(const uint8_t *text, size_t len, const char *code, char *name, size_t cap);

#endif
