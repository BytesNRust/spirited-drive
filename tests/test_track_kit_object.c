/* studio/track_kit_object.h on a kit of the fixture (tests/track_kit_object.sh): argv KIT OBJ BAD_OBJ. */
#include "formats/chunk.h"
#include "formats/fam_build.h"
#include "formats/resource_exchange.h"
#include "formats/track_scenery.h"
#include "formats/tri_exchange.h"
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

/* stage `stage` made a wide road whose art already has `objects` objects: its road declares 300 descriptors, its tables redone */
static int widen(const char *kit, int stage, const char *pair_path, uint32_t objects)
{
    ExchangeError err = { { 0 } };
    char path[4096], rel[4096];
    size_t size = 0, pair_size = 0;
    uint8_t *pair = fsio_read_file(pair_path, &pair_size, &err);
    int ok = pair != NULL;
    for (int p = 0; ok && p < TRACK_KIT_PART_COUNT; p++) {
        if (strncmp(TRACK_KIT_PARTS[p].kit, "art/", 4) != 0) continue;
        snprintf(rel, sizeof rel, "base/%d/%s", stage, TRACK_KIT_PARTS[p].base);
        if (!fsio_find_ci(kit, rel, path, sizeof path)) continue;
        uint8_t *fam = fsio_read_file(path, &size, &err);
        Chunk root, have;
        ok = fam != NULL && chunk_open(&root, fam, size) == CHUNK_OK && chunk_child(&root, FAM_CHILD_OBJECTS, &have) == CHUNK_OK;
        for (uint32_t n = ok ? have.count : objects; ok && n < objects; n++) {
            uint8_t *more = NULL;
            size_t more_size = 0;
            ok = fam_object_add(fam, size, pair, pair_size, &more, &more_size, &err);
            if (ok) free(fam), fam = more, size = more_size;
        }
        ok = ok && fsio_write_file(path, fam, size, 1, &err);
        free(fam);
    }
    free(pair);
    snprintf(path, sizeof path, "%s/base/%d/road.tri", kit, stage);
    uint8_t *tri = ok ? fsio_read_file(path, &size, &err) : NULL;
    ok = tri != NULL && track_scenery_room(&tri, &size, 300, 0, &err) && fsio_write_file(path, tri, size, 1, &err);
    FileSet tables;
    fileset_init(&tables);
    snprintf(path, sizeof path, "%s/stage%d/road", kit, stage);
    ok = ok && resource_export(tri, size, "road.tri", NULL, &tables, &err) && fsio_write_tree(path, &tables, 1, &err);
    fileset_free(&tables);
    free(tri);
    if (!ok) fprintf(stderr, "widen: %s\n", err.message);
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

    /* a model taken out, also in a later session (no Undo left): the road's row is the base's again, its file stays for the number of the others */
    TriDescriptor was, row;
    char base_road[4096];
    snprintf(base_road, sizeof base_road, "%s/base/1/road.tri", kit);
    size_t base_size = 0;
    uint8_t *base = fsio_read_file(base_road, &base_size, &err);
    Tri base_tri;
    CHECK(base != NULL && tri_open(&base_tri, base, base_size) == TRI_OK && tri_descriptor(&base_tri, (uint32_t)c, &was) == TRI_OK);
    CHECK(track_kit_take_out(kit, 1, c, &err));
    CHECK(descriptor_of(kit, 1, c, &row, &used) && row.type == was.type && row.model == was.model && row.flags == was.flags);
    CHECK(descriptor_of(kit, 1, a, &first, &used) && first.type == 1 && first.resource_id == 0);
    CHECK(track_kit_build_dir(kit, &err));
    CHECK_EQ_INT(built_objects(kit, 1), 1);   /* the last one, shown by nothing, is not shipped */
    /* not a model of the author's, or one an object uses: refused */
    CHECK(!track_kit_take_out(kit, 1, c, &err));
    CHECK(!track_kit_take_out(kit, 1, 999, &err));
    free(base);
    CHECK_EQ_INT(track_kit_add_object(kit, 1, obj, &err), c);

    /* past 256 kinds an object's number takes two bytes: a second added one keeps the first */
    char pair_path[4096];
    snprintf(pair_path, sizeof pair_path, "%s/stage1/objects/00.pair", kit);
    CHECK(widen(kit, 2, pair_path, 300));
    const int wide_a = track_kit_add_object(kit, 2, obj, &err);
    if (wide_a < 0) fprintf(stderr, "%s\n", err.message);
    CHECK(wide_a >= 0 && descriptor_of(kit, 2, wide_a, &first, &used));
    CHECK_EQ_INT(first.model, 300);
    const int wide_b = track_kit_add_object(kit, 2, obj, &err);
    CHECK(wide_b >= 0 && wide_b != wide_a && descriptor_of(kit, 2, wide_b, &second, &used));
    CHECK_EQ_INT(second.model, 301);
    CHECK(descriptor_of(kit, 2, wide_a, &first, &used) && first.model == 300);
    return TEST_REPORT();
}
