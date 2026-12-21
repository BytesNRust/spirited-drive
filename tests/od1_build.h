/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A test-only writer of synthetic Over Drivin' PS1 car archives (formats/od1.h): the tests never use a real disc's files. */
#ifndef TNFS_TEST_OD1_BUILD_H
#define TNFS_TEST_OD1_BUILD_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void od1_put3(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 16), p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)v; }

/* an archive with the members (name, bytes) in order: C0FB, be16 size of the header, be16 count, then offset(3) size(3) name\0 each */
static inline size_t od1_build_sized(uint8_t *out, const char *const *names, const void *const *data, const size_t *sizes, int n)
{
    size_t used = 6;
    for (int i = 0; i < n; i++) used += 6 + strlen(names[i]) + 1;
    const size_t head = (used + 3) / 4 * 4;   /* the members start on a multiple of 4; the header's field says how far from byte 4 */
    memset(out, 0, head);
    out[0] = 0xC0, out[1] = 0xFB;
    out[2] = (uint8_t)((head - 4) >> 8), out[3] = (uint8_t)(head - 4);
    out[4] = 0, out[5] = (uint8_t)n;
    size_t at = 6, body = head;
    for (int i = 0; i < n; i++) {
        const size_t len = sizes[i];
        od1_put3(out + at, (uint32_t)body), od1_put3(out + at + 3, (uint32_t)len);
        strcpy((char *)out + at + 6, names[i]);
        memcpy(out + body, data[i], len);
        at += 6 + strlen(names[i]) + 1, body += len;
    }
    return body;
}

/* the same with each member a string */
static inline size_t od1_build(uint8_t *out, const char *const *names, const char *const *data, int n)
{
    size_t sizes[16];
    for (int i = 0; i < n && i < 16; i++) sizes[i] = strlen(data[i]);
    return od1_build_sized(out, names, (const void *const *)data, sizes, n < 16 ? n : 16);
}

#endif
