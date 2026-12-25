/* The gear lever's box in the wide dash on the eight real dash banks: the same rectangle as it has always been. Needs the CD's
 * SIMDATA/DASH from original/ of the source tree; skipped when it is not there. */
#include "game/gfx/blit.h"
#include "game/sys/shape_bank.h"
#include "game/viewer/dash_box.h"
#include "test.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc((size_t)n);
    if (d != NULL && fread(d, 1, (size_t)n, f) != (size_t)n) free(d), d = NULL;
    fclose(f);
    return d;
}

int main(void)
{
    static const struct { const char *stem; LayerRect box; } cars[] = {
        { "ANSX", { 522, 370, 627, 471 } }, { "CZR1", { 522, 365, 632, 472 } }, { "DVIPER", { 524, 368, 629, 469 } },
        { "F512TR", { 521, 369, 626, 470 } }, { "LDIABL", { 523, 367, 628, 468 } }, { "MRX7", { 522, 369, 627, 470 } },
        { "P911", { 525, 366, 630, 467 } }, { "TSUPRA", { 503, 355, 613, 466 } },
    };
    static uint8_t art[640 * 480];
    const LayerRect map = { 0x206, 0x130, 0x206 + 116, 0x130 + 142 };
    for (size_t i = 0; i < sizeof cars / sizeof cars[0]; i++) {
        char path[600];
        snprintf(path, sizeof path, "%s/original/SIMDATA/DASH/%sDH.FSH", TNFS_SOURCE_DIR, cars[i].stem);
        uint8_t *bank = slurp(path);
        if (bank == NULL) {
            fprintf(stderr, "test_dash_box_originals: no %s, skipped\n", path);
            return 77;
        }
        const uint8_t *dash = shape_bank_find(bank, (const uint8_t *)"dash");
        const uint8_t *gate = shape_bank_find(bank, (const uint8_t *)"gate");
        CHECK(dash != NULL && gate != NULL);
        if (dash != NULL && gate != NULL) {
            memset(art, LAYER_KEY, sizeof art);
            const QuadTarget t = { art, 640, 0, 0, 640, 480 };
            blit_shape_at_transparent(&t, dash, 0, 0);
            LayerRect box = { 0, 0, 0, 0 };
            CHECK_EQ_INT(dash_box_gate_rect(gate, art, &map, &box), 1);
            CHECK_EQ_INT(box.left, cars[i].box.left);
            CHECK_EQ_INT(box.top, cars[i].box.top);
            CHECK_EQ_INT(box.right, cars[i].box.right);
            CHECK_EQ_INT(box.bottom, cars[i].box.bottom);
        }
        free(bank);
    }
    return TEST_REPORT();
}
