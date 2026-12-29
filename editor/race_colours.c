#include "race_colours.h"

#include "formats/chunk.h"
#include "formats/shape_bank.h"
#include "game/race/car_colours.h"
#include "game/race/cockpit.h"
#include "game/race/race_palette.h"
#include "game/race/race_state.h"
#include "raster/palette_match.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TRACK_FIRST = 0x90, TRACK_COUNT = 0x60, CAR_ENTRIES = 0xfa, OWN_COUNT = 0x17, DASH_COUNT = 0x30, SHAPE_DATA = 0x10, PALETTE_8BIT = 0x24, FILE_MAX = 16 << 20 };

/* the game's matcher on every entry: the lamps' and the special ones (0xfa..) are no colours of the car */
void race_colours_map(const RaceColours *c, uint8_t pal[768])
{
    for (int e = 0; e < CAR_ENTRIES; e++) {
        uint8_t *rgb = pal + 3 * e;
        const uint32_t packed = (uint32_t)rgb[2] | (uint32_t)rgb[1] << 8 | (uint32_t)rgb[0] << 16;
        const int i = palette_match_nearest(c->bgra, c->enabled, packed);
        rgb[0] = c->bgra[4 * i + 2], rgb[1] = c->bgra[4 * i + 1], rgb[2] = c->bgra[4 * i];
    }
}

int race_colours_make(const RaceColoursIn *in, RaceColours *out)
{
    memset(out, 0, sizeof *out);
    if (in->track6 == NULL) return 0;
    RacePalette *p = calloc(1, sizeof *p);
    RaceState *race = calloc(1, sizeof *race);
    Car *car = calloc(1, sizeof *car);
    if (p == NULL || race == NULL || car == NULL) {
        free(p), free(race), free(car);
        return 0;
    }
    for (int i = 0; i < RACE_PALETTE_COLOURS; i++) p->table[i] = (uint8_t)i;
    race->race_type = in->race, race->car_count = 1, race->cars[0] = car;
    race_palette_queue(p, TRACK_FIRST, TRACK_COUNT, in->track6);
    const uint8_t *own[RACE_CARS] = { in->own6 };
    race_palette_cars(p, race, own, in->carpal);
    if (in->dash6 != NULL) cockpit_queue_palette(p, in->dash6);
    race_palette_apply(p);
    race_palette_enabled_mask(p, race, p->enabled);
    if (in->fitted && in->bank != NULL && in->bank6 != NULL) {
        const RaceCarArt art[RACE_CARS] = { { .bank = (uint8_t *)(uintptr_t)in->bank, .palette = in->bank6 } };
        car_colours_fit(p, race, art, in->carpal != NULL, NULL, NULL);
    }
    memcpy(out->bgra, p->screen, sizeof out->bgra);
    memcpy(out->enabled, p->enabled, sizeof out->enabled);
    free(p), free(race), free(car);
    return 1;
}

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    long n = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    uint8_t *data = n > 0 && n <= FILE_MAX && fseek(f, 0, SEEK_SET) == 0 ? malloc((size_t)n) : NULL;
    if (data != NULL && fread(data, 1, (size_t)n, f) != (size_t)n) free(data), data = NULL;
    fclose(f);
    *size = data != NULL ? (size_t)n : 0;
    return data;
}

/* `name`'s colours in the bank as the race has them, 6 bits a channel: 1 when the bank has it with room for `count` */
static int colours6(uint8_t *bank, size_t size, const char name[4], int count, uint8_t *out)
{
    const uint8_t *shape = shape_bank_valid(bank, size) ? shape_bank_find(bank, (const uint8_t *)name) : NULL;
    const size_t need = SHAPE_DATA + 3 * (size_t)count;
    if (shape == NULL || (size_t)(shape - bank) > size || size - (size_t)(shape - bank) < need) return 0;
    const int shift = shape[0] == PALETTE_8BIT ? 2 : 0;
    for (int i = 0; i < 3 * count; i++) out[i] = (uint8_t)(shape[SHAPE_DATA + i] >> shift);
    return 1;
}

static int track_colours(const char *cd, const char *track, uint8_t out[TRACK_COUNT * 3])
{
    char path[1024];
    snprintf(path, sizeof path, "%s/SIMDATA/ETRACKFM/%s_001.FAM", cd, track);
    size_t size = 0;
    uint8_t *fam = read_file(path, &size);
    Chunk root, terrain, first;
    const int ok = fam != NULL && chunk_open(&root, fam, size) == CHUNK_OK && chunk_child(&root, FAM_CHILD_TERRAIN, &terrain) == CHUNK_OK && terrain.kind == CHUNK_KIND_HEADER &&
                   chunk_child(&terrain, 0, &first) == CHUNK_OK && first.kind == CHUNK_KIND_BITMAP && colours6((uint8_t *)(uintptr_t)first.data, first.size, "!pal", TRACK_COUNT, out);
    free(fam);
    return ok;
}

int race_colours_load(const char *cd, const char *track, const char *stem, const uint8_t *cfm, size_t cfm_size, int race, int fitted, RaceColours *out,
                      char *why, size_t why_cap)
{
    uint8_t track6[TRACK_COUNT * 3], own6[OWN_COUNT * 3], car6[256 * 3], dash6[DASH_COUNT * 3];
    if (!track_colours(cd, track, track6)) return snprintf(why, why_cap, "cannot read the colours of the game's track %s", track), 0;
    uint8_t *file = malloc(cfm_size != 0 ? cfm_size : 1);
    if (file == NULL) return snprintf(why, why_cap, "out of memory"), 0;
    memcpy(file, cfm, cfm_size);
    Chunk root, bank;
    if (chunk_open(&root, file, cfm_size) != CHUNK_OK || chunk_child(&root, 1, &bank) != CHUNK_OK || bank.kind != CHUNK_KIND_BITMAP ||
        !colours6((uint8_t *)(uintptr_t)bank.data, bank.size, "!PAL", 256, car6) || !colours6((uint8_t *)(uintptr_t)bank.data, bank.size, "!xxx", OWN_COUNT, own6)) {
        free(file);
        return snprintf(why, why_cap, "the car's file has no colours a race reads"), 0;
    }
    char path[1024];
    size_t carpal_size = 0, dash_size = 0;
    snprintf(path, sizeof path, "%s/SIMDATA/CARFAMS/CARPAL.FSH", cd);
    uint8_t *carpal = read_file(path, &carpal_size);
    if (carpal != NULL && !shape_bank_valid(carpal, carpal_size)) free(carpal), carpal = NULL;
    snprintf(path, sizeof path, "%s/SIMDATA/DASH/%sDH.FSH", cd, stem);
    uint8_t *dash = read_file(path, &dash_size);
    const int has_dash = dash != NULL && colours6(dash, dash_size, "!pal", DASH_COUNT, dash6);
    const RaceColoursIn in = { .track6 = track6, .own6 = own6, .dash6 = has_dash ? dash6 : NULL, .carpal = carpal, .bank = bank.data, .bank6 = car6, .race = race, .fitted = fitted };
    const int ok = race_colours_make(&in, out);
    free(dash), free(carpal), free(file);
    if (!ok) snprintf(why, why_cap, "out of memory");
    return ok;
}
