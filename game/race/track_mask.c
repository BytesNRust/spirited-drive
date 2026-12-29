#include "game/race/track_mask.h"

#include "game/race/lamp_boards.h"
#include "game/race/track_traits.h"
#include "game/race/tunnel_lamp_textures.h"
#include "game/sys/data_path.h"
#include "game/sys/port_log.h"

#include "formats/png.h"
#include "game/platform/platform.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_SIDE = 4096, REFLECTIVE_FROM = 128, MAX_MASKS = TRACK_TEXTURE_SLOTS + TRACK_SCENERY_TEXTURES, MAX_MARKED = 16 };

typedef struct {
    const TrackTexture *texture;
    uint8_t *mask;   /* NULL when not kept (a rally's road) */
    uint8_t *lit;    /* NULL when nothing is green */
    uint8_t *colour;  /* RGBA, the lit texels' colour at night (NAME_color.png); NULL when the mask has none */
} Entry;

static Entry masks[MAX_MASKS];
static int scenery_lit;   /* a board of the set track has a lit area */
static int mask_count;

/* a texel's marks: `reflective` (out) red 128 or more; `lamp` and `lit` (out, NULL when not asked) the yellow of a lamp, which is not reflective, and the green of a lit area */
static int parse_marks(const uint8_t *png, size_t len, int width, int height, uint8_t *reflective, uint8_t *lamp, uint8_t *lit)
{
    if (png == NULL || reflective == NULL || width <= 0 || height <= 0 || width > MAX_SIDE || height > MAX_SIDE) return 0;
    PngImage img;
    if (png_read(png, len, &img) != PNG_OK) return 0;
    for (int y = 0; y < height; y++) {
        const size_t sy = (size_t)y * img.height / (size_t)height;
        for (int x = 0; x < width; x++) {
            const size_t sx = (size_t)x * img.width / (size_t)width, at = sy * img.width + sx, out = (size_t)y * (size_t)width + (size_t)x;
            const uint8_t *c = img.indexed ? img.palette + 3 * img.pixels[at] : img.pixels + 4 * at;
            const int opaque = img.indexed || c[3] != 0;
            const int yellow = opaque && track_mask_yellow(c);
            reflective[out] = (uint8_t)(opaque && c[0] >= REFLECTIVE_FROM && !yellow);
            if (lamp != NULL) lamp[out] = (uint8_t)yellow;
            if (lit != NULL) lit[out] = (uint8_t)(opaque && track_mask_green(c));
        }
    }
    png_free(img.pixels);
    return 1;
}

int track_mask_parse(const uint8_t *png, size_t len, int width, int height, uint8_t *out) { return parse_marks(png, len, width, height, out, NULL, NULL); }
int track_mask_parse_lit(const uint8_t *png, size_t len, int width, int height, uint8_t *out, uint8_t *lit) { return parse_marks(png, len, width, height, out, NULL, lit); }

/* `mask_path`'s colour file (NAME_color.png beside NAME.png) over a width x height texture: malloc'd RGBA, NULL when there is none */
static uint8_t *load_colour(const char *mask_path, int width, int height)
{
    char path[DATA_PATH_MAX + 8];
    snprintf(path, sizeof path, "%.*s_color.png", (int)strlen(mask_path) - 4, mask_path);
    if (!data_path_exists(path)) return NULL;
    size_t size = 0;
    uint8_t *file = platform_read_file(path, &size);
    PngImage img;
    if (file == NULL || png_read(file, size, &img) != PNG_OK) {
        platform_free_file(file);
        port_log("track mask: cannot read %s\n", path);
        return NULL;
    }
    platform_free_file(file);
    uint8_t *out = malloc((size_t)width * (size_t)height * 4);
    for (int y = 0; out != NULL && y < height; y++)
        for (int x = 0; x < width; x++) {
            const size_t at = (size_t)y * img.height / (size_t)height * img.width + (size_t)x * img.width / (size_t)width;
            uint8_t *const to = out + ((size_t)y * (size_t)width + (size_t)x) * 4;
            if (img.indexed) memcpy(to, img.palette + 3 * img.pixels[at], 3), to[3] = 255;
            else memcpy(to, img.pixels + 4 * at, 4);
        }
    png_free(img.pixels);
    return out;
}

/* the mask file's reflective mask; with `lamp` not NULL its yellow marks and with `lit` not NULL its green ones (each a malloc'd width x height of 0 / 1, set when a file is found) */
/* candidate `r` (0 the dev override TNFS_TRACK_MASKS, then a mod's, the program's own data, the working directory, a development build's source tree) of `track`'s `file`; 0 none */
static int candidate(int r, const char *track, const char *file, char found[DATA_PATH_CANDIDATES][DATA_PATH_MAX], char path[DATA_PATH_MAX])
{
    const char *env = getenv("TNFS_TRACK_MASKS");
    if (r == 0) {
        if (env == NULL || env[0] == '\0') return 0;
        snprintf(path, DATA_PATH_MAX, "%s/%s/%s", env, track, file);
        return 1;
    }
    if (found[r - 1][0] == '\0') return 0;
    snprintf(path, DATA_PATH_MAX, "%s", found[r - 1]);
    return data_path_exists(path);   /* masks are optional: a data folder without this one is passed over, no "cannot read" line (i191); the dev override is read as named */
}

