/* Control Central (00432ff4): the screen drawn again (00433cd5..00434b54) and an item's change (00434b69..). */
#include "game/frontend/central_banner.h"
#include "game/frontend/central_invite.h"
#include "game/frontend/central_run.h"
#include "game/race/car_registry.h"
#include "game/race/lobby_rules.h"

#include "game/frontend/card_marks.h"
#include "game/frontend/card_overlay.h"
#include "game/frontend/lunar_card.h"
#include "game/frontend/variant_rule.h"
#include "game/race/lunar_springs.h"
#include "game/frontend/track_pick.h"
#include "game/sys/port_extras.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/frontend/unlock_level.h"
#include "game/sys/track_registry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the frame's name tables (00432050.., copied to esp+400.. and read past their ends as the stack has them):
 * the tracks, their "m" and "r" art */
static const char *const TRACK_NAMES[10 + 9 + 9] = {
    "city", "coast", "alpine", "springs", "avalley", "bsienna", "vridge", "tpolis", "lvegas", "moon",
    "citym", "coastm", "alpinem", "springsm", "avalleym", "bsiennam", "vridgem", "tpolism", "lvegasm",
    "cityr", "coastr", "alpiner", "springsr", "avalleyr", "bsiennar", "vridger", "tpolisr", "lvegasr" };
static const char *const CAR_NAMES[12] = {
    "rx71", "nsx1", "sup1", "9111", "vet1", "vip1", "5121", "dia1", "war1", "war1", "war1", "war1" };
static const char *const OPPONENT_NAMES[12] = {
    "rx72", "nsx2", "sup2", "9112", "vet2", "vip2", "5122", "dia2", "slew", "watch2", "tourny", "war2" };
static const char *const RACE_NAMES[5] = { "watch1", "headhead", "single", "tourny", "nomercy" };
/* the players' colours (00432030) and boxes on the panel (004baf24, 004baf34) */
static const int32_t PLAYER_COLOUR[8] = { 0x09, 0x69, 0x7c, 0x20, 0xfe, 0xe0, 0xbe, 0x9f };
static const int16_t BOX_X[4] = { 0, 161, 321, 482 };
static const int32_t BOX_W[4] = { 158, 157, 158, 157 };

static const uint8_t *shape(CentralRun *r, int slot, const char *tag)
{
    return r->ops->shape(r->ops->ctx, r->st->art[slot], tag);
}

static void blit(CentralRun *r, const char *tag) { r->ops->blit(r->ops->ctx, shape(r, ART_CENTRAL, tag)); }
static void masked(CentralRun *r, const char *tag) { r->ops->blit_masked(r->ops->ctx, shape(r, ART_CENTRAL, tag)); }

/* the players' names in their boxes; style 1 the one picked (when chosen) */
static void player_boxes(CentralRun *r, int pick)
{
    ControlCentralState *st = r->st;
    const ControlCentralOps *o = r->ops;
    for (int16_t i = 0; i < st->players && i < 8; i++) {   /* port guard: eight boxes and colours */
        char name[0x20];
        snprintf(name, sizeof name, "%.31s", st->names + 9 * i);
        if (o->text_width(o->ctx, name) > 0x9b)
            for (char *c = name; *c != 0; c++)
                if (*c >= 'A' && *c <= 'Z') *c = (char)(*c + 0x20);
        const int16_t w = (int16_t)o->text_width(o->ctx, name);
        const int16_t x0 = (int16_t)((i % 4) * 0xa0), y = (int16_t)((i / 4) * 0x1d);
        const int style = pick && *st->net_self == 0 && i == *st->net_player && *st->race_type != 1;
        o->text_select(o->ctx, style);
        o->text_shadowed(o->ctx, name, x0 + 0x50 - w / 2, y + 1);
        const int k = i % 4;
        o->frame_rect(o->ctx, BOX_X[k], y, BOX_X[k] + BOX_W[k], y + 0x1a, PLAYER_COLOUR[i]);
        o->frame_rect(o->ctx, BOX_X[k] + 1, y + 1, BOX_X[k] + BOX_W[k] - 1, y + 0x19, PLAYER_COLOUR[i]);
        o->music(o->ctx);
    }
}

