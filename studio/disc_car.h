/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A car of one of the player's own game discs, as Studio's Import lists it. */
#ifndef TNFS_STUDIO_DISC_CAR_H
#define TNFS_STUDIO_DISC_CAR_H

typedef struct {
    char code[16];
    char name[64];    /* the disc's, else the code */
    char why[160];    /* why it cannot be read, "" when it can */
    int high_stakes;  /* a High Stakes car: its cabin is apart from the body, so it can be left out */
} DiscCar;

#endif
