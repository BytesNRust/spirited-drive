/* usage: make_test_psd <out.psd> paint|lamps|empty|hand|lit4|lit1
 * A 4 x 1 mask PSD for the shell flows (tests/psd_fixture.h): layers "texture", "mask" and a hidden painted "draft". paint: texels 0 and 2 reflective; lamps: texel 0 reflective, 1 a lamp;
 * empty: nothing painted in the mask; hand: a mask PNG for the same name painted by "hand" is written next to it by the flow, not here. lit4: four lit areas of four colours (a "color" layer); lit1: one lit area of a fifth colour. Not a test. */
#include <stdio.h>
#include <string.h>

#include "psd_fixture.h"

int main(int argc, char **argv)
{
    if (argc != 3) return fprintf(stderr, "usage: make_test_psd <out.psd> paint|lamps|empty\n"), 2;
    static const uint8_t PAINT[16] = { 255, 255, 255, 255, 0, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0 };
    static const uint8_t LAMPS[16] = { 255, 255, 255, 255, 255, 255, 0, 255, 0, 0, 0, 0, 0, 0, 0, 0 };
    static const uint8_t NONE[16] = { 0 };
    static const uint8_t DRAFT[16] = { 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };
    const uint8_t *mask = strcmp(argv[2], "paint") == 0 ? PAINT : strcmp(argv[2], "lamps") == 0 ? LAMPS : NONE;
    FxLayer l[3] = { { "texture", NULL, 0, 0, 0, 4, 1, DRAFT, 0, 1, 0 }, { "mask", NULL, 0, 0, 0, 4, 1, mask, 0, 1, 0 }, { "draft", NULL, 0, 0, 0, 4, 1, DRAFT, 1, 1, 0 } };
    static const uint8_t LIT4[16] = { 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255 };
    static const uint8_t LIT1[16] = { 0, 255, 0, 255 };
    static const uint8_t FOUR[16] = { 248, 0, 0, 255, 0, 248, 0, 255, 0, 0, 248, 255, 248, 248, 0, 255 };
    static const uint8_t FIFTH[16] = { 0, 248, 248, 255 };
    const uint8_t *colour = NULL;
    if (strcmp(argv[2], "lit4") == 0) l[1].rgba = LIT4, colour = FOUR;
    if (strcmp(argv[2], "lit1") == 0) l[1].rgba = LIT1, colour = FIFTH;
    if (colour != NULL) l[2] = (FxLayer){ "color", NULL, 0, 0, 0, 4, 1, colour, 0, 1, 0 };
    FxBuf f = fx_psd(4, 1, l, 3, 8, 3, 1);
    FILE *out = fopen(argv[1], "wb");
    if (out == NULL || fwrite(f.p, 1, f.n, out) != f.n) return perror(argv[1]), 1;
    return fclose(out) != 0;
}