static void panel(CentralRun *r)
{
    ControlCentralState *st = r->st;
    const ControlCentralOps *o = r->ops;
    if (r->players_was != st->players || *st->net_player != *st->net_player_was) {
        r->players_was = st->players;
        r->panel++;
        *st->net_player_was = *st->net_player;
    }
    if ((int16_t)r->panel != 0) {
        o->select(o->ctx, st->art[ART_PANEL]);
        r->panel = 0;
        o->blit(o->ctx, shape(r, ART_ANI, "R$T9"));
        player_boxes(r, 1);
    }
    o->select(o->ctx, *st->screen);
    o->blit_word(o->ctx, o->picture_shape(o->ctx, st->art[ART_PANEL]));
}

static void reload(CentralRun *r, int slot, const char *path)
{
    const ControlCentralOps *o = r->ops;
    if (r->st->art[slot] != 0) o->free(o->ctx, r->st->art[slot]);
    r->st->art[slot] = o->load_bank(o->ctx, path, 0);
}

/* port (dep64): Restomod's mirror card, its white word wiped with the normal picture's texels (card_word_wiped), made at each draw
 * (Control Central draws again only on a change) and freed after it: nothing is kept that a change of mods or settings could leave
 * stale. The normal picture's bank is loaded for it and freed at once. The caller frees the copy; NULL: the picture as it is. */
static uint8_t *mirror_wiped(CentralRun *r, const uint8_t *mirror)
{
    const int track = *r->st->track;
    char path[0x50];
    snprintf(path, sizeof path, "%scontrol/%s.qfs", r->st->paths, track >= 0 && track < 10 ? TRACK_NAMES[track] : "");
    const int32_t bank = r->ops->load_bank(r->ops->ctx, path, 0);
    uint8_t *const wiped = card_word_wiped(mirror, bank != 0 ? r->ops->shape(r->ops->ctx, bank, "0000") : NULL);
    if (bank != 0) r->ops->free(r->ops->ctx, bank);
    return wiped;
}

enum { WARRIOR_MODEL = 11 };

enum { MIRROR_ART = 10, RALLY_ART = 19 };   /* the mirror's and the rally's first entries in TRACK_NAMES (Lunar Springs reads the rally's) */

/* port (dep59, Lunar Springs' entry): the moon's card with "SPRINGS" after its "LUNAR" (lunar_card.h), from Rusty's rally card in the
 * game's language; made at each draw and freed after it, as mirror_wiped's. The caller frees the copy; NULL: the card as it is. */
static uint8_t *moon_named(CentralRun *r, const uint8_t *moon)
{
    const int at = RALLY_ART + *r->st->track;
    char path[0x50];
    snprintf(path, sizeof path, "%scontrol/%s.qfs", r->st->paths, at < 28 ? TRACK_NAMES[at] : "");
    const int32_t bank = r->ops->load_bank(r->ops->ctx, path, 0);
    uint8_t *const named = bank != 0 ? lunar_card_named(moon, r->ops->shape(r->ops->ctx, bank, "0000"), r->pal + 0x10) : NULL;
    if (bank != 0) r->ops->free(r->ops->ctx, bank);
    return named;
}

/* the card's top corners, the yellow 7 px in from the picture's edges on all three sides (the picture is 341..548 x 255..; the
 * small text's first column falls a pixel right of x, its last 5 px left of the given right end, its top 7 px under y) */
/* port (2026-12-06): Customize Spirited Drive's Card badges switch: the track card's words, the car card's badges and, with them, the whole redesign of the cards (off: the cards as Stock has them) */
static int badges_on(const CentralRun *r)
{
    return r->ops->card_badges == NULL || r->ops->card_badges(r->ops->ctx) != 0;
}

/* port (2026-12-06): Restomod's player and track cards have the badges' gradient strip painted into the picture just drawn, in this same
 * call, before anything flips: a card never shows without it, a frame early or late. Returns the row the strip ends on, where the badges stand. */
static int overlay(CentralRun *r, int x, int y, int w, int h, int kind, int id)
{
    if (r->st->restomod != NULL && *r->st->restomod != 0 && badges_on(r) && r->ops->card_overlay != NULL) {
        const int floor_row = r->ops->card_overlay(r->ops->ctx, x, y, w, h, kind, id);
        if (floor_row >= 0) return floor_row;
    }
    return card_overlay_floor(y, h, card_overlay_below(kind == CARD_OF_CAR), CARD_CAP_H);
}

