#include "viewer/drive_palette.h"

#include "game/race/race_palette.h"
#include "game/race/track_palette_repair.h"
#include "game/gfx/palette_match.h"
#include "game/sys/palette.h"
#include "game/sys/shape_bank.h"

#include "game/race/car_colours.h"
#include "game/race/hud_colours.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/race/lamp_emissive.h"
#include "game/race/police_lights.h"
#include "viewer/drive_lamps.h"
#include "viewer/drive_light.h"
#include "game/race/tunnel_lamp_textures.h"
#include "game/race/track_mask.h"
#include "game/viewer/shade_fit.h"
#include <stdlib.h>
#include <string.h>

enum {
    LAMP_ENTRIES = 4,           /* port (emissive lamps): the position light's, the lit brake light's, the headlight's and the reversing light's shared entries */
    LAMP_SCAN_FIRST = 0x30,     /* port (emissive lamps): the entries a shared lamp colour may take: the cars' slots on, below the HUD's */
    LAMP_SCAN_LAST = 0xef,      /* 0xf0..0xf9 are the HUD's (hud_colours.c), 0xfa.. the police's, the pointer's and the see-through */
    PALETTE_8_BITS = 0x24,      /* a '!pal' of 8-bit channels; 0x22 is 6-bit */
    SHAPE_PIXELS = 0x10,
    TRACK_FIRST = 0x90,         /* 0044c36c: the track's first 0x60 colours */
    TRACK_COUNT = 0x60
};

enum { RESERVE_MAX = 12 };   /* the entries the exe leaves free after the cars are mapped, CL1 at night */
enum { NIGHT_LAMP_ENTRIES = 8, NIGHT_LAMP_MAX = NIGHT_LAMP_ENTRIES + 8 };   /* + the street lamp's, the windows' and the lit areas' (drive_light_street_lamp_entries) */

static const uint8_t TRACK_PAL[4] = { '!', 'p', 'a', 'l' };
static const uint8_t MODEL_PAL[4] = { '!', 'P', 'A', 'L' };

/* The buffers are the caller's, read from files: writable. */
/* port: NULL too for a bank the palette's readers cannot read within its bytes (shape_bank_valid: a damaged or hostile mod's
 * track); its colours are then left as they are */
static uint8_t *bank_of(const Chunk *c)
{
    if (c->kind != CHUNK_KIND_BITMAP) return NULL;
    if (shape_bank_valid(c->data, c->size)) return (uint8_t *)(uintptr_t)c->data;
    port_log("drive_palette: a track bank is not one the game can read\n");
    return NULL;
}

/* A track bank's palette as 6 bits a channel: 0044c36c turns a type 0x24
 * '!pal' into one in place (>> 2). The cars' come from their loader
 * (00457d40), which does the same for each CFM's '!PAL' and '!xxx'. */
static const uint8_t *palette6(uint8_t *bank, const uint8_t name[4])
{
    uint8_t *shape = bank != NULL ? shape_bank_find(bank, name) : NULL;
    if (shape == NULL) return NULL;
    if (shape[0] == PALETTE_8_BITS) {
        for (int i = 0; i < PALETTE_BYTES; i++) shape[SHAPE_PIXELS + i] >>= 2;
        shape[0] = 0x22;
    }
    return shape + SHAPE_PIXELS;
}

/* The banks of a wwww's children (or the chunk itself when it is one). */
/* A palette as the time of day tints it (004471dc; the exe tints each in place before it queues or maps it): a copy, as the file's colours stay for the next race.
 * `pool` of MAP_PALETTES holds them: the queued writes read them later. */
enum { PALETTE_COLOURS = PALETTE_BYTES / 3 };
static const uint8_t *tinted(RacePalette *p, const uint8_t *palette, uint8_t copy[PALETTE_BYTES])
{
    if (palette == NULL) return NULL;
    memcpy(copy, palette, PALETTE_BYTES);
    race_palette_tint(p, 0, PALETTE_COLOURS, copy);
    return copy;
}

/* (with `used` set nothing is remapped: the entries the banks, as mapped, show are marked) */
static void map_track_bank(RacePalette *p, uint8_t *bank, const uint8_t *palette, uint8_t *used)
{
    if (bank == NULL) return;
    if (used != NULL) race_palette_bank_entries(bank, used);
    else race_palette_remap_world_bank(p, bank, palette, port_light_effects() && port_light_engine() == 2);   /* the new light's world: the old one and the original's stay the exe's */
}

static void remap_track_banks(RacePalette *p, const Chunk *c, const uint8_t *palette, uint8_t *used)
{
    if (c->kind == CHUNK_KIND_BITMAP) {
        map_track_bank(p, bank_of(c), palette, used);
        return;
    }
    Chunk child;
    for (uint32_t i = 0; c->kind == CHUNK_KIND_HEADER && i < c->count; i++)
        if (chunk_child(c, i, &child) == CHUNK_OK && child.kind == CHUNK_KIND_BITMAP)
            map_track_bank(p, bank_of(&child), palette, used);
}

