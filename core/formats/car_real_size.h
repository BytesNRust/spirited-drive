/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The imported cars' real sizes (BYTES-556): each disc draws its cars to a scale of its own, so a listed car is stretched to its
 * real size, times what the 1996 cars' meshes measure against theirs (about 1). The list is measured, not read from a disc. */
#ifndef CAR_REAL_SIZE_H
#define CAR_REAL_SIZE_H

/* `id` is "nfs2-CODE", "nfs3-CODE" or "hs-CODE", the code in lower case. A listed car: `stretch` gets the factors across, up and
 * along for a mesh of 128 units a metre (CarImportIn.stretch), and 1 is returned. Else 0. */
int car_real_size(const char *id, double stretch[3]);

#endif