static int restomod_card(const CentralRun *r) { return r->st->restomod != NULL && *r->st->restomod != 0; }

/* the track card's words, on the gradient: the 208 x 127 card at 341, 255 */
static void track_marks(CentralRun *r, int has_card)
{
    enum { X = 341, Y = 255, W = 208, H = 127, MARKS_LEFT = X + CARD_MARK_GAP, MARKS_RIGHT = X + W - 1 - CARD_MARK_GAP };   /* the margins equal: the last column is 3 in */
    const int track = *r->st->track;
    if (!has_card) return;
    const int floor_row = overlay(r, X, Y, W, H, CARD_OF_TRACK, track);
    if (r->ops->card_marks != NULL && badges_on(r)) r->ops->card_marks(r->ops->ctx, MARKS_LEFT, MARKS_RIGHT, floor_row);   /* port (dep56): what the track screen set */
}

/* port (dep59 step 5, T7c): an added track's card in the track's slot, made again when the track changed (load_track_card: its card.png
 * or a flat card, its name over it, in the screen's palette); a track without a card draws none, as an added car does */
static void added_track_art(CentralRun *r)
{
    ControlCentralState *st = r->st;
    const ControlCentralOps *o = r->ops;
    if (st->was[WAS_TRACK] != *st->track) {
        if (st->art[ART_TRACK] != 0) o->free(o->ctx, st->art[ART_TRACK]);
        st->art[ART_TRACK] = o->load_track_card != NULL ? o->load_track_card(o->ctx, *st->track, r->palette) : 0;
        st->was[WAS_TRACK] = *st->track;
    }
    if (st->art[ART_TRACK] != 0) o->blit(o->ctx, shape(r, ART_TRACK, "0000"));
    track_marks(r, st->art[ART_TRACK] != 0);
}

void central_track_art(CentralRun *r)
{
    ControlCentralState *st = r->st;
    char path[0x50];
    if (track_registry_is_added(*st->track)) {
        added_track_art(r);
        return;
    }
    const int plain = r->ops->card_plain != NULL && r->ops->card_plain(r->ops->ctx);   /* port (dep64): Restomod's card */
    /* port: the moon's picture follows the Lunar pick (dep59 Lunar L2, track_pick.h), so the rally's word carries it too (bit 8): Lunar
     * and Rusty's rally are the same track and variants */
    const SessionRules *const host = st->lost != 0 ? lobby_rules_get() : NULL;   /* port (online): a link game's guest: the host's moon */
    const int lunar_now = host != NULL ? host->lunar_springs != 0 : track_pick_lunar() != 0;
    const int r_now = (*st->variant_r != 0) | lunar_now << 8 | plain << 9;   /* port (dep64): and the card's kind, Restomod's or the exe's */
    /* the records and the picture follow the rally when both variants are on (variant_rule.h); Restomod's card is the track's
     * own picture, or the exe's mirror art when the mirror is on, whatever the rest (dep64) */
    const int base = plain ? (*st->variant_m != 0 ? MIRROR_ART : 0) : central_track_art_base(*st->variant_m, *st->variant_r, *st->variant_m != 0 && *st->variant_r != 0);
    const int at = base + *st->track;
    /* port: Lunar Springs (lunar_springs.h) shows the moon's picture for the rally on Rusty Springs, from the German
     * art directory whatever the language */
    char moon[64];
    const int lunar = lunar_springs_picture(plain && *st->variant_m == 0 && *st->variant_r != 0 ? RALLY_ART + *st->track : at, lunar_now, moon, sizeof moon);
    if (st->was[WAS_TRACK] != *st->track || (int16_t)st->was[WAS_M] != *st->variant_m ||
        (int16_t)st->was[WAS_R] != r_now) {
        if (st->art[ART_TRACK] != 0) r->ops->free(r->ops->ctx, st->art[ART_TRACK]);
        /* "r"'s past the tenth track is the colours' first, 9, read as a name: the original faults there */
        snprintf(path, sizeof path, "%scontrol/%s", st->paths, at < 28 ? TRACK_NAMES[at] : "");
        strncat(path, ".qfs", sizeof path - strlen(path) - 1);
        st->art[ART_TRACK] = r->ops->load_bank(r->ops->ctx, lunar ? moon : path, 0);
        st->was[WAS_TRACK] = *st->track;
        st->was[WAS_R] = (int16_t)r_now;
        st->was[WAS_M] = (int16_t)*st->variant_m;
    }
    const uint8_t *picture = shape(r, ART_TRACK, "0000");
    uint8_t *named = lunar ? moon_named(r, picture) : NULL;   /* port (dep59): Lunar Springs, not Lunar */
    if (named != NULL) picture = named;
    uint8_t *wiped = plain && *st->variant_m != 0 ? mirror_wiped(r, picture) : NULL;   /* port (dep64): MIRROR is written over it */
    r->ops->blit(r->ops->ctx, wiped != NULL ? wiped : picture);
    free(wiped);
    free(named);
    const int cup = central_cups_on(st) && st->cups->ops->cup(st->cups);   /* port: a tournament of ours has its own races run */
    if (cup ? st->cups->ops->ran(st->cups, *st->track) : *st->race_type == 3 && st->races[*st->track] != 0) masked(r, "flad");
    track_marks(r, 1);
}

