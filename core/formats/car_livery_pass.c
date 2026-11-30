#include "formats/car_livery_pass.h"

#include "formats/car_brake_lamp.h"
#include "formats/car_mask_codec.h"
#include "formats/chunk.h"
#include "formats/mesh.h"

#include <stdlib.h>
#include <string.h>

/* the number plates, in the high-detail texture's own texels (x, y, w, h; the texture's width tells it from the low-detail one's): left as they were by the repaint, as the plate's grey would take the paint */
static const struct { const char *stem, name[5]; int width, rects[REPAINT_KEEPS][4]; } PLATES[] = {
    { "ANSX", "rsid", 257, { { 0, 87, 13, 13 } } }, { "ANSX", "frnt", 65, { { 19, 17, 11, 6 } } },
    /* the Diablo VT: the plate, the narrow strip between the inner lamps (reverse and fog lenses, the lettering) and the two vents under
     * the lamps; the rest of the rear is body colour */
    { "LDIABL", "rear", 37, { { 20, 0, 10, 11 } } },
    { "LDIABL", "rsid", 284, { { 246, 83, 21, 16 }, { 220, 83, 64, 10 }, { 196, 100, 44, 9 }, { 268, 100, 16, 9 } } },
    { "LDIABL", "frnt", 24, { { 12, 5, 6, 4 } } },
    /* the Corvette's hatch glass (the top of the rear texture): dark teal the neighbour rule cannot tell from dark paint */
    { "CZR1", "rsid", 334, { { 0, 0, 334, 35 } } },
};

static void keep_plate_of(RepaintTexture *tex, const char *upper, const char name[4], int width)
{
    for (size_t k = 0; k < sizeof PLATES / sizeof *PLATES; k++)
        if (strcmp(PLATES[k].stem, upper) == 0 && memcmp(PLATES[k].name, name, 4) == 0 && PLATES[k].width == width) {
            tex->width = width;
            memcpy(tex->keep, PLATES[k].rects, sizeof tex->keep);
        }
}

/* The lightness (8 bits) under which a neutral colour is glass or shadow, not paint: a grey body (the NSX's ramp) needs it high, the
 * Diablo's black one low, a coloured body only for its greys. By the car's stem (upper case). */
int car_livery_glass_floor(const char *upper)
{
    if (strcmp(upper, "ANSX") == 0) return 72;
    if (strcmp(upper, "LDIABL") == 0) return 20;
    return 40;
}

/* 1 when `mask` (NULL: none) marks a texel of the `count` as paint */
static int mask_paints(const uint8_t *mask, size_t count)
{
    if (mask == NULL) return 0;
    for (size_t i = 0; i < count; i++)
        if (mask[i] == CAR_MASK_PAINT) return 1;
    return 0;
}

typedef struct {
    const CarLiveryPass *pass;
    CarLiveryBankFn fn;
    void *ctx;
} WalkJob;

/* the part of the walk (formats/car_bank_walk.h) that is the car's: the number plates, and the texture's mask */
static void texture_hook(void *user, int level, const char name[4], int width, int height, RepaintTexture *tex)
{
    const WalkJob *job = user;
    const CarLiveryPass *pass = job->pass;
    const size_t pixels = tex->count;
    keep_plate_of(tex, pass->upper, name, width);
    const int high_side = level == 0 && memcmp(name, "side", 4) == 0, high_back = level == 0 && memcmp(name, "back", 4) == 0, high_top = level == 0 && memcmp(name, "topp", 4) == 0, high_lamp = level == 0 && memcmp(name, "lite", 4) == 0, high_box = level == 0 && memcmp(name, "abox", 4) == 0;
    if (pass->mask != NULL && (tex->body != REPAINT_NONE || pass->every_texture || pass->skin || high_side || high_back || high_top || high_lamp || high_box))
        tex->mask = pass->mask(pass->mask_user, name, level, width, height);
    if (tex->body == REPAINT_NONE && pass->skin && mask_paints(tex->mask, pixels))
        tex->body = REPAINT_MAIN;   /* an added car's own texture (car texture add) is the body where its own mask paints */
    if (tex->body == REPAINT_NONE && tex->mask != NULL)   /* a traffic car's high bank has a side (some a back, the Warrior a top view "topp" and tail lamps "lite" in their surround, with the panel "abox" behind them) the catalogue cars have not (car_repaint_body_class leaves them out): a mask makes it a body texture */
        tex->body = high_side || high_top || high_box ? REPAINT_MAIN : high_back || high_lamp ? REPAINT_END : REPAINT_NONE;
}

