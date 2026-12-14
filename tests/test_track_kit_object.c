/* studio/track_kit_object.h on a kit of the fixture (tests/track_kit_object.sh): argv KIT OBJ BAD_OBJ. */
#include "formats/chunk.h"
#include "formats/track_kit_paths.h"
#include "formats/tri.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"
#include "studio/track_kit_object.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* descriptor `d` of the stage's road into `out`, and how many placed objects use it */
static int descriptor_of(const char *kit, int stage, int d, TriDescriptor *out, int *used)
{
    uint8_t *data = NULL;
    size_t size = 0;
    ExchangeError err = { { 0 } };
    Tri tri;
    int ok = track_kit_road(kit, stage, &data, &size, &err) && tri_open(&tri, data, size) == TRI_OK && tri_descriptor(&tri, (uint32_t)d, out) == TRI_OK;
    *used = 0;
    for (uint32_t i = 0; ok && i < tri.scenery_count; i++) {
        TriScenery s;
        if (tri_scenery(&tri, i, &s) == TRI_OK && s.descriptor == d) (*used)++;
    }
    free(data);
    return ok;
}

/* the objects in child 3 of the built art file of stage `stage`; -1 when it cannot be read */
static int built_objects(const char *kit, int stage)
{
    char path[4096];
    snprintf(path, sizeof path, "%s/%s/SIMDATA/ETRACKFM/MYROAD%d_001.FAM", kit, TRACK_KIT_BUILD_PIECE, stage);
    size_t size = 0;
    ExchangeError err = { { 0 } };
    uint8_t *data = fsio_read_file(path, &size, &err);
    Chunk root, objects;
    const int n = data != NULL && chunk_open(&root, data, size) == CHUNK_OK && chunk_child(&root, FAM_CHILD_OBJECTS, &objects) == CHUNK_OK ? (int)objects.count : -1;
    free(data);
    return n;
}

int main(int argc, char **argv)
{
    CHECK(argc == 4);
    if (argc != 4) return TEST_REPORT();
    const char *kit = argv[1], *obj = argv[2];
    ExchangeError err = { { 0 } };
    TriDescriptor first, second;
    int used = -1;

    const int a = track_kit_add_object(kit, 1, obj, &err);
    if (a < 0) fprintf(stderr, "%s\n", err.message);
    CHECK(a >= 0 && descriptor_of(kit, 1, a, &first, &used));
    CHECK_EQ_INT(used, 0);
    CHECK_EQ_INT(first.type, 1);
    CHECK_EQ_INT(first.flags, 0);
    CHECK_EQ_INT(first.resource_id, 0);
    CHECK_EQ_INT(first.resource2_id, 0);
    char table[4096];
    snprintf(table, sizeof table, "%s/stage1/road/descriptors.tsv", kit);
    size_t before_size = 0;
    uint8_t *before = fsio_read_file(table, &before_size, &err);
    CHECK(before != NULL);
    /* a second object takes a descriptor and a number of its own */
    const int b = track_kit_add_object(kit, 1, obj, &err);
    CHECK(b >= 0 && b != a && descriptor_of(kit, 1, b, &second, &used));
    CHECK_EQ_INT(second.resource_id, 1);
    CHECK(descriptor_of(kit, 1, a, &first, &used) && first.type == 1 && first.resource_id == 0);
    /* an OBJ that cannot be read is refused and leaves the kit as it was */
    CHECK_EQ_INT(track_kit_add_object(kit, 1, argv[3], &err), -1);
    CHECK(strstr(err.message, "gone.mtl") != NULL);
    CHECK_EQ_INT(track_kit_add_object(kit, 3, obj, &err), -1);

    /* the second one taken back (the table as it was): the next takes its number, and no unshown object is left behind */
    CHECK(before != NULL && fsio_write_file(table, before, before_size, 1, &err));
    free(before);
    const int c = track_kit_add_object(kit, 1, obj, &err);
    CHECK(c >= 0 && descriptor_of(kit, 1, c, &second, &used));
    CHECK_EQ_INT(second.resource_id, 1);
    CHECK(track_kit_build_dir(kit, &err));
    CHECK_EQ_INT(built_objects(kit, 1), 2);
    CHECK_EQ_INT(built_objects(kit, 2), 0);
    return TEST_REPORT();
}