/* port (dep59): a car the exe's card names reach (0..11); past them, only a registered added car has a card (its own pictures), and a
 * number neither is drawn none, never a name read past the table */
static int named(int16_t car) { return car >= 0 && car < (int16_t)(sizeof CAR_NAMES / sizeof CAR_NAMES[0]); }

/* port (dep59 step 3): an added car's card (`rival` 0) or rival card (1) in slot `slot`, made again when the car changed
 * (load_added_card: its card.png / rival.png in the screen's palette); drawn when there is one */
static void added_art(CentralRun *r, int slot, int which, int16_t car, int rival)
{
    ControlCentralState *st = r->st;
    const ControlCentralOps *o = r->ops;
    if (st->was[which] != car) {
        if (st->art[slot] != 0) o->free(o->ctx, st->art[slot]);
        st->art[slot] = o->load_added_card != NULL ? o->load_added_card(o->ctx, car, rival, r->palette) : 0;
        st->was[which] = car;
    }
    if (st->art[slot] != 0) o->blit(o->ctx, shape(r, slot, "0000"));
}

/* port: in Restomod the Warrior's cards (the CD's carry no name) are made with its name over them (load_added_card, car 11) */
static int warrior_named(const CentralRun *r, int16_t car)
{
    return car == WARRIOR_MODEL && r->st->restomod != NULL && *r->st->restomod != 0 && r->ops->load_added_card != NULL;
}

static void car_card(CentralRun *r)
{
    ControlCentralState *st = r->st;
    char path[0x50];
    if (car_registry_is_added(*st->player_car) || warrior_named(r, *st->player_car)) {
        added_art(r, ART_CAR, WAS_CAR, *st->player_car, 0);
        return;
    }
    if (!named(*st->player_car)) {
        st->was[WAS_CAR] = *st->player_car;
        return;
    }
    if (st->was[WAS_CAR] != *st->player_car) {
        snprintf(path, sizeof path, "%scontrol/%s.qfs", st->paths, CAR_NAMES[*st->player_car]);
        reload(r, ART_CAR, path);
        st->was[WAS_CAR] = *st->player_car;
    }
    r->ops->blit(r->ops->ctx, shape(r, ART_CAR, "0000"));
}

/* port (2026-12-05): Restomod's player card's badges, inside its top left corner (the card is 309x166 at 21,114), the way the track card's are */
void central_car_art(CentralRun *r)
{
    enum { X = 21, Y = 114, W = 309, H = 166, MARKS_LEFT = X + CARD_MARK_GAP, MARKS_RIGHT = X + W - 1 - CARD_MARK_GAP };
    car_card(r);
    if (!restomod_card(r) || !(named(*r->st->player_car) || car_registry_is_added(*r->st->player_car) || warrior_named(r, *r->st->player_car))) return;
    const int floor_row = overlay(r, X, Y, W, H, CARD_OF_CAR, *r->st->player_car);
    if (r->ops->car_marks != NULL && badges_on(r)) r->ops->car_marks(r->ops->ctx, *r->st->player_car, MARKS_LEFT, MARKS_RIGHT, floor_row);
}

enum { OPP_X = 341, OPP_Y = 99, OPP_W = 284, OPP_H = 117 };   /* the rival card's place */

