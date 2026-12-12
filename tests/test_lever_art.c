/* game/frontend/lever_art.c: the gear lever picture of the CD's joystick screen */
#include "game/frontend/lever_art.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "formats/qfs.h"
#include "test.h"

static uint8_t bgnd[LEVER_W * LEVER_H], knob[LEVER_KNOB * LEVER_KNOB], frame[LEVER_W * LEVER_H], palette[768];

/* the knob goes over the gate where asked, its transparent pixels let the gate through, and it is cut at the edges */
static void test_the_knob_is_put_over_the_gate(void)
{
    memset(bgnd, 7, sizeof bgnd);
    memset(knob, 9, sizeof knob);
    knob[0] = LEVER_CLEAR;
    lever_art_frame(bgnd, knob, 10, 20, frame);
    CHECK_EQ_INT(frame[20 * LEVER_W + 10], 7);
    CHECK_EQ_INT(frame[20 * LEVER_W + 11], 9);
    CHECK_EQ_INT(frame[(20 + LEVER_KNOB - 1) * LEVER_W + 10 + LEVER_KNOB - 1], 9);
    CHECK_EQ_INT(frame[(20 + LEVER_KNOB) * LEVER_W + 10], 7);
    lever_art_frame(bgnd, knob, -5, LEVER_H - 1, frame);
    CHECK_EQ_INT(frame[(LEVER_H - 1) * LEVER_W], 9);
    CHECK_EQ_INT(frame[(LEVER_H - 1) * LEVER_W + LEVER_KNOB - 5], 7);
}

/* the CD's art file, upper-cased as ISO 9660 has it */
static uint8_t *read_cd(const char *name, size_t *size)
{
    char path[512];
    int n = snprintf(path, sizeof path, "%s/original/FRONTEND/ART/", TNFS_SOURCE_DIR);
    for (const char *c = name; *c && n < (int)sizeof path - 1; c++) path[n++] = (char)toupper((unsigned char)*c);
    path[n] = 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    static uint8_t raw[1 << 20];
    const size_t len = fread(raw, 1, sizeof raw, f);
    fclose(f);
    uint8_t *out = NULL;
    if (qfs_decompressed_size(raw, len, size) == QFS_OK && (out = malloc(*size)) != NULL &&
        qfs_decompress(raw, len, out, *size) != QFS_OK)
        free(out), out = NULL;
    return out;
}

/* with the CD at hand: a gate and a knob with a clear surround, in the given palette's colours */
static void test_the_cd_art_loads(void)
{
    for (int i = 0; i < 256; i++) palette[3 * i] = palette[3 * i + 1] = palette[3 * i + 2] = (uint8_t)i;
    if (!lever_art_load(read_cd, palette, bgnd, knob)) {
        fprintf(stderr, "test_lever_art: no CD data, skipping the CD check\n");
        return;
    }
    CHECK_EQ_INT(knob[0], LEVER_CLEAR);
    CHECK(knob[(LEVER_KNOB / 2) * LEVER_KNOB + LEVER_KNOB / 2] != LEVER_CLEAR);
    int differ = 0;
    for (size_t i = 1; i < sizeof bgnd && !differ; i++) differ = bgnd[i] != bgnd[0];
    CHECK(differ);
}

int main(void)
{
    test_the_knob_is_put_over_the_gate();
    test_the_cd_art_loads();
    return TEST_REPORT();
}
