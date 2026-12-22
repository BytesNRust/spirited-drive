/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the dashboard's mask (DH.FMM / DL.FMM): four run lists, named by the words at +8, that blit_runs copies from the
 * view to the screen. A mod may replace the file, so it is checked before it is used. */
#ifndef TNFS_FMM_H
#define TNFS_FMM_H

#include <stddef.h>
#include <stdint.h>

/* 0 when every list lies inside the `size` bytes and every run reads and writes inside a `width` x `height` screen; else -1. */
int fmm_check(const uint8_t *data, size_t size, int32_t width, int32_t height);

#endif
