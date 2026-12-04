#ifndef TNFS_TEST_TMP_H
#define TNFS_TEST_TMP_H

#include <stdio.h>
#include <stdlib.h>

/* A scratch folder's name template ("tnfs_x_XXXXXX") under the temp folder: TMPDIR, then TEMP and TMP (Windows), then /tmp. A native Windows program has no \tmp,
 * so a test that wrote "/tmp/..." could not make its folder there (the Windows pilot: 8 tests). */
static inline void test_tmp_template(char *out, size_t cap, const char *leaf)
{
    const char *dir = getenv("TMPDIR");
    if (dir == NULL || dir[0] == '\0') dir = getenv("TEMP");
    if (dir == NULL || dir[0] == '\0') dir = getenv("TMP");
    if (dir == NULL || dir[0] == '\0') dir = "/tmp";
    snprintf(out, cap, "%s/%s", dir, leaf);
}

#endif