/* 004576f0 (from 004585e4): each scenery model's bank (FAM child 3) queued
 * with its own '!PAL' (004b1160), upper case: the midday FAMs' model banks
 * have only that one, the others a '!pal' too. */
static void remap_model_banks(RacePalette *p, const Chunk *models, uint8_t *used)
{
    Chunk pair, bank;
    for (uint32_t i = 0; models->kind == CHUNK_KIND_HEADER && i < models->count; i++) {
        if (chunk_child(models, i, &pair) != CHUNK_OK || pair.kind != CHUNK_KIND_HEADER) continue;
        for (uint32_t k = 0; k < pair.count; k++) {
            if (chunk_child(&pair, k, &bank) != CHUNK_OK || bank.kind != CHUNK_KIND_BITMAP) continue;
            uint8_t copy[PALETTE_BYTES];
            const uint8_t *own = tinted(p, palette6(bank_of(&bank), MODEL_PAL), copy);
            if (own != NULL) map_track_bank(p, bank_of(&bank), own, used);
        }
    }
}

/* 004574ec's car fields as the loader (00457d40) left them: the high and
 * low detail banks with their '!PAL', the high detail object. */
static RaceCarArt car_art_of(CarLoad *c)
{
    RaceCarArt art = { 0 };
    if (c == NULL) return art;
    art.bank = c->has_bank[0] && c->palette[0] != NULL ? (uint8_t *)(uintptr_t)c->bank[0].data : NULL;
    art.palette = c->palette[0];
    art.bank2 = c->has_bank[1] && c->palette[1] != NULL ? (uint8_t *)(uintptr_t)c->bank[1].data : NULL;
    art.palette2 = c->palette[1];
    art.mesh = &c->object[0];
    return art;
}

static void car_art(const RaceState *race, CarLoad *const cars[RACE_CARS], RaceCarArt art[RACE_CARS])
{
    (void)race;
    for (int i = 0; i < RACE_CARS; i++) art[i] = car_art_of(cars[i]);
}

static uint32_t police_of(const RaceState *race)
{
    return race->unknown_4fbab8 != 0 ? race_police_slots(race) : 0u;
}

static void remap_cars(RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS])
{
    RaceCarArt art[RACE_CARS];
    car_art(race, cars, art);
    race_palette_remap_cars(p, race->car_count, art, police_of(race));
}

static void map_world(RacePalette *p, const Chunk *fam, const Chunk *terrain, const uint8_t *track, uint8_t *used)
{
    Chunk scenery, horizon, models;
    remap_track_banks(p, terrain, track, used);
    if (chunk_child(fam, FAM_CHILD_SCENERY, &scenery) == CHUNK_OK) remap_track_banks(p, &scenery, track, used);
    if (chunk_child(fam, FAM_CHILD_HORIZON, &horizon) == CHUNK_OK) {
        uint8_t copy[PALETTE_BYTES];
        const uint8_t *sky = tinted(p, palette6(bank_of(&horizon), TRACK_PAL), copy);
        remap_track_banks(p, &horizon, sky != NULL ? sky : track, used);
    }
    if (chunk_child(fam, FAM_CHILD_OBJECTS, &models) == CHUNK_OK) remap_model_banks(p, &models, used);
}

/* port (car colours): the cars' slots of the screen palette, fitted to the colours the cars show (car_colours.h); the entries the world is
 * mapped to are left as they are, so the scenery is what the exe maps it to whatever the cars are */
static void fit_cars(RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS], const uint8_t *carpal, const uint8_t keep[256])
{
    RaceCarArt art[RACE_CARS];
    car_art(race, cars, art);
    CarFitReport report;
    const int changed = car_colours_fit(p, race, art, carpal != NULL && shape_bank_find((uint8_t *)(uintptr_t)carpal, (const uint8_t[4]){ '!', 'P', 'A', 'L' }) != NULL, keep, &report);
    for (int i = 0; i < report.count; i++) {
        const CarFitBlock *b = &report.block[i];
        port_log_detail("car_colours: entries %d..%d for %s: %d colours, %d new, distance %.1f -> %.1f\n", b->first, b->first + b->count - 1,
                 b->car >= 0 ? "one car" : "every car", b->colours, b->changed, b->before, b->after);
    }
    port_log_detail("car_colours: %d entries fitted\n", changed);
}

/* port (car colours): the entries the light effects will want (the police car's four, the cars' lamps' four, the night's tunnel and street lamps'). The fit fills the cars' blocks
 * and the cars are then mapped over everything the world leaves free, so the lamps, the police and the night found none (police 0 of 4, night lamps 0 of 12; the exe's 12 free
 * entries were 4 after the fit). The entries of the track's range (0x90 on: the fit never writes them) that the world and the dash do not show are taken out here, the
 * cars' search no longer reaches them, and the searches of the lamps find them as they find the free ones without the fit. `used` is the world's and the dash's; the
 * entries taken are added to it (the fit keeps them as they are) . */
