/* The studio's file layer (studio/fsio.h): a file written atomically over one that is there (Windows' rename() refuses that: the edit commands, the car import,
 * resize and texture all end in it), over none, in a folder that is not there yet, and nothing left behind. */
#include "studio/fsio.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const ROOT = "fsio_test_tree";

static char *path(const char *rel)
{
    static char buf[4][256];
    static int n;
    char *p = buf[n++ & 3];
    snprintf(p, sizeof buf[0], "%s/%s", ROOT, rel);
    return p;
}

static int content_is(const char *file, const char *want)
{
    ExchangeError err;
    size_t size = 0;
    uint8_t *data = fsio_read_file(file, &size, &err);
    const int same = data != NULL && size == strlen(want) && memcmp(data, want, size) == 0;
    free(data);
    return same;
}

int main(void)
{
    ExchangeError err;
    fsio_remove_tree(ROOT);
    CHECK(fsio_write_file(path("a/b/old.txt"), (const uint8_t *)"old", 3, 0, &err));   /* the folders above it are made */
    CHECK(content_is(path("a/b/old.txt"), "old"));

    CHECK(fsio_write_atomic(path("a/b/old.txt"), (const uint8_t *)"newer", 5, &err));   /* over a file that is there */
    CHECK(content_is(path("a/b/old.txt"), "newer"));
    CHECK(!fsio_exists(path("a/b/old.txt.tmp")));
    CHECK(fsio_write_atomic(path("a/b/old.txt"), (const uint8_t *)"x", 1, &err));   /* and again */
    CHECK(content_is(path("a/b/old.txt"), "x"));

    CHECK(fsio_write_atomic(path("a/b/fresh.txt"), (const uint8_t *)"fresh", 5, &err));   /* over none */
    CHECK(content_is(path("a/b/fresh.txt"), "fresh"));
    CHECK(!fsio_exists(path("a/b/fresh.txt.tmp")));

    CHECK(!fsio_write_file(path("a/b/old.txt"), (const uint8_t *)"no", 2, 0, &err));   /* not overwritten without force */
    CHECK(strstr(err.message, "--force") != NULL);
    CHECK(content_is(path("a/b/old.txt"), "x"));

    fsio_remove_tree(ROOT);
    return TEST_REPORT();
}