/* the tournament card's head */
static void cup_name(CentralRun *r)
{
    const char *const name = r->st->cups->ops->name(r->st->cups);
    r->ops->text_select(r->ops->ctx, 1);
    r->ops->text_shadowed(r->ops->ctx, name, OPP_X + OPP_W / 2 - r->ops->text_width(r->ops->ctx, name) / 2, OPP_Y + 8);
}

/* port: a tournament's best place and the race it is at, on a strip at the card's foot (tournament_cards_marks) */
static void cup_marks(CentralRun *r)
{
    const int floor_row = overlay(r, OPP_X, OPP_Y, OPP_W, OPP_H, CARD_OF_CUP, r->st->cups->at);
    if (restomod_card(r) && badges_on(r) && r->ops->cup_marks != NULL)
        r->ops->cup_marks(r->ops->ctx, OPP_X + CARD_MARK_GAP, OPP_X + OPP_W - 1 - CARD_MARK_GAP, floor_row);
}

/* port: one of our tournaments' own picture in the card's place; 0 for a class of the original's or with no picture, the CD's card then */
static int cup_picture(CentralRun *r)
{
    enum { WAS_CUP = 100 };   /* past every car's number: the CD's card is loaded again after it */
    ControlCentralState *st = r->st;
    if (!central_cups_on(st) || r->ops->load_cup_card == NULL || !st->cups->ops->cup(st->cups)) return 0;
    const int16_t shown = (int16_t)(WAS_CUP + st->cups->at);
    if (st->was[WAS_OPPONENT] != shown) {
        const int32_t bank = r->ops->load_cup_card(r->ops->ctx, st->cups->ops->id(st->cups), st->cups->ops->name(st->cups), r->palette);
        if (bank == 0) return 0;
        if (st->art[ART_OPPONENT] != 0) r->ops->free(r->ops->ctx, st->art[ART_OPPONENT]);
        st->art[ART_OPPONENT] = bank;
        st->was[WAS_OPPONENT] = shown;
    }
    r->ops->blit(r->ops->ctx, shape(r, ART_OPPONENT, "0000"));
    cup_marks(r);
    return 1;
}

/* the opponent's card (the rival card: 284 x 117 at 341, 99) */

void central_opponent_art(CentralRun *r)
{
    ControlCentralState *st = r->st;
    char path[0x50];
    if (cup_picture(r)) return;
    if (st->lost != 0 && *st->net_self == 0) *st->opponent = st->other_car[*st->net_player];
    if (st->lost != 0 && *st->race_type == 1) *st->opponent = st->other_car[1 - st->net_side];
    if (st->lost == 0 && *st->race_type == 1 && car_registry_is_added(*st->opponent)) {   /* port (dep59): an added head to head rival */
        added_art(r, ART_OPPONENT, WAS_OPPONENT, *st->opponent, 1);
        return;
    }
    if (st->lost == 0 && (*st->race_type == 1 || *st->race_type == 2) && warrior_named(r, *st->opponent)) {   /* port: the Warrior's rival card, named, in Head to Head and Single Race */
        added_art(r, ART_OPPONENT, WAS_OPPONENT, *st->opponent, 1);
        return;
    }
    if (!named(*st->opponent)) {   /* port (dep59): a number no card is for */
        st->was[WAS_OPPONENT] = *st->opponent;
        return;
    }
    if (*st->opponent < 0 || *st->opponent > 11) *st->opponent = 0;   /* port guard: a host's car past the table */
    if (st->was[WAS_OPPONENT] != *st->opponent) {
        if (st->art[ART_OPPONENT] != 0) r->ops->free(r->ops->ctx, st->art[ART_OPPONENT]);
        snprintf(path, sizeof path, "%scontrol/%s", st->paths, OPPONENT_NAMES[*st->opponent]);
        if (*st->race_type == 3 && (*st->net_self != 0 || st->lost == 0))
            snprintf(path, sizeof path, *st->player_car < 3 ? "%scontrol/tourny3" : *st->player_car < 6 ? "%scontrol/tourny2"
                                                                                                        : "%scontrol/tourny1",
                    st->paths);
        else if (*st->race_type == 2 && st->lost != 0 && *st->net_self != 0)
            snprintf(path, sizeof path, "%scontrol/%s", st->paths, OPPONENT_NAMES[*st->net_car]);
        strncat(path, ".qfs", sizeof path - strlen(path) - 1);
        st->art[ART_OPPONENT] = r->ops->load_bank(r->ops->ctx, path, 0);
        st->was[WAS_OPPONENT] = *st->opponent;
    }
    r->ops->blit(r->ops->ctx, shape(r, ART_OPPONENT, "0000"));
    if (central_cups_on(st) && st->cups->ops->cup(st->cups)) {   /* port: a tournament with no picture of its own is named at the card's head */
        cup_name(r);
        cup_marks(r);
    }
}

