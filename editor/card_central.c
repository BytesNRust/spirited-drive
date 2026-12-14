#include "card_central.h"

#include "car_export.h"
#include "formats/fsh.h"
#include "formats/png.h"
#include "formats/qfs.h"
#include "formats/shape_bank.h"
#include "raster/picture_palette.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { POINTER_COLOUR = 0xfe, SEE_THROUGH = 0xff, PALETTE_RAW = 0x24, SHAPE_HEADER = 0x10, PALETTE_BYTES = 768 };

static int fail(char *why, size_t cap, const char *what)
{
    if (why != NULL && cap > 0) snprintf(why, cap, "%s", what);
    return 0;
}

/* the CD's picture bank `rel`, unpacked (the game's own order: unpacked, then searched as a shape bank); NULL with `why` */
static uint8_t *cd_bank(const char *cd, const char *rel, size_t *bank_size, char *why, size_t why_cap)
{
    uint8_t *file = NULL;
    size_t size = 0;
    if (cd == NULL || !car_export_game_file(cd, rel, &file, &size, why, why_cap)) return NULL;
    if (!qfs_is_compressed(file, size)) return *bank_size = size, file;
    size_t unpacked = 0;
    uint8_t *bank = NULL;
    if (qfs_decompressed_size(file, size, &unpacked) != QFS_OK || unpacked == 0 || (bank = malloc(unpacked)) == NULL || qfs_decompress(file, size, bank, unpacked) != QFS_OK) {
        free(bank);
        bank = NULL;
        fail(why, why_cap, "Control Central's art cannot be unpacked");
    }
    free(file);
    *bank_size = unpacked;
    return bank;
}

int card_central_palette(const char *cd, uint8_t palette[768], char *why, size_t why_cap)
{
    size_t bank_size = 0;
    uint8_t *bank = cd_bank(cd, "FRONTEND/ART/CONTROL/CENTRAL.QFS", &bank_size, why, why_cap);
    if (bank == NULL) return 0;
    int ok = 0;
    if (!shape_bank_valid(bank, bank_size)) {
        fail(why, why_cap, "Control Central's art is not a picture bank the game reads");
    } else {
        const uint8_t name[4] = { '!', 'p', 'a', 'l' };
        const uint8_t *shape = shape_bank_find(bank, name);
        if (shape == NULL) {
            fail(why, why_cap, "Control Central's art has no palette");
        } else {   /* palette_put: the type byte says 8 bits (0x24); any other is 6 bits, shifted */
            for (int i = 0; i < PALETTE_BYTES; ++i) palette[i] = shape[0] == PALETTE_RAW ? shape[SHAPE_HEADER + i] : (uint8_t)(shape[SHAPE_HEADER + i] << 2);
            ok = 1;
        }
    }
    free(bank);
    return ok;
}

/* Control Central's card file of each of the game's cars, by its stem (central_draw.c CAR_NAMES, in the menu's order) */
static const char *card_file(const char *stem)
{
    static const char *const CARDS[][2] = { { "TSUPRA", "SUP1" }, { "LDIABL", "DIA1" }, { "P911", "9111" }, { "CZR1", "VET1" },
                                            { "F512TR", "5121" }, { "DVIPER", "VIP1" }, { "ANSX", "NSX1" }, { "MRX7", "RX71" } };
    for (size_t i = 0; i < sizeof CARDS / sizeof *CARDS; ++i)
        if (strcasecmp(CARDS[i][0], stem) == 0) return CARDS[i][1];
    return NULL;
}

/* the cards paint the car's name on rows 151..161 (added_card.h ADDED_CARD_NAME_BASE): the band starts above them and runs to the bottom */
enum { CARD_W = 309, CARD_H = 166, BAND_Y = 147, BAND_LEVEL = 16 };

/* the mark of the CD's photo in the PNG itself: it goes wherever the file does, whatever bytes a CD or a writer makes of the picture */
#define CD_PHOTO_KEY "Source"
#define CD_PHOTO_VALUE "Control Central card of the game's CD"

int card_central_is_cd_photo(const uint8_t *png, size_t len)
{
    return png_has_text(png, len, CD_PHOTO_KEY, CD_PHOTO_VALUE);
}

int card_central_car_png(const char *cd, const char *stem, uint8_t **png, size_t *len, char *why, size_t why_cap)
{
    const char *const file = card_file(stem);
    if (file == NULL) return fail(why, why_cap, "the game has no Control Central card for this car");
    uint8_t palette[768];
    if (!card_central_palette(cd, palette, why, why_cap)) return 0;
    char rel[64];
    snprintf(rel, sizeof rel, "FRONTEND/ART/CONTROL/%s.QFS", file);
    size_t size = 0;
    uint8_t *bank = cd_bank(cd, rel, &size, why, why_cap), *rgba = NULL;
    if (bank == NULL) return 0;
    Fsh fsh;
    uint32_t index;
    FshEntry e;
    const int read = fsh_open(&fsh, bank, size) == FSH_OK && fsh_find(&fsh, "0000", &index) == FSH_OK && fsh_entry(&fsh, index, &e) == FSH_OK &&
                     e.width >= CARD_W && e.height == CARD_H && e.payload_size >= (size_t)e.width * CARD_H;   /* the 911's is 310 wide */
    int ok = read && (rgba = malloc((size_t)CARD_W * CARD_H * 4)) != NULL;
    for (size_t i = 0; ok && i < (size_t)CARD_W * CARD_H; ++i) {
        if (i < (size_t)CARD_W * BAND_Y) memcpy(rgba + 4 * i, palette + 3 * (size_t)e.payload[i / CARD_W * e.width + i % CARD_W], 3);
        else memset(rgba + 4 * i, BAND_LEVEL, 3);
        rgba[4 * i + 3] = 255;
    }
    ok = ok && png_write_rgba(rgba, CARD_W, CARD_H, png, len) == PNG_OK && png_add_text(png, len, CD_PHOTO_KEY, CD_PHOTO_VALUE) == PNG_OK;
    free(rgba);
    free(bank);
    return ok || fail(why, why_cap, "the car's card is not a picture the game reads");
}

void card_central_as_drawn(const uint8_t *rgba, int w, int h, const uint8_t palette[768], uint8_t *out)
{
    const size_t n = (size_t)w * (size_t)h;
    uint8_t usable[256], *index = malloc(n);
    memset(usable, 1, sizeof usable);
    usable[POINTER_COLOUR] = usable[SEE_THROUGH] = 0;   /* the screen's own */
    if (index == NULL) {
        memcpy(out, rgba, n * 4);
        return;
    }
    picture_palette_dither(rgba, w, h, palette, usable, index);
    for (size_t i = 0; i < n; ++i) {
        memcpy(out + 4 * i, palette + 3 * (size_t)index[i], 3);
        out[4 * i + 3] = 255;
    }
    free(index);
}