/* lamps.txt of `track` as a string, malloc'd; NULL when there is none */
static char *load_lines(const char *track)
{
    char file_name[256], found[DATA_PATH_CANDIDATES][DATA_PATH_MAX];
    snprintf(file_name, sizeof file_name, "track_masks/%s/lamps.txt", track);
    (void)data_path_candidates(file_name, found);
    for (int r = 0; r < 1 + DATA_PATH_CANDIDATES; r++) {
        char path[DATA_PATH_MAX];
        if (!candidate(r, track, "lamps.txt", found, path) || !data_path_exists(path)) continue;
        size_t size = 0;
        uint8_t *file = platform_read_file(path, &size);
        char *text = file != NULL ? malloc(size + 1) : NULL;
        if (text != NULL) memcpy(text, file, size), text[size] = '\0';
        platform_free_file(file);
        if (text != NULL) return text;
    }
    return NULL;
}

static uint8_t *load_marks(const char *track, const char *name, int width, int height, uint8_t **lamp, uint8_t **lit, uint8_t **colour)
{
    if (track == NULL || name == NULL || width <= 0 || height <= 0) return NULL;
    char file_name[256], found[DATA_PATH_CANDIDATES][DATA_PATH_MAX], leaf[64];
    snprintf(file_name, sizeof file_name, "track_masks/%s/%s.png", track, name);
    snprintf(leaf, sizeof leaf, "%s.png", name);
    (void)data_path_candidates(file_name, found);
    for (int r = 0; r < 1 + DATA_PATH_CANDIDATES; r++) {
        char path[DATA_PATH_MAX];
        if (!candidate(r, track, leaf, found, path)) continue;
        size_t size = 0;
        uint8_t *file = platform_read_file(path, &size);
        if (file == NULL) continue;
        uint8_t *mask = malloc((size_t)width * (size_t)height), *marks = lamp != NULL ? malloc((size_t)width * (size_t)height) : NULL;
        uint8_t *green = lit != NULL ? malloc((size_t)width * (size_t)height) : NULL;
        const int ok = mask != NULL && (lamp == NULL || marks != NULL) && (lit == NULL || green != NULL) && parse_marks(file, size, width, height, mask, marks, green);
        platform_free_file(file);
        if (ok) {
            if (r <= 1) port_log("track mask: %s\n", path);   /* a dev override's or a mod's: what a bug report needs */
            else port_log_detail("track mask: %s\n", path);   /* the port's own data: a detail */
            if (lamp != NULL) *lamp = marks;
            if (lit != NULL) *lit = green;
            if (colour != NULL && green != NULL && memchr(green, 1, (size_t)width * (size_t)height) != NULL) *colour = load_colour(path, width, height);
            return mask;
        }
        port_log("track mask: cannot read %s: not a %dx%d mask PNG\n", path, width, height);   /* there, but not a mask: said, then the next folder */
        free(mask);
        free(marks);
        free(green);
    }
    return NULL;
}

uint8_t *track_mask_load(const char *track, const char *name, int width, int height) { return load_marks(track, name, width, height, NULL, NULL, NULL); }

/* port (the lamps' marks): the lamps the yellow of the last track's slot masks name, one for each slot that has any */
static TunnelLampTexture marked[MAX_MARKED];
static uint8_t marked_set[MAX_MARKED][256];   /* the colours under each lamp's yellow (TunnelLampTexture.set) */
static int marked_count;
static char marked_track[16];

static const TrackTexture *marked_texture[MAX_MARKED];   /* the texture each lamp was marked on, and its yellow (width x height bytes, owned): track_lamp_marks_refresh reads it again */
static uint8_t *marked_yellow[MAX_MARKED];

static uint8_t *board_yellow[TRACK_SCENERY_TEXTURES];   /* a board's yellow (width x height, owned) */
static LampPlane boards[TRACK_SCENERY_TEXTURES];         /* every board the track has, with its yellow or none */
static int board_count;
static StreetLamp board_lamps[STREET_LAMPS_MAX];
static int board_lamp_count;

static void drop_boards(void)
{
    for (int s = 0; s < TRACK_SCENERY_TEXTURES; s++) free(board_yellow[s]), board_yellow[s] = NULL;
    board_count = 0, board_lamp_count = 0;
}