/* port (BYTES-1291): 0 the CD's card; 1 '96 Tournament, 2 '26 Series, while the '26 Series is shown */
static int race_series(const ControlCentralState *st)
{
    if (!central_cups_on(st) || st->cups->kind == TOURNAMENT_CARDS_ALL) return 0;
    return st->cups->kind == TOURNAMENT_CARDS_CUPS ? 2 : 1;
}

void central_race_art(CentralRun *r)
{
    ControlCentralState *st = r->st;
    char path[0x50];
    const int series = race_series(st);
    const int16_t shown = (int16_t)(*st->race_type + 16 * series);
    if (st->was[WAS_RACE] != shown) {
        if (st->art[ART_RACE] != 0) r->ops->free(r->ops->ctx, st->art[ART_RACE]);
        const char *name = *st->race_type == 1 && *st->nomercy != 0 ? RACE_NAMES[4] : RACE_NAMES[*st->race_type];
        snprintf(path, sizeof path, "%scontrol/%s.qfs", st->paths, name);
        st->art[ART_RACE] = r->ops->load_bank(r->ops->ctx, path, 0);
        if (series != 0 && r->ops->load_race_card != NULL) {
            const int32_t made = r->ops->load_race_card(r->ops->ctx, shape(r, ART_RACE, "0000"), series == 2, r->palette);
            if (made != 0) {
                r->ops->free(r->ops->ctx, st->art[ART_RACE]);
                st->art[ART_RACE] = made;
            }
        }
        st->was[WAS_RACE] = shown;
    }
    r->ops->blit(r->ops->ctx, shape(r, ART_RACE, "0000"));
}

/* 00434577..004347fb: the item's light and arrow */
static void highlight(CentralRun *r)
{
    static const char *const LIGHT[4] = { "Trb3", "Tlb1", "Brb4", "Blb2" };
    static const char *const ARROW[4][2] = { { "Aro5", "Aro6" }, { "Aro1", "Aro2" }, { "Aro7", "Aro8" },
                                             { "Aro3", "Aro4" } };
    ControlCentralState *st = r->st;
    const uint16_t item = (uint16_t)r->item;
    if (item <= 3) {
        masked(r, LIGHT[item]);
        if ((int16_t)r->sub == 1) masked(r, ARROW[item][0]);
        else if ((int16_t)r->sub == 2) masked(r, ARROW[item][1]);
    } else if (item == CC_RACE) {
        blit(r, "Ra1l");
    } else if (item == CC_OPTIONS) {
        blit(r, "optl");
    } else if (item == CC_CHAT) {
        blit(r, "chal");
    } else if (item == CC_CANCEL) {
        blit(r, "canl");
    } else if (item == CC_PLAYERS) {
        if (*st->net_self != 0) blit(r, "Coml");
        else if (st->lost == 1) masked(r, "Netl");
        else masked(r, "Modl");
    }
}

/* 00434886..00434b17: a link game's first frames, the panel's art r&t1..7 */
static void intro(CentralRun *r)
{
    ControlCentralState *st = r->st;
    const ControlCentralOps *o = r->ops;
    o->sound(o->ctx, 0x49);
    for (int16_t f = 1; f <= 8; f++) {
        o->wait(o->ctx, 0);
        o->select(o->ctx, *st->screen);
        o->blit(o->ctx, shape(r, ART_ANI, "R$T9"));
        player_boxes(r, 0);
        if (f != 8) {
            char tag[0x10];
            snprintf(tag, sizeof tag, "r&t%d", f);
            o->blit_masked(o->ctx, shape(r, ART_ANI, tag));
        }
        o->deadline_set(o->ctx, 0xf);
        o->select_default(o->ctx);
        o->blit_word(o->ctx, o->picture_shape(o->ctx, *st->screen));
        o->flip(o->ctx);
        o->net_service(o->ctx);
        central_intro_key(r);   /* port: a key tapped in the animation is the first turn's (central_run.h) */
        while (o->deadline_passed(o->ctx) == 0) {
            o->wait(o->ctx, 0);
            if (*st->pointer_active != 0) o->pointer_buttons(o->ctx);
            central_intro_key(r);
        }
    }
}

