/* The NFS III and High Stakes importer's readers; the first byte picks one (those with a TGA cut the rest in two) */
#include "fuzz/fuzz.h"
#include "formats/hs_dash.h"
#include "formats/nfs3.h"
#include "formats/nfs3_dash.h"
#include "formats/nfs3_fedata.h"
#include "formats/nfs3_frd.h"
#include "formats/nfs3_model.h"
#include "formats/nfs3_road.h"
#include "formats/nfs3_sky.h"
#include "formats/nfs3_sound.h"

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
        static Nfs3Car car;
        static Nfs3Model model;
        static Nfs3Interior interior;
        const uint8_t *fce, *tga;
        size_t fce_size, tga_size;
        cut(data, size, &fce, &fce_size, &tga, &tga_size);
        if (!nfs3_fce_read(fce, fce_size, &car, &err)) return 0;
        nfs3_interior_default(&interior);
        if (nfs3_model_make(&car, tga, tga_size, 2.5, &interior, &model, &err)) nfs3_model_free(&model);
        nfs3_car_free(&car);
    } else if (pick == 1) {
        double values[64];
        char name[64];
        static Nfs3Car car;
        (void)nfs3_carp_values(data, size, size > 0 ? data[0] : 0, values, 64);
        memset(&car, 0, sizeof car);
        (void)nfs3_fedata_read(data, size, name, sizeof name, &car);
    } else if (pick == 2) {
        static Nfs3Dash dash;
        if (nfs3_dash_read(data, size, &dash, &err)) nfs3_dash_free(&dash);
    } else if (pick == 3) {
        static const HsDials dials = { .speed = { .rest = 0, .end = 240 }, .rpm = { .rest = 0, .end = 8000 }, .kmh = 1 };
        static Nfs3Dash dash;
        const uint8_t *fce, *tga;
        size_t fce_size, tga_size;
        cut(data, size, &fce, &fce_size, &tga, &tga_size);
        if (hs_dash_read(fce, fce_size, tga, tga_size, dials, NULL, &dash, &err)) nfs3_dash_free(&dash);
    } else if (pick == 4) {
        static Nfs3Frd frd;
        if (nfs3_frd_read(data, size, &frd, &err)) nfs3_frd_free(&frd);
    } else if (pick == 5) {
        Nfs3RoadPoint *points = NULL;
        int count = 0;
        if (nfs3_road_read(data, size, &points, &count, &err)) fuzz_touch(points, (size_t)count * sizeof *points), free(points);
    } else if (pick == 6) {
        uint8_t top[3], base[3];
        (void)nfs3_hrz_sky((const char *)data, size, top, base);
    } else {
        uint8_t *wav = NULL;
        size_t wav_len = 0;
        const int patch = size > 0 ? data[0] : 0;
        if (nfs3_sound_wav(data, size, patch, &wav, &wav_len) == NULL) fuzz_touch(wav, wav_len), free(wav);
    }
    return 0;
}