static void reserve_for_lights(RacePalette *p, const RaceState *race, uint8_t used[RACE_PALETTE_COLOURS])
{
    const TunnelLampTexture *lamps = NULL;
    const int street = drive_light_street_lamp_entries();
    const int night = drive_light_night_lamps(&lamps) > 0 || street > 0 ? (drive_light_night() || drive_light_night_lamps(NULL) > 0 ? NIGHT_LAMP_ENTRIES : 0) + street : 0;
    const int want = (race->unknown_4fbab8 != 0 ? 4 : 0) + (port_emissive_lamps() ? LAMP_ENTRIES : 0) + night;
    if (want <= 0) return;
    uint8_t unavailable[RACE_PALETTE_COLOURS], rgb[RACE_PALETTE_COLOURS * 3], picked[RESERVE_MAX];
    for (int e = 0; e < RACE_PALETTE_COLOURS; e++) {
        unavailable[e] = used[e] || e < TRACK_FIRST;
        memcpy(rgb + 3 * e, p->screen_rgbx + 4 * e, 3);
    }
    const int room = want < RESERVE_MAX ? want : RESERVE_MAX;
    int found = lamp_pick_entries(unavailable, p->enabled, rgb, TRACK_FIRST, LAMP_SCAN_LAST, room, picked);
    if (found < room) {   /* the rest from the cars' blocks the world leaves free, as many as the exe leaves free in all */
        memcpy(unavailable, used, sizeof unavailable);
        found += lamp_pick_entries(unavailable, p->enabled, rgb, LAMP_SCAN_FIRST, TRACK_FIRST - 1, room - found, picked + found);
    }
    for (int i = 0; i < found; i++) used[picked[i]] = 1, p->enabled[picked[i]] = 0;
    if (found > 0 && p->inverse != NULL) race_palette_inverse(p);
    port_log_detail("car_colours: %d of %d entries kept for the light effects\n", found, want);
}

/* port (car colours): with the palette as the exe has it at this point (the dash and the search set made), the world is mapped as the exe maps
 * it, the entries it and the dash show are kept, and the cars' slots are fitted to the rest; the fitted entries are then the cars' alone for the
 * port's tables of the world (palette_world_hide), and the search a car is mapped by is made again for the new colours */
static void fit_after_world(RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS], const uint8_t *carpal, const Chunk *fam,
                            const Chunk *terrain, const uint8_t *track, const uint8_t *dash_bank, uint8_t *before_out)
{
    uint8_t used[RACE_PALETTE_COLOURS] = { 0 }, table[RACE_PALETTE_COLOURS], before[sizeof p->screen_rgbx], hidden[RACE_PALETTE_COLOURS] = { 0 };
    memcpy(table, p->table, sizeof table);
    map_world(p, fam, terrain, track, NULL);
    map_world(p, fam, terrain, track, used);
    if (dash_bank != NULL) race_palette_bank_entries(dash_bank, used);
    reserve_for_lights(p, race, used);
    memcpy(p->table, table, sizeof table);   /* the cars' mapping starts from the exe's identity (0xfa.. map to themselves) */
    memcpy(before, p->screen_rgbx, sizeof before);
    fit_cars(p, race, cars, carpal, used);
    for (int e = 0; e < RACE_PALETTE_COLOURS; e++) hidden[e] = memcmp(before + 4 * e, p->screen_rgbx + 4 * e, 3) != 0;
    palette_world_hide(hidden);
    if (p->inverse != NULL) race_palette_inverse(p);
    if (before_out != NULL) memcpy(before_out, before, sizeof before);
}

/* the search set without the entries the fit gave the cars (the inverse made again for it, where there is one) */
static void hide_fitted(RacePalette *p)
{
    const uint8_t *hidden = palette_world_hidden();
    for (int e = 0; e < RACE_PALETTE_COLOURS; e++)
        if (hidden[e]) p->enabled[e] = 0;
    if (p->inverse != NULL) race_palette_inverse(p);
}

/* port (emissive lamps): the entries the world, the dash, the cars' textures and their meshes' colours show, and those the race writes by itself */
static int strip_black = -1;   /* the entry the HUD filled its strip with (drive_hud_start): no lamp may take it, though no texture draws with it */