/* port (test harness): the player's car and the opponent in the log once a frame shows them, on the screen's first frame and whenever either
 * changes: "mark:car=<n>" and "mark:opponent=<n>" (tools/menu_walk.sh waits for one after each arrow click, so a click is taken before the
 * next one goes). The log only: no frame changes. */
static void log_choices(const ControlCentralState *st, int first)
{
    static int16_t car = -1, opponent = -1;
    if (first || *st->player_car != car) car = *st->player_car, port_log("mark:car=%d\n", car);
    if (st->opponent != NULL && (first || *st->opponent != opponent)) opponent = *st->opponent, port_log("mark:opponent=%d\n", opponent);
}

void central_draw(CentralRun *r)
{
    ControlCentralState *st = r->st;
    const ControlCentralOps *o = r->ops;
    o->select(o->ctx, *st->screen);
    r->redraw = 0;
    blit(r, "bgnd");
    if (st->lost != 0 && (st->view_only != 0 || st->players < 2 || st->e7b == 0)) masked(r, "Ra2m");
    if (st->lost == 0) masked(r, "cham");
    if ((int16_t)o->chat_waiting(o->ctx) != 0 && (int16_t)r->blink != 0) masked(r, "chal");
    if (st->lost != 0 && (*st->race_type == 2 || *st->race_type == 3))
        masked(r, *st->net_self != 0 ? "Comd" : st->lost == 1 ? "Netd" : "Modd");
    o->music(o->ctx);
    if ((int16_t)r->first == 0 && st->lost != 0) panel(r), central_invite_draw(r);
    central_track_art(r);
    central_car_art(r);
    if (st->view_only != 0 && (int16_t)r->first == 0) {
        o->text_select(o->ctx, 2);
        o->text_at(o->ctx, "view only", 0x20, 0x7a);
    }
    central_opponent_art(r);
    central_race_art(r);
    highlight(r);
    central_banner(r);   /* port: after the frame is blanked above, so a banner that goes leaves nothing */
    o->music(o->ctx);
    o->select_default(o->ctx);
    o->blit_word(o->ctx, o->picture_shape(o->ctx, *st->screen));
    o->flip(o->ctx);
    o->pointer_show(o->ctx);
    log_choices(st, (int16_t)r->first != 0);
    if ((int16_t)r->first != 0) {
        const int32_t redraw = r->redraw;
        o->music_feed(o->ctx);
        r->redraw = redraw + 1;
        if (*st->pointer_active != 0) o->pointer_buttons(o->ctx);
        o->fade_in(o->ctx, 0, 0x100, r->palette);
        o->inverse_build(o->ctx);
        o->text_styles(o->ctx);
        r->first = 0;
        if (st->lost != 0) intro(r);
        o->deadline_set(o->ctx, 0x2ee0);
    }
    o->music_feed(o->ctx);
    if (st->lost != 0 && (int16_t)r->redraw == 5) (*st->redraw_asked)--;
    r->changed = 0;
}

/* 00434b69..00434c88: the bottom row lit again for a new item */
void central_changed(CentralRun *r)
{
    ControlCentralState *st = r->st;
    const ControlCentralOps *o = r->ops;
    o->select(o->ctx, *st->screen);
    r->redraw = 1;
    if (r->item != CC_NONE) o->sound(o->ctx, 0x47);
    blit(r, st->lost == 0 || (st->players > 1 && st->e7b != 0) ? "Ra3r" : "Ra2m");
    switch ((uint16_t)r->item) {
    case CC_RACE: blit(r, "Ra1l"); break;
    case CC_OPTIONS: blit(r, "optl"); break;
    case CC_CHAT: blit(r, "chal"); break;
    case CC_CANCEL: blit(r, "canl"); break;
    case CC_PLAYERS: blit(r, *st->net_self != 0 ? "Coml" : st->lost == 1 ? "Netl" : "Modl"); break;
    default: break;
    }
    r->changed = 0;
}
