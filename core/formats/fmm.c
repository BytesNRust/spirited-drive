/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/fmm.h"

enum { LISTS = 4, LISTS_AT = 8, MMB_LISTS = 12, BLOCKS_AT = 8, STEP_AT = 0xc, FIRST_AT = 0x14, RUN_SIZE = 8, BLOCK_SHIFT = 16 };

static uint32_t u16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return u16(p) | u16(p + 2) << 16; }

/* blit_runs' walk: a run that passes the end of a row goes on at the start of the next source and destination rows. */
static int run_fits(int64_t from, int64_t to, int64_t count, uint32_t step, int64_t width, int64_t screen)
{
    if (from < 0 || from >= screen || to + count > screen) return 0;
    int64_t column = to % width, row_at = from / width * width;
    do {
        const int64_t here = count < width - column ? count : width - column;
        if (here > 0) {
            const uint64_t last = (uint64_t)(here - 1) * step;   /* the copy's index is a signed 32-bit product */
            if (last > INT32_MAX || from + (int64_t)(last >> 16) >= screen) return 0;
        }
        count -= here, column = 0, row_at += width, from = row_at;
    } while (count > 0);
    return 1;
}

static int list_fits(const uint8_t *data, size_t size, size_t list, int32_t width, int32_t height)
{
    if (list > size || size - list < FIRST_AT) return 0;
    const uint32_t blocks = u16(data + list + BLOCKS_AT), step = u32(data + list + STEP_AT);
    size_t at = list + FIRST_AT;
    for (uint32_t block = 0; block < blocks; block++) {
        if (size - at < 2) return 0;
        const uint32_t runs = u16(data + at);
        at += 2;
        if ((size - at) / RUN_SIZE < runs) return 0;
        for (uint32_t i = 0; i < runs; i++, at += RUN_SIZE) {
            const uint32_t from = u32(data + at);
            const int64_t to = u16(data + at + 4) + ((int64_t)block << BLOCK_SHIFT);
            if (from > INT32_MAX || !run_fits(from, to, u16(data + at + 6), step, width, (int64_t)width * height)) return 0;
        }
    }
    return 1;
}

static int words_fit(const uint8_t *data, size_t size, int lists, int32_t width, int32_t height)
{
    if (data == NULL || size < (size_t)LISTS_AT + 4 * (size_t)lists || width <= 0 || height <= 0) return -1;
    for (int i = 0; i < lists; i++)
        if (!list_fits(data, size, u32(data + LISTS_AT + 4 * i), width, height)) return -1;
    return 0;
}

int fmm_check(const uint8_t *data, size_t size, int32_t width, int32_t height)
{
    return words_fit(data, size, LISTS, width, height);
}

static int64_t list_end(const uint8_t *list)
{
    const uint32_t blocks = u16(list + BLOCKS_AT);
    const uint8_t *at = list + FIRST_AT;
    int64_t end = 0;
    for (uint32_t block = 0; block < blocks; block++) {
        const uint32_t runs = u16(at);
        at += 2;
        for (uint32_t i = 0; i < runs; i++, at += RUN_SIZE) {
            const uint32_t count = u16(at + 6);
            const int64_t past = u16(at + 4) + ((int64_t)block << BLOCK_SHIFT) + count;
            if (count != 0 && past > end) end = past;
        }
    }
    return end;
}

int32_t fmm_view_floor(const uint8_t *data, size_t size, int32_t width, int32_t height)
{
    if (fmm_check(data, size, width, height) != 0) return 0;
    int64_t end = 0;
    for (int i = 0; i < LISTS; i++) {
        const int64_t e = list_end(data + u32(data + LISTS_AT + 4 * i));
        if (e > end) end = e;
    }
    return (int32_t)((end + width - 1) / width);
}

int mmb_check(const uint8_t *data, size_t size, int32_t width, int32_t height)
{
    return words_fit(data, size, MMB_LISTS, width, height);
}

int fmm_list_check(const uint8_t *data, size_t size, size_t offset, int32_t width, int32_t height)
{
    return data != NULL && width > 0 && height > 0 && list_fits(data, size, offset, width, height) ? 0 : -1;
}