static void used_entries(const RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS], const Chunk *fam, const Chunk *terrain,
                         const uint8_t *track, const uint8_t *dash_bank, uint8_t used[RACE_PALETTE_COLOURS])
{
    memset(used, 0, RACE_PALETTE_COLOURS);
    map_world((RacePalette *)(uintptr_t)p, fam, terrain, track, used);
    if (dash_bank != NULL) race_palette_bank_entries(dash_bank, used);
    RaceCarArt art[RACE_CARS];
    car_art(race, cars, art);
    for (int i = 0; i < RACE_CARS; i++) {
        if (art[i].bank != NULL) race_palette_bank_entries(art[i].bank, used);
        if (art[i].bank2 != NULL) race_palette_bank_entries(art[i].bank2, used);
        for (uint32_t k = 0; art[i].mesh != NULL && k < art[i].mesh->texture_count; k++) used[art[i].mesh->textures[k].colour & 0xff] = 1;
    }
    for (int i = 0; i < RACE_PALETTE_SLOTS; i++)
        if (p->slot_colours[i] != 0) used[p->slot_colours[i]] = 1;
    for (int e = LAMP_SCAN_LAST + 1; e < RACE_PALETTE_COLOURS; e++) used[e] = 1;   /* the HUD's, the police lights, the pointer, the see-through */
    if (strip_black >= 0) used[strip_black] = 1;
}

/* port (emissive lamps): the shared entries the wanted lamps take, written once and out of every search. */
static void lamp_set_aside(RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS], const Chunk *fam, const Chunk *terrain,
                           const uint8_t *track, const uint8_t *dash_bank, const int wanted[LAMP_ENTRIES], const char *const name[LAMP_ENTRIES],
                           uint8_t entry[LAMP_ENTRIES], uint8_t exempt[RACE_PALETTE_COLOURS])
{
    uint8_t used[RACE_PALETTE_COLOURS], free_entries[LAMP_ENTRIES], rgb[RACE_PALETTE_COLOURS * 3];
    used_entries(p, race, cars, fam, terrain, track, dash_bank, used);
    for (int e = 0; e < RACE_PALETTE_COLOURS; e++) memcpy(rgb + 3 * e, p->screen_rgbx + 4 * e, 3);
    const int want = wanted[0] + wanted[1] + wanted[2] + wanted[3];
    const int found = lamp_pick_entries(used, p->enabled, rgb, LAMP_SCAN_FIRST, LAMP_SCAN_LAST, want, free_entries);
    int next = 0;
    for (int k = 0; k < LAMP_ENTRIES; k++) {
        if (!wanted[k]) continue;
        if (next < found) entry[k] = free_entries[next++];
        else port_log("emissive_lamps: no free palette entry for the %s: those texels stay as the exe has them\n", name[k]);
    }
    port_log_detail("emissive_lamps: %d of %d shared entries free (position %d, lit brake %d, headlight %d, reversing %d)\n", found, want, entry[0], entry[1], entry[2], entry[3]);
    const uint8_t colour[LAMP_ENTRIES][3] = { { LAMP_POSITION_R, LAMP_POSITION_G, LAMP_POSITION_B }, { LAMP_BRAKE_R, LAMP_BRAKE_G, LAMP_BRAKE_B },
                                              { LAMP_HEADLIGHT_R, LAMP_HEADLIGHT_G, LAMP_HEADLIGHT_B }, { LAMP_REVERSE_R, LAMP_REVERSE_G, LAMP_REVERSE_B } };
    uint8_t hidden[RACE_PALETTE_COLOURS];
    memcpy(hidden, palette_world_hidden(), sizeof hidden);
    for (int k = 0; k < LAMP_ENTRIES; k++) {
        if (entry[k] == 0) continue;
        race_palette_write(p, entry[k], 1, colour[k]);
        p->enabled[entry[k]] = 0, hidden[entry[k]] = 1, exempt[entry[k]] = 1;   /* no search picks it, no table of the world maps to it */
    }
    palette_world_hide(hidden);
    palette_usable_set(p->enabled);
    if (p->inverse != NULL) race_palette_inverse(p);
}