static void drop_marks(void)
{
    drop_boards();
    for (int i = 0; i < marked_count; i++) free(marked_yellow[i]), marked_yellow[i] = NULL, marked_texture[i] = NULL;
    marked_count = 0;
    marked_track[0] = '\0';
}

/* lamp `i`'s rectangle and colours from its texture's texels as they are now: the bounding box of the yellow, the palette entries under it (all of them are `set`; idx has the
 * most used, at most TUNNEL_LAMP_TEXTURE_COLOURS: the transparent and shadow entries are none). 0 when the yellow covers no texel. */
static int read_marked(int i)
{
    const TrackTexture *const t = marked_texture[i];
    const uint8_t *const lamp = marked_yellow[i];
    const int w = t->bitmap.width, h = t->bitmap.height;
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    unsigned count[256] = { 0 };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (!lamp[y * w + x]) continue;
            x0 = x < x0 ? x : x0, y0 = y < y0 ? y : y0, x1 = x > x1 ? x : x1, y1 = y > y1 ? y : y1;
            const uint8_t v = t->bitmap.payload[y * w + x];
            if (v < 0xFE) count[v]++;
        }
    if (x1 < 0) return 0;
    uint8_t *const set = marked_set[i];
    for (int c = 0; c < 256; c++) set[c] = count[c] > 0;   /* every colour the yellow shows stays bright (the table of before listed them and the ones only its rectangle showed) */
    TunnelLampTexture *const l = &marked[i];
    *l = (TunnelLampTexture){ .slot = l->slot, .rect = { x0, y0, x1, y1 }, .set = set };
    while (l->count < TUNNEL_LAMP_TEXTURE_COLOURS) {
        int best = -1;
        for (int c = 0; c < 256; c++)
            if (count[c] > 0 && (best < 0 || count[c] > count[best])) best = c;
        if (best < 0) break;
        l->idx[l->count++] = (uint8_t)best;
        count[best] = 0;
    }
    return 1;
}

/* the lamp of road texture slot `slot`: kept with its yellow (`lamp`, taken) and read (read_marked) */
static void mark_lamp(int slot, const TrackTexture *t, uint8_t *lamp)
{
    if (marked_count >= MAX_MARKED || t->bitmap.payload == NULL) {
        free(lamp);
        return;
    }
    const int i = marked_count;
    marked[i].slot = slot, marked_texture[i] = t, marked_yellow[i] = lamp;
    if (!read_marked(i)) {
        free(lamp);
        marked_yellow[i] = NULL, marked_texture[i] = NULL;
        return;
    }
    marked_count++;
    const TunnelLampTexture *const l = &marked[i];
    port_log_detail("lamp marks: slot %d, %d colours, rect %d,%d to %d,%d\n", slot, l->count, l->rect[0], l->rect[1], l->rect[2], l->rect[3]);
}

void track_lamp_marks_refresh(void)
{
    for (int i = 0; i < marked_count; i++)
        if (marked_texture[i]->bitmap.payload != NULL && read_marked(i))
            port_log_detail("lamp marks: slot %d read again (the race's palette): %d colours, first %d\n", marked[i].slot, marked[i].count, marked[i].idx[0]);
}

/* `slot` >= 0: a road texture slot (its yellow makes a lamp); else a board, whose yellow goes to `*yellow`; `reflective` 0 keeps no reflective mask (a rally's road) */
static int keep(const char *track, const char *name, const TrackTexture *t, int slot, int reflective, uint8_t **yellow)
{
    if (!t->present || t->bitmap.width <= 0 || t->bitmap.height <= 0) return 0;
    uint8_t *lamp = NULL, *lit = NULL, *colour = NULL;
    uint8_t *mask = load_marks(track, name, t->bitmap.width, t->bitmap.height, &lamp, &lit, &colour);
    const int found = mask != NULL;   /* a mask file of this texture's, whatever it marks */
    const size_t n = (size_t)t->bitmap.width * (size_t)t->bitmap.height;
    if (lit != NULL && memchr(lit, 1, n) == NULL) free(lit), lit = NULL;
    if (mask != NULL && !reflective) free(mask), mask = NULL;
    if ((mask != NULL || lit != NULL) && mask_count < MAX_MASKS) masks[mask_count++] = (Entry){ t, mask, lit, colour };
    else free(mask), free(lit), free(colour);
    if (lamp != NULL && memchr(lamp, 1, n) == NULL) free(lamp), lamp = NULL;
    if (slot < 0) *yellow = lamp;
    else if (lamp != NULL) mark_lamp(slot, t, lamp);   /* it keeps the yellow */
    return found;
}

