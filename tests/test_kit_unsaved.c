/* A whole track's Save and Discard (editor/kit_unsaved.h) on a folder of small files. */
#include "kit_unsaved.h"
#include "formats/mod_check.h"

#include "studio/fsio.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char path[2048];

static const char *in(const char *kit, const char *rel)
{
    snprintf(path, sizeof path, "%s/%s", kit, rel);
    return path;
}

/* as the Studio changes a file of the kit */
static void change(const char *kit, const char *rel, const char *text)
{
    ExchangeError err = { { 0 } };
    CHECK(kit_unsaved_keep(in(kit, rel)));
    CHECK(fsio_write_file(in(kit, rel), (const uint8_t *)text, strlen(text), 1, &err));
}

static int holds(const char *kit, const char *rel, const char *text)
{
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *data = fsio_read_file(in(kit, rel), &size, &err);
    const int same = data != NULL && size == strlen(text) && memcmp(data, text, size) == 0;
    free(data);
    return same;
}

int main(void)
{
    char kit[1024];
    snprintf(kit, sizeof kit, "%s/kit_unsaved_test", fsio_temp_dir());
    fsio_remove_tree(kit);
    ExchangeError err = { { 0 } };
    FileSet none = { 0 };
    CHECK(fsio_write_tree(kit, &none, 1, &err));
    CHECK(fsio_write_file(in(kit, "base/1/road.tri"), (const uint8_t *)"r", 1, 1, &err));
    CHECK(fsio_write_file(in(kit, "mod.ini"), (const uint8_t *)"name=a\n", 7, 1, &err));
    CHECK(fsio_write_file(in(kit, "stage1/road.tsv"), (const uint8_t *)"one\n", 4, 1, &err));
    CHECK(!kit_unsaved_any(kit) && !kit_unsaved_pending(kit));

    change(kit, "stage1/road.tsv", "two\n");
    change(kit, "stage1/road.tsv", "three\n");
    CHECK(kit_unsaved_any(kit) && kit_unsaved_pending(kit));
    change(kit, "stage1/road.tsv", "one\n");   /* Undo all the way: nothing to save */
    CHECK(!kit_unsaved_any(kit));

    change(kit, "stage1/road.tsv", "two\n");
    change(kit, "mod.ini", "name=b\n");
    change(kit, "stage1/new.tsv", "made\n");
    CHECK(kit_unsaved_discard(kit));
    CHECK(holds(kit, "stage1/road.tsv", "one\n") && holds(kit, "mod.ini", "name=a\n") && !fsio_exists(in(kit, "stage1/new.tsv")));
    CHECK(!kit_unsaved_any(kit) && !fsio_exists(in(kit, KIT_UNSAVED_DIR)));

    change(kit, "stage1/new.tsv", "made\n");
    CHECK(kit_unsaved_any(kit));
    CHECK(kit_unsaved_pending(kit));
    kit_unsaved_save(kit);
    CHECK(!kit_unsaved_pending(kit));
    /* the kept copies never travel: a zip of the kit leaves them out instead of refusing the folder */
    CHECK(mod_file_kind(".unsaved/stage1/road.tsv") == MOD_KIND_SKIP);
    CHECK(!kit_unsaved_any(kit) && holds(kit, "stage1/new.tsv", "made\n") && !fsio_exists(in(kit, KIT_UNSAVED_DIR)));
    CHECK(kit_unsaved_discard(kit) && holds(kit, "stage1/new.tsv", "made\n"));

    /* a file removed by the Studio comes back */
    CHECK(kit_unsaved_keep(in(kit, "stage1/new.tsv")) && fsio_remove(in(kit, "stage1/new.tsv")));
    CHECK(kit_unsaved_any(kit) && kit_unsaved_discard(kit) && holds(kit, "stage1/new.tsv", "made\n"));

    fsio_remove_tree(kit);
    return TEST_REPORT();
}