/* port (police_lights.h): the police flash's entries set aside like the lamps', when a police car is in the race. */
static void police_set_aside(RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS], const Chunk *fam, const Chunk *terrain,
                             const uint8_t *track, const uint8_t *dash_bank, const uint8_t entry[LAMP_ENTRIES], uint8_t exempt[RACE_PALETTE_COLOURS])
{
    /* port (police_lights.h): a police car in the race (police mode on) flashes with two entries of its own, pure red and pure blue, set aside like the lamps' (no
     * search picks them, no table of the world maps to them, the tint and the light leave them), since the palette's nearest to blue is a dull (20,65,150) */
    police_lights_set_entries(0, 0, 0, 0);
    if (race != NULL && race->unknown_4fbab8 != 0) {
        uint8_t used[RACE_PALETTE_COLOURS], pair[4], rgb[RACE_PALETTE_COLOURS * 3];
        used_entries(p, race, cars, fam, terrain, track, dash_bank, used);
        for (int k = 0; k < LAMP_ENTRIES; k++) used[entry[k]] = 1;
        for (int e = 0; e < RACE_PALETTE_COLOURS; e++) memcpy(rgb + 3 * e, p->screen_rgbx + 4 * e, 3);
        const int found = lamp_pick_entries(used, p->enabled, rgb, LAMP_SCAN_FIRST, LAMP_SCAN_LAST, 4, pair);
        port_log("police_lights: %d of 4 palette entries set aside for the red and blue flash\n", found);
        if (found >= 2) {   /* the two rims are enough; a centre not found stays 0 and police_lights_table uses its rim */
            /* COPMUST.CFM's !PAL (police_lights.h): the rims 0xfb (252,0,0) and 0xfd (0,0,252) first, then the centres 0xfa (252,100,84) and 0xfc (76,124,252), in 6 bits */
            static const uint8_t colour[4][3] = { { 63, 0, 0 }, { 0, 0, 63 }, { 63, 25, 21 }, { 19, 31, 63 } };
            uint8_t hidden[RACE_PALETTE_COLOURS];
            memcpy(hidden, palette_world_hidden(), sizeof hidden);
            uint8_t core[2][3];
            police_glow_core(1, core[0]);
            police_glow_core(0, core[1]);
            for (int k = 0; k < found; k++) race_palette_write(p, pair[k], 1, k >= 2 && port_police_glow() ? core[k - 2] : colour[k]);
            for (int k = 0; k < found; k++) p->enabled[pair[k]] = 0, hidden[pair[k]] = 1, exempt[pair[k]] = 1;
            palette_world_hide(hidden);
            palette_usable_set(p->enabled);
            if (p->inverse != NULL) race_palette_inverse(p);
            police_lights_set_found(pair, found);
        }
    }
}

/* port (emissive lamps, lamp_emissive.h): the cars' lamp texels armed, the slots' own lamp entries kept lit whatever the light, and for the position light and
 * the headlight two entries nothing shows: a shared entry each, written once and out of every search. With none free that kind stays as it is. */
static void emissive_lamps(RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS], const Chunk *fam, const Chunk *terrain,
                           const uint8_t *track, const uint8_t *dash_bank)
{
    if (!port_emissive_lamps()) return;
    drive_lamps_arm();
    for (int i = 0; i < DRIVE_LAMP_SLOTS && i < RACE_CARS; i++)   /* a lamp texel the car's objects do not draw is one the toggle cannot light */
        if (drive_lamps_count(i) > 0 && cars[i] != NULL)
            port_log_detail("emissive_lamps: slot %d: %d lamp texels, %d in the textures the high detail body draws, %d in the low detail's\n", i,
                     drive_lamps_count(i), drive_lamps_reached(i, &cars[i]->object[0]), drive_lamps_reached(i, &cars[i]->object[1]));
    for (int i = 0; i < DRIVE_LAMP_SLOTS && i < RACE_CARS; i++)
        if (drive_lamps_count(i) > 0 && cars[i] != NULL && drive_lamps_reached(i, &cars[i]->object[0]) == 0)
            port_log("emissive_lamps: slot %d: the masks mark no lamp in the high detail body: they show only from far away\n", i);
    int brake = 0, position = 0, headlight = 0, reverse = 0;
    for (int i = 0; i < DRIVE_LAMP_SLOTS; i++) {
        brake |= drive_lamps_has(i, LAMP_BRAKE), position |= drive_lamps_has(i, LAMP_POSITION), headlight |= drive_lamps_has(i, LAMP_HEADLIGHT);
        reverse |= drive_lamps_has(i, LAMP_REVERSE);
    }
    position |= brake;   /* a brake texel shows the position light's entry while the brake is off */
    uint8_t entry[LAMP_ENTRIES] = { 0 }, exempt[RACE_PALETTE_COLOURS] = { 0 };   /* position, brake lit, headlight */
    const int wanted[LAMP_ENTRIES] = { position, brake, headlight, reverse };
    const char *const name[LAMP_ENTRIES] = { "position light", "lit brake light", "headlight", "reversing light" };
    if (position || headlight || reverse) {
        lamp_set_aside(p, race, cars, fam, terrain, track, dash_bank, wanted, name, entry, exempt);
    }
    police_set_aside(p, race, cars, fam, terrain, track, dash_bank, entry, exempt);
    palette_emissive_set(exempt);   /* only the shared entries: no texel shows them by day */
    drive_lamps_set_entries(entry[1], entry[0], entry[2], entry[3]);
}

/* port (night, tunnel_lamp_textures.h): the tunnel lamps' colours must stay lit in the night's light, which the tint of the palette would darken (the lamps' entries are
 * shared with the sky and the windows). A pool of entries nothing shows is set aside here, out of every search and the world's tables and out of the tint;
 * drive_light_lamps_night fills them with the colours the lamps' textures show once the textures are in the race palette's terms. */

/* port: the shade table (the HUD's remap, the shadow quad's darkening) was matched before the entries were set aside: a colour whose darker one is a set-aside
 * entry (about to become a lamp colour) takes the nearest still enabled to the colour that entry had. */
