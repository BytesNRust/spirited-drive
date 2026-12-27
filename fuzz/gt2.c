/* The Gran Turismo 2 importer's readers; the first byte picks one (the car tables cut the rest into tables and strings) */
#include "fuzz/fuzz.h"
#include "formats/gt2_cars.h"
#include "formats/gt2_model.h"
#include "formats/gt2_sound.h"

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
    const int pick = data[0] % 4;
    data++, size--;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    if (pick == 0) {
        static Gt2Cars cars;
        const uint8_t *tables, *strings;
        size_t tables_len, strings_len;
        cut(data, size, &tables, &tables_len, &strings, &strings_len);
        if (gt2_cars_read(tables, tables_len, strings, strings_len, &cars, &err)) gt2_cars_free(&cars);
    } else if (pick == 1) {
        static Gt2Mesh mesh;
        if (gt2_mesh_read(data, size, &mesh, &err)) gt2_mesh_free(&mesh);
    } else if (pick == 2) {
        static Gt2Picture picture;
        (void)gt2_picture_read(data, size, &picture, &err);
    } else {
        Gt2Loop loop;
        if (gt2_sound_loop(data, size, &loop)) fuzz_touch(loop.data, loop.size);
    }
    return 0;
}
