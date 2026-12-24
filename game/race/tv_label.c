#include "game/race/tv_label.h"

#include <string.h>

/* an 8-bit shape: type, the size at +4 and +6, the pixels from +16 */
enum { SHAPE_WIDTH = 4, SHAPE_HEIGHT = 6, SHAPE_PIXELS = 16 };
/* the original's word: where its letters stand, and the grain right of the shortest word */
enum { LEFT = 3, TOP = 8, LETTER_W = 7, LETTER_H = 8, GAP = 1, SPACE = 4, GRAIN_W = 24, GRAIN_INKS = 4 };

static const struct {
    char letter;
    uint8_t row[LETTER_H];   /* bit 6 the left pixel */
} LETTERS[] = {
    { 'A', { 0x1c, 0x3e, 0x63, 0x63, 0x7f, 0x7f, 0x63, 0x63 } },
    { 'D', { 0x7c, 0x7e, 0x63, 0x63, 0x63, 0x63, 0x7e, 0x7c } },
    { 'E', { 0x7f, 0x7f, 0x60, 0x7e, 0x7e, 0x60, 0x7f, 0x7f } },
    { 'F', { 0x7f, 0x7f, 0x60, 0x7e, 0x7e, 0x60, 0x60, 0x60 } },
    { 'H', { 0x63, 0x63, 0x63, 0x7f, 0x7f, 0x63, 0x63, 0x63 } },
    { 'I', { 0x3c, 0x3c, 0x18, 0x18, 0x18, 0x18, 0x3c, 0x3c } },
    { 'L', { 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x7f, 0x7f } },
    { 'N', { 0x63, 0x73, 0x7b, 0x7f, 0x6f, 0x67, 0x63, 0x63 } },
    { 'O', { 0x3e, 0x7f, 0x63, 0x63, 0x63, 0x63, 0x7f, 0x3e } },
    { 'P', { 0x7e, 0x7f, 0x63, 0x63, 0x7f, 0x7e, 0x60, 0x60 } },
    { 'R', { 0x7e, 0x7f, 0x63, 0x63, 0x7f, 0x7c, 0x66, 0x63 } },
    { 'S', { 0x3e, 0x7f, 0x60, 0x7e, 0x3f, 0x03, 0x7f, 0x3e } },
    { 'T', { 0x7f, 0x7f, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c } },
    { 'U', { 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x7f, 0x3e } },
    { 'V', { 0x63, 0x63, 0x63, 0x63, 0x36, 0x36, 0x1c, 0x1c } },
    { 'X', { 0x63, 0x63, 0x36, 0x1c, 0x1c, 0x36, 0x63, 0x63 } },
};

static const uint8_t *rows_of(char letter)
{
    for (size_t i = 0; i < sizeof LETTERS / sizeof LETTERS[0]; i++)
        if (LETTERS[i].letter == letter) return LETTERS[i].row;
    return NULL;
}

/* the word's ink: the commonest pixel of its letter rows that is not one of the grain's few */
static uint8_t ink_of(const uint8_t *pixels, int width)
{
    int all[256] = { 0 }, band[256] = { 0 };
    for (int y = 0; y < TOP + LETTER_H; y++)
        for (int x = 0; x < width; x++) {
            all[pixels[y * width + x]]++;
            if (y >= TOP) band[pixels[y * width + x]]++;
        }
    for (int k = 0; k < GRAIN_INKS; k++) {
        int most = 0;
        for (int i = 1; i < 256; i++)
            if (all[i] > all[most]) most = i;
        all[most] = 0, band[most] = 0;
    }
    int ink = 0;
    for (int i = 1; i < 256; i++)
        if (band[i] > band[ink]) ink = i;
    return (uint8_t)ink;
}

int tv_label_shape(uint8_t *out, size_t size, const uint8_t *word, const char *text)
{
    if (word == NULL) return -1;
    const int width = word[SHAPE_WIDTH] | word[SHAPE_WIDTH + 1] << 8, height = word[SHAPE_HEIGHT] | word[SHAPE_HEIGHT + 1] << 8;
    const size_t bytes = SHAPE_PIXELS + (size_t)width * (size_t)height;
    if (width < GRAIN_W || height < TOP + LETTER_H || size < bytes) return -1;
    int x = LEFT;
    for (const char *c = text; *c != 0; c++) {
        if (*c != ' ' && rows_of(*c) == NULL) return -1;
        x += *c == ' ' ? SPACE : LETTER_W + GAP;
    }
    if (x - GAP > width) return -1;

    const uint8_t *src = word + SHAPE_PIXELS;
    uint8_t *to = out + SHAPE_PIXELS;
    const uint8_t ink = ink_of(src, width);
    memcpy(out, word, SHAPE_PIXELS);
    for (int y = 0; y < height; y++)
        for (int i = 0; i < width; i++) to[y * width + i] = src[y * width + width - GRAIN_W + i % GRAIN_W];
    x = LEFT;
    for (const char *c = text; *c != 0; c++) {
        if (*c == ' ') {
            x += SPACE;
            continue;
        }
        const uint8_t *row = rows_of(*c);
        for (int y = 0; y < LETTER_H; y++)
            for (int i = 0; i < LETTER_W; i++)
                if (row[y] & (0x40 >> i)) to[(TOP + y) * width + x + i] = ink;
        x += LETTER_W + GAP;
    }
    return 0;
}
