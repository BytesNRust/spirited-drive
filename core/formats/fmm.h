/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the dashboard's mask (DH.FMM / DL.FMM): four run lists, named by the words at +8, that blit_runs copies from the
 * view to the screen. A mod may replace the file, so it is checked before it is used. */
#ifndef TNFS_FMM_H
#define TNFS_FMM_H

#include <stddef.h>
#include <stdint.h>

/* 0 when every list lies inside the `size` bytes and every run reads and writes inside a `width` x `height` screen; else -1. */
int fmm_check(const uint8_t *data, size_t size, int32_t width, int32_t height);

/* The rows of the view the four lists copy from: one past the lowest row any run writes; 0 for none, or a file fmm_check refuses. */
int32_t fmm_view_floor(const uint8_t *data, size_t size, int32_t width, int32_t height);

/* The same for the one run list at `offset` (a MASKHI.Bxx part). */
int fmm_list_check(const uint8_t *data, size_t size, size_t offset, int32_t width, int32_t height);

/* The same for an .MMB: the twelve lists its words from +8 name. */
int mmb_check(const uint8_t *data, size_t size, int32_t width, int32_t height);

#endif
