/* The NFS II importer's readers; the first byte picks one (the two-file ones cut the rest in two) */
#include "fuzz/fuzz.h"
#include "formats/nfs2.h"
#include "formats/nfs2_art.h"
#include "formats/nfs2_dash.h"
#include "formats/nfs2_geo.h"
#include "formats/nfs2_objects.h"
#include "formats/nfs2_road.h"
#include "formats/nfs2_trk.h"

#include <stdlib.h>
#include <string.h>

/* the input cut in two: the first two bytes say where */
static void cut(const uint8_t *data, size_t size, const uint8_t **a, size_t *an, const uint8_t **b, size_t *bn)
{
    const size_t at = size >= 2 ? (size_t)(data[0] << 8 | data[1]) : 0;
    const size_t left = size >= 2 ? size - 2 : 0;
    *a = data + (size >= 2 ? 2 : size), *an = at < left ? at : left, *b = *a + *an, *bn = left - *an;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size == 0) return 0;
    const int pick = data[0] % 8;
    data++, size--;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    if (pick == 0) {
        static Nfs2Car cars[64];
        char name[64];
        (void)nfs2_viv_cars(data, size, cars, 64, &err);
        (void)nfs2_car_name(data, size, "F355", name, sizeof name);
    } else if (pick == 1) {
        static Nfs2Geo geo;
        if (!nfs2_geo_read(data, size, &geo, &err)) return 0;
        for (int p = 0; p < NFS2_GEO_PARTS; p++) {
            for (uint32_t i = 0; i < geo.part[p].vertices; i++) {
                int16_t xyz[3];
                nfs2_geo_vertex(&geo.part[p], i, xyz);
            }
            for (uint32_t i = 0; i < geo.part[p].polygons; i++) {
                Nfs2GeoPolygon polygon;
                nfs2_geo_polygon(&geo.part[p], i, &polygon);
            }
        }
    } else if (pick == 2) {
        static Nfs2Dash dash;
        if (nfs2_dash_read(data, size, &dash, &err)) nfs2_dash_free(&dash);
    } else if (pick == 3) {
        static Nfs3Frd ground;
        if (nfs2_trk_read(data, size, &ground, &err)) nfs3_frd_free(&ground);
    } else if (pick == 4) {
        Nfs3RoadPoint *points = NULL;
        int count = 0;
        if (nfs2_road_read(data, size, &points, &count, &err)) fuzz_touch(points, (size_t)count * sizeof *points), free(points);
    } else if (pick == 5) {
        static Nfs2Objects objects;
        const uint8_t *trk, *col;
        size_t trk_size, col_size;
        cut(data, size, &trk, &trk_size, &col, &col_size);
        if (nfs2_objects_read(trk, trk_size, col, col_size, &objects, &err)) nfs2_objects_free(&objects);
    } else if (pick == 6) {
        uint16_t *numbers = NULL;
        uint8_t *turns = NULL;
        int count = 0;
        if (nfs2_col_textures(data, size, &numbers, &turns, &count, &err))
            fuzz_touch(numbers, (size_t)count * sizeof *numbers), fuzz_touch(turns, (size_t)count), free(numbers), free(turns);
    } else {
        static Nfs2Pictures pictures;
        if (!nfs2_pictures_open(&pictures, data, size, &err)) return 0;
        for (unsigned i = 0; i < 16; i++) {
            uint32_t width = 0, height = 0;
            uint8_t *rgba = NULL;
            if (nfs2_picture_at(&pictures, i, &width, &height, &rgba, &err)) fuzz_touch(rgba, (size_t)width * height * 4), free(rgba);
        }
        nfs2_pictures_free(&pictures);
    }
    return 0;
}