static void shade_off_set_aside(const RacePalette *p, uint8_t *shade, const uint8_t aside[RACE_PALETTE_COLOURS])
{
    if (shade == NULL) return;
    for (int i = 0; i < RACE_PALETTE_COLOURS; i++) {
        const uint8_t to = shade[i];
        if (!aside[to]) continue;
        const uint32_t rgb = (uint32_t)p->screen_rgbx[4 * to] | (uint32_t)p->screen_rgbx[4 * to + 1] << 8 | (uint32_t)p->screen_rgbx[4 * to + 2] << 16;
        const PaletteMatch m = { p->inverse, p->screen_rgbx, p->enabled };
        shade[i] = (uint8_t)palette_match_rgb(&m, rgb);
    }
}

/* port: and the entries the cars' lamps and the police's lights took (palette_emissive: set aside before the shade table's darker colours were looked at by anyone but night_lamps): a colour whose darker one is
 * one of them (a skid mark or a shadow came out lamp-red, police-red or police-blue over such a texel) takes the nearest still enabled. An emissive entry's own row is left as it is. */
static void shade_off_emissive(const RacePalette *p, uint8_t *shade)
{
    if (shade == NULL) return;
    const uint8_t *const lit = palette_emissive();
    uint8_t to_fix[RACE_PALETTE_COLOURS];
    int any = 0;
    for (int i = 0; i < RACE_PALETTE_COLOURS; i++) any |= to_fix[i] = lit[shade[i]] && !lit[i];
    if (!any) return;
    for (int i = 0; i < RACE_PALETTE_COLOURS; i++) {
        if (!to_fix[i]) continue;
        const uint8_t to = shade[i];
        const uint32_t rgb = (uint32_t)p->screen_rgbx[4 * to] | (uint32_t)p->screen_rgbx[4 * to + 1] << 8 | (uint32_t)p->screen_rgbx[4 * to + 2] << 16;
        const PaletteMatch m = { p->inverse, p->screen_rgbx, p->enabled };
        shade[i] = (uint8_t)palette_match_rgb(&m, rgb);
    }
}

static void night_lamps(RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS], const Chunk *fam, const Chunk *terrain,
                        const uint8_t *track, const uint8_t *dash_bank, uint8_t *shade)
{
    const TunnelLampTexture *lamps = NULL;
    const int street = drive_light_street_lamp_entries();
    if (drive_light_night_lamps(&lamps) <= 0 && street <= 0) return;
    uint8_t rgb[RACE_PALETTE_COLOURS * 3], entry[NIGHT_LAMP_MAX], used[RACE_PALETTE_COLOURS];
    for (int e = 0; e < RACE_PALETTE_COLOURS; e++) memcpy(rgb + 3 * e, p->screen_rgbx + 4 * e, 3);
    used_entries(p, race, cars, fam, terrain, track, dash_bank, used);
    const uint8_t *const lit = palette_emissive();   /* the cars' lamp entries are set aside already: not the tunnel lamps' too (the traffic's tail lights came out as a tunnel lamp's colour) */
    for (int e = 0; e < RACE_PALETTE_COLOURS; e++)
        if (lit[e]) used[e] = 1;
    /* by day only the street lamps' own entries (street_lamp.h's lit-by-day boards); the tunnel lamps' pool is the night's */
    const int want = (drive_light_night() || drive_light_night_lamps(NULL) > 0 ? NIGHT_LAMP_ENTRIES : 0) + street;
    const int found = lamp_pick_entries(used, p->enabled, rgb, LAMP_SCAN_FIRST, LAMP_SCAN_LAST, want, entry);
    port_log("night_lamps: %d of %d palette entries set aside for the tunnel lamps and the street lamps\n", found, want);
    if (found <= 0) return;
    uint8_t hidden[RACE_PALETTE_COLOURS], exempt[RACE_PALETTE_COLOURS];
    memcpy(hidden, palette_world_hidden(), sizeof hidden);
    memcpy(exempt, palette_emissive(), sizeof exempt);
    for (int i = 0; i < found; i++) p->enabled[entry[i]] = 0, hidden[entry[i]] = 1, exempt[entry[i]] = 1;
    palette_world_hide(hidden);
    palette_usable_set(p->enabled);
    palette_emissive_set(exempt);
    if (p->inverse != NULL) race_palette_inverse(p);
    uint8_t aside[RACE_PALETTE_COLOURS] = { 0 };
    for (int i = 0; i < found; i++) aside[entry[i]] = 1;
    shade_off_set_aside(p, shade, aside);
    drive_light_lamp_pool(entry, found);
}

typedef struct {
    const DrivePaletteLate *late;
    RacePalette *p;
} AfterBanks;

/* 00447098's last call, 00456948 (the smoke's colours), when --drive has smoke. */
static void after_banks(void *ctx)
{
    const AfterBanks *a = ctx;
    if (a->late != NULL && a->late->after_banks != NULL) a->late->after_banks(a->late->ctx, a->p);
}