static int bank_hook(void *user, const RepaintBank *bank, const CarBankMeta *meta)
{
    const WalkJob *job = user;
    return job->fn(bank, meta, job->ctx);
}

int car_livery_walk(uint8_t *cfm, size_t size, const CarLiveryPass *pass, CarLiveryBankFn bank, void *ctx)
{
    const WalkJob job = { pass, bank, ctx };
    const CarBankHooks hooks = { texture_hook, bank_hook };
    return car_bank_walk(cfm, size, &hooks, (void *)&job);
}

typedef struct {
    const uint8_t *rgb;
    int floor;
} ColourJob;

static int run_paint(const RepaintBank *bank, const CarBankMeta *meta, void *ctx)
{
    (void)meta;
    const ColourJob *j = ctx;
    return car_repaint_paint(bank, j->rgb, j->floor);
}

static int run_black(const RepaintBank *bank, const CarBankMeta *meta, void *ctx)
{
    (void)meta;
    const ColourJob *j = ctx;
    return car_repaint_fixed_black(bank, j->rgb, j->floor);
}

int car_livery_black(uint8_t *cfm, size_t size, const CarLiveryPass *pass, const uint8_t rgb[3])
{
    const ColourJob job = { rgb, car_livery_glass_floor(pass->upper) };
    return car_livery_walk(cfm, size, pass, run_black, (void *)&job);
}

int car_livery_paint(uint8_t *cfm, size_t size, const CarLiveryPass *pass, const uint8_t rgb[3])
{
    const ColourJob job = { rgb, car_livery_glass_floor(pass->upper) };
    return car_livery_walk(cfm, size, pass, run_paint, (void *)&job);
}

/* ----- flat polygons of the body (TEMPORARY, per car) ----- */

/* the cars whose model draws a part of the body with a flat colour reference: stem in upper case, the reference's label. The owner will fix the model; this table is the exception until then. */
static const struct { const char *stem, label[9]; } FLAT_BODY[] = {
    { "F512TR", "red" },   /* the rear strip: polygons 15 and 44 use the flat reference 28 (label "red", RGB 200 20 20) */
};

int car_livery_flat_paint(uint8_t *cfm, size_t size, const CarLiveryPass *pass, const uint8_t rgb[3])
{
    Chunk file;
    if (pass == NULL || pass->upper == NULL || rgb == NULL || chunk_open(&file, cfm, size) != CHUNK_OK) return 0;
    const uint32_t word = ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
    int changed = 0;
    for (size_t k = 0; k < sizeof FLAT_BODY / sizeof *FLAT_BODY; k++) {
        if (strcmp(FLAT_BODY[k].stem, pass->upper) != 0) continue;
        for (int level = 0; level < 2; level++) {   /* the high and the low detail mesh: children 0 and 2 */
            Chunk chunk;
            Mesh mesh;
            if (chunk_child(&file, 2 * level, &chunk) != CHUNK_OK || mesh_open(&mesh, &chunk) != MESH_OK) continue;
            for (uint32_t t = 0; t < mesh.texture_count; t++) {
                MeshTexture ref;
                if (mesh_texture(&mesh, t, &ref) != MESH_OK || ref.name[0] != '\0' || strncmp(ref.label, FLAT_BODY[k].label, sizeof ref.label) != 0) continue;
                if (mesh_texture_set_colour(&mesh, t, word) == MESH_OK) changed++;
            }
        }
    }
    return changed;
}

/* ----- lamps by the masks ----- */

enum { UNLAMP_RESERVED = 0xfa };   /* the entries from here on are the race's (the police's lights, the lamp's own) */

/* the entry (not a reserved one) whose colour is nearest the unlit lamp colour `six` (6 bits a channel), in the palette's own depth */
static int unlit_entry(const RepaintBank *bank, const uint8_t six[3])
{
    const int shift = bank->type == 0x22 ? 0 : 2;   /* 0x22: 6 bits a channel, 0x24: 8 */
    int best = 0;
    long best_d = -1;
    for (int e = 0; e < UNLAMP_RESERVED; e++) {
        long d = 0;
        for (int k = 0; k < 3; k++) {
            const long diff = (long)bank->palette[0][e * 3 + k] - ((long)six[k] << shift);
            d += diff * diff;
        }
        if (best_d < 0 || d < best_d) best = e, best_d = d;
    }
    return best;
}

