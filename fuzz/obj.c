/* A car model as OBJ and MTL text: the first two bytes cut the input into them */
#include "fuzz/fuzz.h"
#include "formats/obj_read.h"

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
    const uint8_t *obj, *mtl;
    size_t obj_len, mtl_len;
    ObjModel model;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    cut(data, size, &obj, &obj_len, &mtl, &mtl_len);
    if (obj_read(obj, obj_len, mtl, mtl_len, &model, &err)) obj_free(&model);
    return 0;
}
