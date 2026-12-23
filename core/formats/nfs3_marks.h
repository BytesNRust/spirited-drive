/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which lane mark of a Need for Speed III track (formats/nfs3_frd.h) lies at a place, and where across it: a grid over the marks. */
#ifndef TNFS_NFS3_MARKS_H
#define TNFS_NFS3_MARKS_H

#include "formats/nfs3_frd.h"

typedef struct Nfs3Marks Nfs3Marks;

/* the grid over frd's marks (free with nfs3_marks_free; keeps `frd`); NULL when out of memory */
Nfs3Marks *nfs3_marks_new(const Nfs3Frd *frd);
void nfs3_marks_free(Nfs3Marks *marks);

/* 1 and the mark at (x, z) within 2 m of near_y, *across from one long side (0) to the other (1); 0 with none */
int nfs3_marks_at(const Nfs3Marks *marks, double x, double z, double near_y, int *mark, double *across);

#endif