/* the yellow of a board in the mask of the CD track an added track looks like; NULL when there is none */
static uint8_t *look_yellow(const char *look, const char *name, const TrackTexture *t)
{
    if (!t->present || t->bitmap.width <= 0 || t->bitmap.height <= 0) return NULL;
    uint8_t *lamp = NULL;
    uint8_t *const mask = load_marks(look, name, t->bitmap.width, t->bitmap.height, &lamp, NULL, NULL);
    free(mask);
    if (mask != NULL && memchr(lamp, 1, (size_t)t->bitmap.width * (size_t)t->bitmap.height) != NULL) return lamp;
    free(lamp);
    return NULL;
}

static int same_track(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) return 0;
    return *a == *b;
}

int track_masks_set_race(const char *track, const TrackArt *art, int rally)
{
    for (int i = 0; i < mask_count; i++) free(masks[i].mask), free(masks[i].lit), free(masks[i].colour);
    mask_count = 0, scenery_lit = 0;
    drop_marks();
    if (track == NULL || art == NULL) return 0;
    snprintf(marked_track, sizeof marked_track, "%s", track);
    char name[32], look[16];   /* port (studio clones): a clone's board with no mask of its own, and its lamps.txt, are the CD track's */
    snprintf(look, sizeof look, "%s", track_look_of(track));
    for (char *c = look; *c != '\0'; c++) *c = (char)toupper((unsigned char)*c);
    const int cloned = !same_track(look, track);
    for (int s = 0; s < TRACK_TEXTURE_SLOTS; s++) {   /* a rally's road has no cat's eyes (no reflective mask), but its lamps are the track's all the same */
        snprintf(name, sizeof name, "slot_%02d", s);
        keep(track, name, &art->slots[s][0], s, !rally, NULL);
    }
    for (int s = 0; s < TRACK_SCENERY_TEXTURES; s++) {
        snprintf(name, sizeof name, "scenery_%02d", s);
        if (!keep(track, name, &art->scenery[s], -1, 1, &board_yellow[s]) && cloned) board_yellow[s] = look_yellow(look, name, &art->scenery[s]);
        scenery_lit |= track_lit_for(&art->scenery[s]) != NULL;
        if (art->scenery[s].present) boards[board_count++] = (LampPlane){ s, art->scenery[s].bitmap.width, art->scenery[s].bitmap.height, board_yellow[s] };
    }
    char *lines = load_lines(track);
    if (lines == NULL && cloned) lines = load_lines(look);
    board_lamp_count = lamp_boards_build(lines, boards, board_count, board_lamps, STREET_LAMPS_MAX);
    free(lines);
    int reflective = 0;
    for (int i = 0; i < mask_count; i++) reflective += masks[i].mask != NULL;
    return reflective;
}

int track_masks_set(const char *track, const TrackArt *art) { return track_masks_set_race(track, art, 0); }

const uint8_t *track_mask_for(const TrackTexture *t)
{
    for (int i = 0; t != NULL && i < mask_count; i++)
        if (masks[i].texture == t) return masks[i].mask;
    return NULL;
}

const uint8_t *track_lit_for(const TrackTexture *t)
{
    for (int i = 0; t != NULL && i < mask_count; i++)
        if (masks[i].texture == t) return masks[i].lit;
    return NULL;
}

const uint8_t *track_lit_colour_for(const TrackTexture *t)
{
    for (int i = 0; t != NULL && i < mask_count; i++)
        if (masks[i].texture == t) return masks[i].colour;
    return NULL;
}

void track_masks_unlit_scenery(const TrackArt *art, int s)
{
    for (int i = 0; art != NULL && s >= 0 && s < TRACK_SCENERY_TEXTURES && i < mask_count; i++)
        if (masks[i].texture == &art->scenery[s]) free(masks[i].lit), masks[i].lit = NULL;
}

int track_board_lamps(const char *track, StreetLamp *out, int max)
{
    if (track == NULL || out == NULL || marked_track[0] == '\0' || !same_track(track_look_of(track), track_look_of(marked_track))) return 0;   /* a clone's boards, asked for by either name */
    const int n = board_lamp_count < max ? board_lamp_count : max;
    if (n > 0) memcpy(out, board_lamps, (size_t)n * sizeof *out);
    return n > 0 ? n : 0;
}

int track_has_lit_scenery(void) { return scenery_lit; }

const char *track_masks_track(void) { return marked_track; }

int track_has_lit(void)
{
    for (int i = 0; i < mask_count; i++)
        if (masks[i].lit != NULL) return 1;
    return 0;
}

int track_lamp_marks(const char *track, const TunnelLampTexture **out)
{
    if (track == NULL || marked_count == 0 || !same_track(track_look_of(track), track_look_of(marked_track))) return 0;   /* a clone's own marks, asked for by either name */
    if (out != NULL) *out = marked;
    return marked_count;
}

int track_lamps_for(const char *track, const TunnelLampTexture **out)
{
    const int n = track_lamp_marks(track, out);
    return n > 0 ? n : tunnel_lamp_textures_for(track_look_of(track), out);
}
