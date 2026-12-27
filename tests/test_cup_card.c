/* A tournament's card in Control Central (game/frontend/added_card_glue.c, cg_load_cup_card), on a scratch player folder (TNFS_PREF_DIR):
 * the player's <id>.png for a tournament of theirs, else the flat card; never none, as the rival car's card would stay there. */
#include "formats/png.h"
#include "game/frontend/central_glue_private.h"
#include "game/frontend/ea_lib.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { W = 284, H = 117, GREEN = 1, INSIDE = 2, FRAME = 3 };

void pointer_range(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
void pointer_range(int32_t x0, int32_t y0, int32_t x1, int32_t y1) { (void)x0, (void)y0, (void)x1, (void)y1; }   /* no pointer here */

static char base[256], pref[300];
static uint8_t palette[768];

static void put(const char *id, int w, int h, size_t padding)
{
    char path[700];
    snprintf(path, sizeof path, "%s/tournaments/%s.png", pref, id);
    uint8_t *rgba = malloc((size_t)w * h * 4), *png = NULL;
    for (int i = 0; i < w * h; i++) memcpy(rgba + 4 * i, (const uint8_t[]){ 0, 255, 0, 255 }, 4);
    size_t size = 0;
    CHECK(png_write_rgba(rgba, (uint32_t)w, (uint32_t)h, &png, &size) == PNG_OK);
    FILE *const f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) {
        CHECK(fwrite(png, 1, size, f) == size);
        for (size_t i = 0; i < padding; i++) fputc(0, f);
        fclose(f);
    }
    free(png), free(rgba);
}

/* the card's pixel at (x, y), or -1 when no card was made */
static int pixel(const char *id, int x, int y)
{
    const int32_t bank = cg_load_cup_card(NULL, id, "My cup", palette);
    if (bank == 0) return -1;
    const uint8_t *s = ea_shape(bank, "0000");
    const int p = s != NULL && s[4] + 256 * s[5] == W && s[6] + 256 * s[7] == H ? s[16 + y * W + x] : -1;
    ea_bank_free(bank);
    return p;
}

int main(void)
{
    snprintf(base, sizeof base, "%s/tnfs_cup_card_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(pref, sizeof pref, "%s/pref", base);
    char dir[400];
    snprintf(dir, sizeof dir, "%s/tournaments", pref);
    mkdir(base, 0777), mkdir(pref, 0777), mkdir(dir, 0777);
    setenv("TNFS_PREF_DIR", pref, 1);
    memcpy(palette + 3 * GREEN, (const uint8_t[]){ 0, 255, 0 }, 3);
    memcpy(palette + 3 * INSIDE, (const uint8_t[]){ 40, 40, 40 }, 3);
    memcpy(palette + 3 * FRAME, (const uint8_t[]){ 120, 120, 120 }, 3);

    put("my-cup", W, H, 0);
    CHECK_EQ_INT(pixel("my-cup", 100, 40), GREEN);
    CHECK_EQ_INT(pixel("no-picture", 100, 40), INSIDE);   /* the flat card, not none */
    CHECK_EQ_INT(pixel("no-picture", 0, 40), FRAME);
    put("small", 100, 50, 0);
    CHECK_EQ_INT(pixel("small", 100, 40), INSIDE);
    put("huge", W, H, 1024 * 1024);
    CHECK_EQ_INT(pixel("huge", 100, 40), INSIDE);
    put("midnight-cup", W, H, 0);   /* one of the game's own: the player's folder is not looked at */
    CHECK(pixel("midnight-cup", 100, 40) != GREEN);

    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