static RacePalette race_palette_now;   /* the race's palette as the build leaves it */
static uint8_t cars_table[RACE_PALETTE_COLOURS];   /* port: its remap table as the cars were mapped (the world's banks write over it), for a car painted anew */
static int cars_mapped;

int drive_palette_remap_car(const RaceState *race, int slot, CarLoad *car)
{
    if (!cars_mapped) return 0;   /* no race palette was built: the cars keep their own colours, as they started */
    RacePalette *const p = &race_palette_now;
    const RaceCarArt art = car_art_of(car);
    const size_t size = art.bank != NULL ? car->bank[0].size : 0;
    uint8_t *const before = size > 0 ? malloc(size) : NULL;
    if (before != NULL) memcpy(before, art.bank, size);
    memcpy(p->table, cars_table, sizeof p->table);
    race_palette_remap_car(p, slot, &art, police_of(race));
    const int off = before != NULL ? race_palette_bank_off(p, art.bank, before, art.palette) : 0;
    free(before);
    return off;
}

void drive_palette_write(int entry, const uint8_t rgb[3])
{
    const uint8_t six[3] = { (uint8_t)(rgb[0] >> 2), (uint8_t)(rgb[1] >> 2), (uint8_t)(rgb[2] >> 2) };   /* the palette's writes are the VGA's 6 bits; the callers' colours are 8 */
    race_palette_write(&race_palette_now, entry, 1, six);
}

/* The palette's base: the cars' banks, the dash's and the HUD's entries, and which entries are enabled. */
static void palette_base(RacePalette *p, const RaceState *race, CarLoad *const cars[RACE_CARS], uint8_t *carpal, DriveHud *hud)
{
    /* own[i]: slot i's '!xxx' (car +0x526), as its loader set it. */
    const uint8_t *own[RACE_CARS] = { 0 };
    for (int i = 0; i < RACE_CARS; i++) own[i] = cars[i] != NULL ? cars[i]->own : NULL;
    race_palette_cars(p, race, own, carpal);
    if (hud != NULL && hud->cockpit_ready && hud->cockpit.palette != NULL)
        cockpit_queue_palette(p, hud->cockpit.palette);  /* 0041f988: the dashboard's 0..0x2f, after 004572e0 */
    if (hud != NULL) drive_hud_setup(hud, p);  /* 00450838 after 0041f988, as 00455a5c */
    race_palette_apply(p);
    if (hud != NULL && hud->cockpit_ready)  /* 0041f818 whole: the dash bank onto the palette, 004f9744, ... */
        cockpit_colours(p, race, &hud->cockpit, &hud->cockpit_world, &hud->hud, &hud->colours);
    else
        race_palette_enable(p, race);
}

/* The palette's last steps: the shade table matched again, the smoke's blend, and the screen colours out as rgb. */
static void palette_finish(RacePalette *p, DriveHud *hud, const DrivePaletteLate *late, int fitted, const uint8_t *before_fit, uint8_t rgb[768])
{
    if (hud != NULL && hud->ready && fitted) {   /* the shade table is copied from the cockpit colours in drive_hud_start, after the fit: its targets the fit gave the cars take the nearest usable entry to their old colour */
        const int moved = shade_refit(hud->shade, before_fit, palette_world_hidden(), p->enabled);
        port_log_detail("car_colours: %d shade rows pointed at entries given to the cars, matched again\n", moved);
    }
    if (hud != NULL && hud->ready) shade_off_emissive(p, hud->shade);
    /* port: the smoke's blend table (00456948) was matched to the entries the lamps have since set aside and recoloured: a skid's spray over the road came out
     * lamp-amber. Matched again on the palette as it now stands. */
    if (late != NULL && late->after_banks != NULL) late->after_banks(late->ctx, p);
    for (int i = 0; i < 256; i++) {
        rgb[3 * i] = p->screen_rgbx[4 * i];
        rgb[3 * i + 1] = p->screen_rgbx[4 * i + 1];
        rgb[3 * i + 2] = p->screen_rgbx[4 * i + 2];
    }
}

/* port: the lamps come after drive_hud_start and may take an entry the HUD draws with (the map's frame came out red): those colours move to the nearest left.
 * The strip's black stays: the lamps never take its entry (used_entries). */
static void keep_hud_colours(DriveHud *hud, const RacePalette *p, const uint8_t *at_hud)
{
    uint32_t *const colour[] = { &hud->needle_colour, &hud->road_colour, &hud->frame_colour, &hud->mirror.enclosed_colour, &hud->mirror.property8_colour };
    for (size_t i = 0; i < sizeof colour / sizeof colour[0]; i++) *colour[i] = hud_colour_keep(p, at_hud, *colour[i]);
    for (int i = 0; i < HUD_MAP_COLOURS; i++) hud->car_colours[i] = (uint8_t)hud_colour_keep(p, at_hud, hud->car_colours[i]);
    hud_bank_keep(p, at_hud, hud->bank);   /* the dials, the digits: a dither shade on a taken entry speckled the rev counter (the night's tunnel lamps) */
    if (hud->units_bank != NULL) hud_bank_keep(p, at_hud, hud->units_bank);
}