static int run_unlamp(const RepaintBank *bank, const CarBankMeta *meta, void *ctx)
{
    (void)meta;
    const int *const row = ctx;
    if (bank->palette[0] == NULL || (bank->type != 0x22 && bank->type != 0x24)) return 0;
    uint8_t six[3];
    car_brake_lamp_colour(*row, 0, six);
    const uint8_t entry = (uint8_t)unlit_entry(bank, six);
    int changed = 0;
    for (int t = 0; t < bank->texture_count; t++) {
        const RepaintTexture *tex = &bank->textures[t];
        if (tex->mask == NULL) continue;
        for (size_t i = 0; i < tex->count; i++) {
            if (tex->pixels[i] != CAR_BRAKE_LAMP_ENTRY || (tex->mask[i] >= CAR_MASK_BRAKE && tex->mask[i] < CAR_MASK_BRAKE + 4)) continue;
            tex->pixels[i] = entry, changed++;
        }
    }
    return changed;
}

int car_livery_unlamp(uint8_t *cfm, size_t size, const CarLiveryPass *pass)
{
    int row = car_brake_lamp_row(pass->upper);
    return car_livery_walk(cfm, size, pass, run_unlamp, &row);
}

/* ----- the drafts of the masks: the race and the Studio's 3D view shine the same texels ----- */

typedef struct {
    CarLiveryDraftFn fn;
    void *user;
    int floor;
} DraftJob;

static int run_draft(const RepaintBank *bank, const CarBankMeta *meta, void *ctx)
{
    const DraftJob *j = ctx;
    uint8_t *keeps[CAR_BANK_MAX_TEXTURES] = { NULL };
    int ok = 1;
    for (int t = 0; t < bank->texture_count; t++) {
        keeps[t] = malloc(bank->textures[t].count > 0 ? bank->textures[t].count : 1);
        ok = ok && keeps[t] != NULL;
    }
    int paint = -1;
    if (ok) paint = car_repaint_draft(bank, j->floor, keeps);
    if (paint >= 0) {
        /* the bank's first palette ('!PAL') is what the textures' indices show; the second ('!xxx') holds only the car's own colours */
        const uint8_t *pal = bank->palette[0];
        const int shift = bank->type == 0x22 ? 2 : 0;
        uint8_t rgb[768];
        for (int i = 0; i < 768; i++) rgb[i] = (uint8_t)(pal[i] << shift);
        for (int t = 0; t < bank->texture_count; t++) {
            const RepaintTexture *tex = &bank->textures[t];
            if (tex->body == REPAINT_NONE || tex->width <= 0) continue;
            j->fn(j->user, meta->level, meta->name[t], tex->width, (int)(tex->count / (size_t)tex->width), tex->pixels, keeps[t], rgb);
        }
    }
    for (int t = 0; t < bank->texture_count; t++) free(keeps[t]);
    return paint > 0 ? paint : 0;
}

int car_livery_draft(uint8_t *cfm, size_t size, const CarLiveryPass *pass, CarLiveryDraftFn fn, void *user)
{
    /* the Corvette's dark teal body lies under its runtime floor (a lower one repaints eight lamp texels): the draft starts its fascia as paint */
    const DraftJob job = { fn, user, strcmp(pass->upper, "CZR1") == 0 ? 20 : car_livery_glass_floor(pass->upper) };
    return car_livery_walk(cfm, size, pass, run_draft, (void *)&job);
}

static void whole_texture_hook(void *user, int level, const char name[4], int width, int height, RepaintTexture *tex)
{
    texture_hook(user, level, name, width, height, tex);
    if (level != 0 || tex->body != REPAINT_NONE) return;
    tex->body = memcmp(name, "side", 4) == 0 || memcmp(name, "topp", 4) == 0 || memcmp(name, "abox", 4) == 0 ? REPAINT_MAIN : memcmp(name, "back", 4) == 0 || memcmp(name, "lite", 4) == 0 ? REPAINT_END : REPAINT_NONE;
}

int car_livery_draft_whole(uint8_t *cfm, size_t size, const CarLiveryPass *pass, CarLiveryDraftFn fn, void *user)
{
    const DraftJob job = { fn, user, car_livery_glass_floor(pass->upper) };
    const WalkJob walk = { pass, run_draft, (void *)&job };
    const CarBankHooks hooks = { whole_texture_hook, bank_hook };
    return car_bank_walk(cfm, size, &hooks, (void *)&walk);
}