/* port (night): 0044bddc fills the mirror's sky with the HUD's grey where the stretch behind is covered, which at night looks like day; Restomod takes a quarter of it */
static void darken_mirror_fill(DriveHud *hud, const uint8_t rgb[768])
{
    if (!drive_light_night() || port_settings_profile() != PROFILE_RESTOMOD) return;
    const uint8_t *grey = rgb + 3 * (hud->mirror.enclosed_colour & 0xff);
    hud->mirror.enclosed_colour = (uint32_t)palette_nearest(rgb, palette_usable(), grey[0] / 4, grey[1] / 4, grey[2] / 4);
}

int drive_palette_build(const RaceState *race, const Chunk *fam, CarLoad *const cars[RACE_CARS], uint8_t *carpal,
                        DriveHud *hud, const DrivePaletteLate *late, const RacePaletteTint *tint, uint8_t rgb[768])
{
    RacePalette *const built = &race_palette_now;
    cars_mapped = 0;
#define p (*built)
    Chunk terrain, first;
    if (chunk_child(fam, FAM_CHILD_TERRAIN, &terrain) != CHUNK_OK || terrain.kind != CHUNK_KIND_HEADER ||
        chunk_child(&terrain, 0, &first) != CHUNK_OK)
        return 0;
    const uint8_t *track = palette6(bank_of(&first), TRACK_PAL);
    if (track == NULL) return 0;
    track_palette_repair((uint8_t *)(uintptr_t)track);  /* port: CL1's rally FAM has a stray green at colour 2 */
    memset(&p, 0, sizeof p);
    /* 004c79b4 starts as the identity in the exe: the entries a car bank's
     * remap leaves alone (0xff, which the transparent mappers skip, and
     * 0xfa..0xfd outside the police slot) map to themselves. */
    for (int i = 0; i < RACE_PALETTE_COLOURS; i++) p.table[i] = (uint8_t)i;
    p.tint = tint != NULL ? *tint : (RacePaletteTint){ 0x10000, 0x100, 0, 0x100, 0x100 };
    p.tint_ready = 1;
    static uint8_t track_tinted[PALETTE_BYTES];   /* static: the queue reads it at the apply, and the steps below keep reading it */
    track = tinted(&p, track, track_tinted);      /* 0044c36c: before it queues the track's colours */
    race_palette_queue(&p, TRACK_FIRST, TRACK_COUNT, track);
    palette_base(&p, race, cars, carpal, hud);
    const int fitted = port_car_colours();
    uint8_t before_fit[sizeof p.screen_rgbx];
    palette_world_hide(NULL);
    if (fitted) fit_after_world(&p, race, cars, carpal, fam, &terrain, track, hud != NULL && hud->cockpit_ready ? hud->cockpit.bank : NULL,
                                  before_fit);
    remap_cars(&p, race, cars);
    memcpy(cars_table, p.table, sizeof cars_table);
    cars_mapped = 1;
    if (!fitted) map_world(&p, fam, &terrain, track, NULL);
    track_lamp_marks_refresh();   /* port (the lamps' marks): the world's texels are the race palette's now; the colours under the yellow are read again */
    uint8_t enabled[RACE_PALETTE_COLOURS];
    memcpy(enabled, p.enabled, sizeof enabled);
    if (fitted) hide_fitted(&p);   /* the smoke's, the dash's and the mask's colours are the world's: not the slots the cars were given */
    if (late != NULL) late->run(late->ctx, &p);
    if (hud != NULL) drive_hud_start(hud, &p), hud->rgb = rgb;
    strip_black = hud != NULL && hud->ready ? (int)(hud->strip_colour & 0xff) : -1;
    uint8_t at_hud[sizeof p.screen_rgbx];   /* port: the colours the HUD picked its entries by */
    memcpy(at_hud, p.screen_rgbx, sizeof at_hud);
    AfterBanks after = { late, &p };
    race_palette_map_banks(&p, after_banks, &after);  /* 00447098: the mask's and the smoke's banks */
    if (fitted) memcpy(p.enabled, enabled, sizeof enabled), p.inverse != NULL ? (void)race_palette_inverse(&p) : (void)0;
    emissive_lamps(&p, race, cars, fam, &terrain, track, hud != NULL && hud->cockpit_ready ? hud->cockpit.bank : NULL);
    night_lamps(&p, race, cars, fam, &terrain, track, hud != NULL && hud->cockpit_ready ? hud->cockpit.bank : NULL, hud != NULL && hud->ready ? hud->shade : NULL);
    if (hud != NULL && hud->ready) keep_hud_colours(hud, &p, at_hud);
    palette_finish(&p, hud, late, fitted, before_fit, rgb);
    if (hud != NULL && hud->ready) darken_mirror_fill(hud, rgb);
    return 1;
}
#undef p
