/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/nfs2_dress.h"
#include "studio/nfs2_dress_private.h"

#include "formats/chunk.h"
#include "formats/fam_build.h"
#include "formats/fam_spec.h"
#include "formats/fsh.h"
#include "formats/hs_banks.h"
#include "formats/nfs2_objects.h"
#include "formats/nfs2_pick.h"
#include "formats/nfs2_place.h"
#include "formats/nfs3_marks.h"
#include "formats/nfs3_objects.h"
#include "formats/nfs3_sky.h"
#include "formats/track_dress.h"
#include "formats/track_frame.h"
#include "formats/track_scenery.h"
#include "formats/tri.h"
#include "studio/nfs3.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int disc_land_height(void *context, double x, double z, double near_y, double *y)
{
    const DiscLand *land = context;
    int quad;
    if (!nfs3_surface_at(land->surface, x + land->start[0], z + land->start[2], near_y + land->start[1], y, &quad)) return 0;
    *y -= land->start[1];
    return 1;
}

static void ground_colour(void *context, unsigned index, int rgb[3])
{
    memcpy(rgb, nfs2_dress_picture_of(context, index)->mean, 3 * sizeof *rgb);
}

static int object_texture(void *context, unsigned index, FamPicture *out)
{
    Nfs2Dress *d = context;
    if (index >= (unsigned)d->number_count) return 0;
    const Picture *p = nfs2_dress_picture_of(d, index);
    if (p->rgba == NULL) return 0;
    *out = (FamPicture){ p->width, p->height, p->rgba };
    return 1;
}

/* how wide and how high a flat shape is, in the scenery's pixels */
static void board_size(const Nfs2Shape *s, int *width_px, int *height_px)
{
    const uint16_t *q = s->polygons[0].vertex;
    double low = s->vertices[q[0]][1], high = low, wide = 0;
    for (int i = 0; i < 4; ++i) {
        const float *a = s->vertices[q[i]];
        if (a[1] < low) low = a[1];
        if (a[1] > high) high = a[1];
        for (int k = i + 1; k < 4; ++k) {
            const double across = hypot(a[0] - s->vertices[q[k]][0], a[2] - s->vertices[q[k]][2]);
            if (across > wide) wide = across;
        }
    }
    *width_px = (int)lround(wide * TRACK_SCENERY_PX_PER_M), *height_px = (int)lround((high - low) * TRACK_SCENERY_PX_PER_M);
}

static int build_kind(Nfs2Dress *d, const Nfs2Kind *kind)
{
    const Nfs2Shape *s = &d->objects.shapes[kind->shape];
    ExchangeError why = {{0}};
    if (!kind->billboard) {
        Model *m = &d->models[d->model_count];
        if (!nfs2_object_pair(s, object_texture, d, &m->pair, &m->len, &why)) return INT16_MIN;
        return -1 - d->model_count++;
    }
    Billboard *b = &d->billboards[d->billboard_count];
    board_size(s, &b->width_px, &b->height_px);
    if (b->width_px <= 0 || b->height_px <= 0 || !object_texture(d, s->polygons[0].texture, &b->picture)) return INT16_MIN;
    const int trunk = nfs2_trunk(s);
    if (trunk >= 0) {   /* a plane holds half the tree, the trunk at the edge its trunk's vertex takes */
        const Nfs2Polygon *p = &s->polygons[0];
        static const int FRONT[4] = { 1, 0, 3, 2 };
        int right = 0;
        for (int i = 0; i < 4; ++i)
            if (p->vertex[i] == trunk) {
                const int corner = p->corners != 0 ? (p->corners >> 2 * i) & 3 : FRONT[i];
                right = corner == 1 || corner == 2;
            }
        b->width_px *= 2;
        if (!nfs2_twin(&b->picture, right, &b->owned)) return INT16_MIN;
    }
    if (!nfs2_shrink(&b->picture, trunk >= 0 ? TREE_SIDE : BILLBOARD_SIDE, &b->owned)) return INT16_MIN;
    return d->billboard_count++;
}

static int hs_scenery(Nfs2Dress *d, const double (*road)[3], int count, ExchangeError *err);

static int item_of(const Nfs2Dress *d, const Tri *t, const Nfs2Chosen *c, int picture, int billboard, TrackSceneryItem *out);

/* a model placed once gets the part of its turn the record drops built into its mesh: without it a long cliff swings up to a metre at its far end and
 * opens a slit beside the next one. The stage's art is written before the objects are placed, so it is done here */
static int turn_models(Nfs2Dress *d, const Tri *t, ExchangeError *err)
{
    int *uses = calloc((size_t)d->pick.kind_count + 1, sizeof *uses);
    if (uses == NULL) return exchange_fail(err, "out of memory"), 0;
    for (int i = 0; i < d->pick.chosen_count; ++i) ++uses[d->pick.chosen[i].kind];
    int ok = 1;
    for (int i = 0; ok && i < d->pick.chosen_count; ++i) {
        const Nfs2Chosen *c = &d->pick.chosen[i];
        const int kind = d->kind_picture[c->kind];
        TrackSceneryItem item;
        if (kind >= 0 || kind == INT16_MIN || uses[c->kind] != 1 || !item_of(d, t, c, 0, 0, &item)) continue;
        Nfs2Shape *const shape = &d->objects.shapes[d->pick.kinds[c->kind].shape];
        nfs2_shape_turn(shape, track_scenery_turn_lost(item.turn_deg));
        Model *const m = &d->models[-1 - kind];
        free(m->pair), m->pair = NULL;
        ok = nfs2_object_pair(shape, object_texture, d, &m->pair, &m->len, err);
    }
    free(uses);
    return ok;
}

/* which objects the stage shows, built: by the generated road's nodes, none standing on the road */
static int choose_objects(Nfs2Dress *d, const uint8_t *tri, size_t size, ExchangeError *err)
{
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) return exchange_fail(err, "the generated road does not read"), 0;
    const int count = (int)t.node_count;
    Nfs2Node *road = malloc(((size_t)count + 1) * sizeof *road);
    double (*middle)[3] = malloc(((size_t)count + 1) * sizeof *middle);
    int ok = road != NULL && middle != NULL;
    if (!ok) exchange_fail(err, "out of memory");
    for (int i = 0; ok && i < count; ++i) {
        TriNode n;
        if (tri_node(&t, (uint32_t)i, &n) != TRI_OK) ok = 0, exchange_fail(err, "the generated road does not read");
        const double heading = n.orientation * 2 * PI / 16384;
        road[i] = (Nfs2Node){ { n.position.x / 65536.0, n.position.y / 65536.0, n.position.z / 65536.0 }, { cos(heading), -sin(heading) },
                              n.left_verge / 8.0, n.right_verge / 8.0 };
        memcpy(middle[i], road[i].at, sizeof middle[i]);
    }
    if (ok && d->rails) {
        for (int i = 0; i < count; ++i)
            for (int k = 0; k < 3; ++k) middle[i][k] += d->start[k];
        ok = hs_scenery(d, (const double (*)[3])middle, count, err);
        for (int i = 0; i < count; ++i)
            for (int k = 0; k < 3; ++k) middle[i][k] -= d->start[k];
    }
    if (ok && (d->ceilings || (!d->rails && d->walled != NULL))) {   /* the roofs (and NFS III's far low rows), which the ground does not show */
        for (int i = 0; i < count; ++i)
            for (int k = 0; k < 3; ++k) middle[i][k] += d->start[k];
        ok = d->ceilings ? nfs3_objects_ceilings(d->quads, d->number_count, (const double (*)[3])middle, count, &d->objects, err)
                         : nfs3_objects_faces(d->quads, d->walled, (const double (*)[3])middle, count, &d->objects, err);
        for (int i = 0; i < count; ++i)
            for (int k = 0; k < 3; ++k) middle[i][k] -= d->start[k];
    }
    if (ok) {
        int kept = 0, pillar_count = 0;
        Nfs2Pillar *pillars = d->solid_median ? malloc(((size_t)d->objects.placement_count + 1) * sizeof *pillars) : NULL;
        nfs2_narrow(road, count, d->kerb_m);
        for (int i = 0; i < d->objects.placement_count; ++i) {
            Nfs2Placement p = d->objects.placements[i];
            for (int k = 0; k < 3; ++k) p.position[k] -= d->start[k];
            const Nfs2Shape *const shape = &d->objects.shapes[p.shape];
            if (nfs2_stays(shape, p.anchor, p.position, road, count, d->median_m, d->under_m > 0 ? d->under_m : NFS2_UNDER_M, d->ceilings))
                d->objects.placements[kept++] = p;
            if (pillars != NULL && nfs2_pillar(shape, p.position, road, count, d->median_m, &pillars[pillar_count])) ++pillar_count;
        }
        d->objects.placement_count = kept;
        if (d->solid_median) {
            d->median = calloc((size_t)count, sizeof *d->median);
            if (pillars == NULL || d->median == NULL) ok = 0, exchange_fail(err, "out of memory");
            else nfs2_median_strip(pillars, pillar_count, d->median, d->median_nodes = count);
        }
        free(pillars);
        ok = ok && nfs2_join(&d->objects, err) && nfs2_split_fences(&d->objects, err)
             && (!d->ceilings || nfs2_stretch(&d->objects, (const double (*)[3])middle, count, err))
             && nfs2_pick(&d->objects, (const double (*)[3])middle, count, MODELS_MOST, BILLBOARDS_MOST, &d->pick, err);
    }
    if (ok && (d->kind_picture = malloc(((size_t)d->pick.kind_count + 1) * sizeof *d->kind_picture)) == NULL) ok = 0, exchange_fail(err, "out of memory");
    for (int i = 0; ok && i < d->pick.kind_count; ++i) d->kind_picture[i] = build_kind(d, &d->pick.kinds[i]);
    d->models_fit = d->model_count;
    ok = ok && turn_models(d, &t, err);
    free(road);
    free(middle);
    return ok;
}

/* the placement's record: where the shape stands in the node's own axes, and its turn from the road's heading */
static int item_of(const Nfs2Dress *d, const Tri *t, const Nfs2Chosen *c, int picture, int billboard, TrackSceneryItem *out)
{
    const Nfs2Placement *p = &d->objects.placements[c->placement];
    const Nfs2Shape *s = &d->objects.shapes[p->shape];
    TriNode n;
    if (tri_node(t, (uint32_t)c->node, &n) != TRI_OK) return 0;
    const double heading = n.orientation * 360.0 / 16384;
    double at[3] = { p->position[0], p->position[1], p->position[2] }, turn = c->turn * 360.0 / 256 - heading;
    if (billboard) {
        const uint16_t *q = s->polygons[0].vertex;
        double x = 0, z = 0, low = s->vertices[q[0]][1];
        for (int i = 0; i < 4; ++i) {
            x += s->vertices[q[i]][0] / 4, z += s->vertices[q[i]][2] / 4;
            if (s->vertices[q[i]][1] < low) low = s->vertices[q[i]][1];
        }
        const int trunk = nfs2_trunk(s);
        if (trunk >= 0) x = s->vertices[trunk][0], z = s->vertices[trunk][2];
        at[0] += x, at[1] += low, at[2] += z;
        const double ax = (double)s->vertices[q[1]][0] - s->vertices[q[0]][0], az = (double)s->vertices[q[1]][2] - s->vertices[q[0]][2];
        turn = remainder(atan2(-az, ax) * 180 / PI - heading, 360.0);
        if (fabs(turn) > 90) turn += 180;   /* it faces the drivers */
        if (s->polygon_count > 1) turn = 0;   /* a tree's planes have no front */
    }
    TrackFrame frame;
    track_frame_of_node(&n, &frame);
    const int32_t world[3] = { (int32_t)lround(at[0] * 256) - n.position.x / 256, (int32_t)lround(at[1] * 256) - n.position.y / 256,
                               (int32_t)lround(at[2] * 256) - n.position.z / 256 };
    int32_t local[3];
    track_frame_to_local(&frame, world, local);
    *out = (TrackSceneryItem){ c->node, local[0] / 256.0, local[1] / 256.0, turn, picture, local[2] / 256.0, 1, 0 };   /* bridges, masts, hills: past a made track's maxima */
    out->with_row = p->apart;
    if (!billboard && s->vertex_count > 0) {   /* a model's mesh reaches back from its place */
        double (*corners)[3] = malloc((size_t)s->vertex_count * sizeof *corners);
        if (corners == NULL) return 0;
        const double origin[3] = { n.position.x / 65536.0, n.position.y / 65536.0, n.position.z / 65536.0 };
        for (int v = 0; v < s->vertex_count; ++v)
            for (int k = 0; k < 3; ++k) corners[v][k] = p->position[k] + s->vertices[v][k] - origin[k];
        track_scenery_refile(t, out, (const double (*)[3])corners, s->vertex_count);
        free(corners);
    }
    return track_scenery_holds(t, out);
}

static int place_objects(void *context, uint8_t **tri, size_t *size, ExchangeError *err)
{
    Nfs2Dress *d = context;
    TrackSceneryPicture pictures[BILLBOARDS_MOST + MODELS_MOST];
    for (int i = 0; i < d->billboard_count; ++i) pictures[i] = (TrackSceneryPicture){ d->billboards[i].width_px, d->billboards[i].height_px, 0 };
    for (int i = 0; i < d->models_fit; ++i) pictures[d->billboard_count + i] = (TrackSceneryPicture){ 0, 0, i + 1 };
    int wanted = 0;   /* the placements of kinds that made it in: a road of many gets the longer list */
    for (int i = 0; i < d->pick.chosen_count && wanted < TRI_SCENERY_MAX; ++i) {
        const int kind = d->kind_picture[d->pick.chosen[i].kind];
        wanted += kind != INT16_MIN && (kind >= 0 || -1 - kind < d->models_fit);
    }
    Tri t;
    TrackSceneryItem *items = malloc(TRI_SCENERY_MAX * sizeof *items);
    double *aside = malloc(TRI_SCENERY_MAX * sizeof *aside);   /* each one's distance from the road, for the order of a node's */
    if (items == NULL || aside == NULL || !track_scenery_room(tri, size, d->billboard_count + d->models_fit, wanted, err) || tri_open(&t, *tri, *size) != TRI_OK) {
        if (items == NULL || aside == NULL) exchange_fail(err, "out of memory");
        free(items), free(aside);
        return 0;
    }
    int count = 0;
    for (int i = 0; i < d->pick.chosen_count && count < TRI_SCENERY_MAX; ++i) {
        const Nfs2Chosen *c = &d->pick.chosen[i];
        const int kind = d->kind_picture[c->kind];
        if (kind == INT16_MIN || (kind < 0 && -1 - kind >= d->models_fit)) continue;
        const int picture = kind >= 0 ? kind : d->billboard_count - 1 - kind;
        if (!item_of(d, &t, c, picture, kind >= 0, &items[count])) continue;
        aside[count] = d->objects.placements[c->placement].anchor > 0 ? HUGE_VAL : fabs(items[count].side_m);   /* a stretch of wall or roof: a backdrop */
        ++count;
    }
    /* never silent: what the kinds, the file's size or the road's list had no room for */
    printf("scenery: %d objects stand, %d left out\n", count, d->pick.chosen_count + d->pick.left_out - count);
    track_scenery_farther_first(items, aside, count);
    const int ok = track_scenery_place(*tri, *size, items, count, pictures, d->billboard_count + d->models_fit, err);
    for (int i = 0; ok && i < d->median_nodes; ++i) {
        uint8_t *const at = *tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE + 0x22;
        at[0] = (uint8_t)d->median[i], at[1] = (uint8_t)(d->median[i] >> 8);
    }
    free(items), free(aside);
    return ok;
}

/* metres of one of the game's segments, the mean of the generated road's */
static double segment_length(const uint8_t *tri_data, size_t size)
{
    Tri tri;
    TriNode from, to;
    if (tri_open(&tri, tri_data, size) != TRI_OK) return 0;
    double length = 0;
    uint32_t n = 0;
    for (; tri_node(&tri, n + 1, &to) == TRI_OK && tri_node(&tri, n, &from) == TRI_OK; ++n)
        length += hypot((to.position.x - from.position.x) / 65536.0, (to.position.z - from.position.z) / 65536.0);
    return n > 0 ? length / n * TRI_NODES_PER_SEGMENT : 0;
}

static int dress_tri(void *context, uint8_t *tri, size_t size, ExchangeError *err)
{
    Nfs2Dress *d = context;
    const TrackDressGround ground = { nfs2_dress_ground_picture, ground_colour, d, nfs2_dress_wall_picture, d->marks != NULL || d->kerbs ? nfs2_dress_line_mark : NULL, nfs2_dress_ground_marked, nfs2_dress_same_marks };
    d->segment_m = segment_length(tri, size);
    if (!track_dress(tri, size, &ground, SLOTS_MOST, d->slots, &d->slot_count, &d->fences, err)) return 0;
    if (d->fences.count > 0) track_dress_leave_fences(tri, size);
    return choose_objects(d, tri, size, err);
}

/* the donor's sky ("horz" under its "!pal") as RGBA (malloc'd) */
static int donor_horizon(const uint8_t *fam, size_t size, FamPicture *out, int16_t place[4], uint8_t **rgba)
{
    Chunk root, child;
    Fsh fsh;
    FshEntry pal, pic;
    uint32_t i;
    uint8_t rgb[768];
    *rgba = NULL;
    if (chunk_open(&root, fam, size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_HORIZON, &child) != CHUNK_OK || chunk_bitmaps(&child, &fsh) != FSH_OK
        || fsh_find(&fsh, "!pal", &i) != FSH_OK || fsh_entry(&fsh, i, &pal) != FSH_OK || fsh_palette_rgb(&pal, rgb) != FSH_OK
        || fsh_find(&fsh, "horz", &i) != FSH_OK || fsh_entry(&fsh, i, &pic) != FSH_OK || pic.width == 0 || pic.height == 0
        || pic.payload_size / pic.width < pic.height)
        return 0;
    const size_t n = (size_t)pic.width * pic.height;
    if ((*rgba = malloc(4 * n)) == NULL) return 0;
    for (size_t p = 0; p < n; ++p) {
        memcpy(*rgba + 4 * p, rgb + 3 * pic.payload[p], 3);
        (*rgba)[4 * p + 3] = pic.payload[p] == FAM_TRANSPARENT ? 0 : 255;
    }
    *out = (FamPicture){ pic.width, pic.height, *rgba };
    memcpy(place, pic.misc, 4 * sizeof *place);
    return 1;
}

/* the donor's <stem>INFO with the ring the track's own horizon needs (track_sky.h): ring type 2, where it stands and no final flag. The file is read by
 * position: its values are the lines that are not comments or empty, the ring type the 11th of them, the final flag the 29th. */
static int dress_info(void *context, const uint8_t *donor, size_t donor_size, uint8_t **out, size_t *out_size, ExchangeError *err)
{
    static const struct { int value; const char *text; } SET[] = { { 11, "2" }, { 12, "-16" }, { 13, "112" }, { 29, "0" } };
    const Nfs2Dress *d = context;
    uint8_t *made = malloc(donor_size + sizeof SET);
    if (made == NULL) return exchange_fail(err, "out of memory"), 0;
    size_t n = 0;
    int value = 0;
    for (size_t at = 0, end; at < donor_size; at = end) {
        for (end = at; end < donor_size && donor[end] != '\n'; ++end) { }
        if (end < donor_size) ++end;
        size_t text = at;
        while (text < end && donor[text] != '\r' && donor[text] != '\n') ++text;
        const char *to = NULL;
        if (text > at && donor[at] != '#') {
            ++value;
            for (size_t k = 0; d->sky != NULL && k < sizeof SET / sizeof *SET; ++k)
                if (SET[k].value == value) to = SET[k].text;
        }
        if (to != NULL) {   /* at most 3 bytes longer than the line it replaces, which holds one at least */
            memcpy(made + n, to, strlen(to)), n += strlen(to);
            memcpy(made + n, donor + text, end - text), n += end - text;
        } else {
            memcpy(made + n, donor + at, end - at), n += end - at;
        }
    }
    *out = made, *out_size = n;
    return 1;
}

/* the pictures the stage's objects wear, each once (malloc'd, *count of them; NULL when there are none or no memory): the race matches them onto the
 * stage's palette, so it keeps their colours too */
static FamPicture *worn_pictures(Nfs2Dress *d, size_t *count)
{
    FamPicture *worn = d->number_count > 0 ? malloc((size_t)d->number_count * sizeof *worn) : NULL;
    unsigned char *met = d->number_count > 0 ? calloc((size_t)d->number_count, 1) : NULL;
    *count = 0;
    for (int i = 0; worn != NULL && met != NULL && i < d->pick.kind_count; ++i) {
        const Nfs2Shape *s = &d->objects.shapes[d->pick.kinds[i].shape];
        if (d->kind_picture[i] >= 0 || d->kind_picture[i] == INT16_MIN) continue;   /* a billboard's picture is in the stage's bitmaps */
        for (int k = 0; k < s->polygon_count; ++k) {
            const unsigned texture = s->polygons[k].texture;
            if (texture < (unsigned)d->number_count && !met[texture] && object_texture(d, texture, &worn[*count])) met[texture] = 1, ++*count;
        }
    }
    free(met);
    return worn;
}

static int dress_fam(void *context, const uint8_t *donor, size_t donor_size, uint8_t **out, size_t *out_size, ExchangeError *err)
{
    Nfs2Dress *d = context;
    FamPicture terrain[BANKS_FENCED * FAM_LETTERS], horizon;
    unsigned char fence_bank[BANKS_FENCED] = { 0 };
    uint8_t *sky = NULL;
    int16_t place[4];
    if (d->sky != NULL) {
        horizon = (FamPicture){ SKY_WIDTH, SKY_HEIGHT, d->sky };
        memcpy(place, (const int16_t[4]){ 0, 147, 0, 0 }, sizeof place);   /* the CD's skies say the same kind of place */
    } else if (!donor_horizon(donor, donor_size, &horizon, place, &sky)) {
        return exchange_fail(err, "the donor's FAM has no horizon to keep"), 0;
    }
    uint8_t *laid[BANKS_FENCED * FAM_LETTERS] = { 0 };
    int all = 1;
    for (int i = 0; all && i < d->slot_count; ++i) all = (laid[i] = nfs2_dress_laid_of(d, d->slots[i], &terrain[i])) != NULL;
    size_t banks = (size_t)d->slot_count / FAM_LETTERS;
    uint8_t *stood[TRACK_DRESS_FENCES] = { 0 };
    if (d->fences.count > 0) {   /* the fences' banks stand at 10 and 11, the ground's past them; what is before them and no ground's is tiny and unused */
        const int gap = 2 * FAM_LETTERS, from = FENCE_BANK * FAM_LETTERS, spread = d->slot_count > from;
        const int top = spread ? d->slot_count + gap : from + gap;
        if (spread) memmove(terrain + from + gap, terrain + from, (size_t)(d->slot_count - from) * sizeof *terrain);
        for (size_t b = banks; b < FENCE_BANK; ++b) fence_bank[b] = FAM_BANK_FILLER;
        fence_bank[FENCE_BANK] = fence_bank[FENCE_BANK + 1] = 1;
        for (int i = d->slot_count; i < from; ++i) terrain[i] = terrain[0];
        for (int i = from; i < from + gap; ++i) terrain[i] = terrain[0];
        for (int k = 0; all && k < TRACK_DRESS_FENCES; ++k) {
            const Picture *p = nfs2_dress_picture_of(d, d->fences.picture[k < d->fences.count ? k : 0]);
            FamPicture *fence = &terrain[FENCE_BANK * FAM_LETTERS + FAM_LETTERS - 1 + k];
            *fence = (FamPicture){ p->width, p->height, p->rgba };
            if (!p->stands) continue;
            all = (stood[k] = malloc((size_t)4 * p->width * p->height)) != NULL;
            if (!all) continue;
            track_dress_stand(p->rgba, p->width, p->height, p->face_uv, p->face_y, stood[k], &fence->width, &fence->height);
            fence->rgba = stood[k];
        }
        banks = (size_t)top / FAM_LETTERS;
    }
    FamPicture boards[BILLBOARDS_MOST];
    for (int i = 0; i < d->billboard_count; ++i) boards[i] = d->billboards[i].picture;
    FamSource src = { .scenery = boards, .scenery_count = (size_t)d->billboard_count, .terrain = terrain, .terrain_count = banks, .terrain_fence = fence_bank, .horizon = &horizon, .per_letter = 1, .small_terrain = 1, .added = 1 };
    memcpy(src.horizon_place, place, sizeof src.horizon_place);
    FamPicture *worn = worn_pictures(d, &src.seen_count);
    src.seen = worn;
    const int ok = all ? fam_build(&src, out, out_size, err) : (exchange_fail(err, "out of memory"), 0);
    for (int i = 0; i < d->slot_count; ++i) free(laid[i]);
    for (int k = 0; k < TRACK_DRESS_FENCES; ++k) free(stood[k]);
    free(sky);
    free(worn);
    int added = 0;
    for (ExchangeError full = {{0}}; ok && added < d->models_fit; ++added) {   /* the most seen first, while the file takes them */
        uint8_t *more = NULL;
        size_t more_size = 0;
        if (!fam_object_add(*out, *out_size, d->models[added].pair, d->models[added].len, &more, &more_size, &full)) break;
        free(*out);
        *out = more, *out_size = more_size;
    }
    d->models_fit = added < d->models_fit ? added : d->models_fit;
    return ok;
}

/* NFS III's baked light where the land is at (x, z) about near_y, in the nodes' axes: its quad's corners, the nearer the more; -1 with no land there */
static int land_light(void *context, double x, double z, double near_y)
{
    const Nfs2Dress *d = context;
    int quad;
    double y;
    if (!nfs3_surface_at(d->surface, x + d->start[0], z + d->start[2], near_y + d->start[1], &y, &quad)) return -1;
    const Nfs3Quad *q = &d->quads->quads[quad];
    double sum = 0, weight = 0;
    for (int k = 0; k < 4; ++k) {
        const double dx = q->corner[k][0] - (x + d->start[0]), dz = q->corner[k][2] - (z + d->start[2]), w = 1 / (dx * dx + dz * dz + 0.25);
        sum += w * q->shade[k], weight += w;
    }
    return (int)lround(sum / weight);
}

static char *dress_light(void *context, const uint8_t *tri, size_t size, const char *stem)
{
    return track_dress_light(tri, size, stem, land_light, context);
}

TrackNewDress nfs2_dress_callbacks(Nfs2Dress *d)
{
    return (TrackNewDress){ dress_tri, dress_fam, place_objects, d, d->lit ? dress_light : NULL, dress_info };
}

void nfs2_dress_free(Nfs2Dress *d)
{
    if (d == NULL) return;
    for (int i = 0; d->pictures != NULL && i < d->number_count; ++i) free(d->pictures[i].rgba);
    free(d->pictures);
    free(d->painted);
    free(d->walled);
    free(d->median);
    nfs3_marks_free(d->marks);
    nfs2_pictures_free(&d->line_art);
    for (int i = 0; i < d->model_count; ++i) free(d->models[i].pair);
    for (int i = 0; i < d->billboard_count; ++i) free(d->billboards[i].owned);
    free(d->kind_picture);
    nfs2_pick_free(&d->pick);
    nfs2_objects_free(&d->objects);
    free(d->numbers);
    free(d->turns);
    nfs2_pictures_free(&d->art);
    free(d->sky);
    free(d);
}

Nfs2Dress *nfs2_dress_new(const char *disc, int number, const Nfs3Frd *quads, const Nfs3Surface *surface, const double *start, int *absent, ExchangeError *err)
{
    *absent = 0;
    char col_rel[64], qfs_rel[64], trk_rel[64];
    snprintf(trk_rel, sizeof trk_rel, "GAMEDATA/TRACKS/SE/TR%02d.TRK", number);
    snprintf(col_rel, sizeof col_rel, "GAMEDATA/TRACKS/SE/TR%02d.COL", number);
    snprintf(qfs_rel, sizeof qfs_rel, "GAMEDATA/TRACKS/PC/TR%02d0.QFS", number);
    size_t col_size = 0, qfs_size = 0;
    ExchangeError missing = {{0}};
    uint8_t *qfs = nfs3_disc_read(disc, qfs_rel, &qfs_size, &missing);
    if (qfs == NULL) return *absent = 1, NULL;
    uint8_t *col = nfs3_disc_read(disc, col_rel, &col_size, err);
    Nfs2Dress *d = col != NULL ? calloc(1, sizeof *d) : NULL;
    int ok = d != NULL;
    if (col != NULL && !ok) exchange_fail(err, "out of memory");
    if (ok) {
        d->quads = quads, d->surface = surface, d->start = start, d->load = nfs2_picture;
        ok = nfs2_col_textures(col, col_size, &d->numbers, &d->turns, &d->number_count, err) && nfs2_pictures_open(&d->art, qfs, qfs_size, err);
    }
    if (ok && (d->pictures = calloc(2 * (size_t)d->number_count, sizeof *d->pictures)) == NULL) ok = 0, exchange_fail(err, "out of memory");
    if (ok) {
        size_t trk_size = 0;
        uint8_t *trk = nfs3_disc_read(disc, trk_rel, &trk_size, err);
        ok = trk != NULL && nfs2_objects_read(trk, trk_size, col, col_size, &d->objects, err);
        free(trk);
    }
    free(col);
    free(qfs);
    if (ok) d->sky = nfs2_dress_own_sky(&d->art, disc, number);
    if (!ok) nfs2_dress_free(d), d = NULL;
    return d;
}

/* the lane lines of `disc`'s `effects` file and where the track's marks lay them. 0 out of memory */
static int lines_of(Nfs2Dress *d, const char *disc, const char *effects, ExchangeError *err)
{
    const Nfs3Frd *quads = d->quads;
    nfs2_dress_read_lines(d, disc, effects);
    d->marks = quads->mark_count > 0 ? nfs3_marks_new(quads) : NULL;
    if (quads->mark_count > 0 && d->marks == NULL) return exchange_fail(err, "out of memory"), 0;
    for (int i = 0; i < quads->mark_count; ++i) {   /* a mark's longer side */
        const float (*c)[3] = quads->marks[i].corner;
        const double one = hypot((double)c[1][0] - c[0][0], (double)c[1][2] - c[0][2]), other = hypot((double)c[2][0] - c[1][0], (double)c[2][2] - c[1][2]);
        d->mark_m += (one > other ? one : other) / quads->mark_count;
    }
    return 1;
}

/* High Stakes' scenery as NFS III's objects are placed, the two sides of a board told apart */
static int hs_objects(Nfs2Dress *d, const Nfs3Frd *quads, int pictures, ExchangeError *err)
{
    const int ok = nfs3_objects_numbered(quads, pictures, &d->objects, err);
    if (ok) nfs2_one_sided_twins(&d->objects);
    return ok;
}

/* the disc's objects and the rails the dressing left out, as the shapes and placements of the stage (`road` in the disc's metres) */
static int hs_scenery(Nfs2Dress *d, const double (*road)[3], int count, ExchangeError *err)
{
    Nfs3Frd rails;
    memset(&rails, 0, sizeof rails);
    Nfs3Frd both = *d->quads;
    int ok = hs_rails(&rails, d->quads, d->walled, road, count);
    both.objects = ok ? malloc(((size_t)d->quads->object_count + (size_t)rails.object_count + 1) * sizeof *both.objects) : NULL;
    ok = both.objects != NULL;
    if (ok) {
        if (d->quads->object_count > 0) memcpy(both.objects, d->quads->objects, (size_t)d->quads->object_count * sizeof *both.objects);
        if (rails.object_count > 0) memcpy(both.objects + d->quads->object_count, rails.objects, (size_t)rails.object_count * sizeof *both.objects);
        both.object_count = d->quads->object_count + rails.object_count;
        ok = hs_objects(d, &both, d->number_count, err);
        for (int i = d->quads->object_count; ok && i < d->objects.placement_count; ++i) d->objects.placements[i].apart = 1;   /* the rails */
    } else
        exchange_fail(err, "out of memory");
    free(both.objects);
    nfs3_frd_free(&rails);
    return ok;
}

Nfs2Dress *hs_dress_new(const char *disc, const char *track, const Nfs3Frd *quads, const Nfs3Surface *surface, const double *start, int *absent, ExchangeError *err)
{
    *absent = 0;
    char rel[64];
    snprintf(rel, sizeof rel, "DATA/TRACKS/%s/TR0.QFS", track);
    size_t size = 0;
    ExchangeError missing = {{0}};
    uint8_t *qfs = nfs3_disc_read(disc, rel, &size, &missing);
    if (qfs == NULL) return *absent = 1, NULL;
    int most = 0;
    for (int i = 0; i < quads->quad_count; ++i)
        if (quads->quads[i].texture >= most) most = quads->quads[i].texture + 1;
    for (int i = 0; i < quads->object_count; ++i)
        for (int p = 0; p < quads->objects[i].polygon_count; ++p)
            if (quads->objects[i].polygons[p].texture / 4 >= most) most = quads->objects[i].polygons[p].texture / 4 + 1;
    Nfs2Dress *d = calloc(1, sizeof *d);
    int ok = d != NULL;
    if (!ok) exchange_fail(err, "out of memory");
    if (ok) {
        d->quads = quads, d->surface = surface, d->start = start, d->load = nfs2_picture_at;
        d->lit = surface != NULL;   /* as NFS III: the blocks' vertices carry their baked light */
        d->kerb_m = HS_KERB_M, d->median_m = NFS2_HS_MEDIAN_M, d->solid_median = 1, d->ceilings = 1, d->kerbs = 1;
        d->under_m = NFS2_HS_UNDER_M;
        d->number_count = most;
        d->numbers = malloc(((size_t)most + 1) * sizeof *d->numbers);
        d->pictures = calloc(2 * (size_t)most + 1, sizeof *d->pictures);   /* each again as the outward side wears it */
        d->painted = calloc(PAINTED_MOST, sizeof *d->painted);
        if (d->numbers == NULL || d->pictures == NULL || d->painted == NULL) ok = 0, exchange_fail(err, "out of memory");
    }
    ok = ok && nfs2_pictures_open(&d->art, qfs, size, err);
    if (ok) hs_picture_places(&d->art, d->numbers, most);
    if (ok) {
        d->rails = 1;
        d->walled = calloc((size_t)quads->quad_count + 1, 1);
        if (d->walled == NULL) ok = 0, exchange_fail(err, "out of memory");
    }
    ok = ok && lines_of(d, disc, "DATA/GAMEART/SFX.FSH", err);
    if (ok) d->sky = nfs2_dress_hs_sky(disc, track);
    free(qfs);
    if (!ok) nfs2_dress_free(d), d = NULL;
    return d;
}

void hs_dress_solid(const char *disc, const char *track, uint8_t *solid, uint8_t *unseen, int count)
{
    char rel[64];
    snprintf(rel, sizeof rel, "DATA/TRACKS/%s/TR0.QFS", track);
    size_t size = 0;
    ExchangeError missing = {{0}};
    uint8_t *qfs = nfs3_disc_read(disc, rel, &size, &missing);
    uint16_t *places = malloc(((size_t)count + 1) * sizeof *places);
    Nfs2Pictures art;
    memset(solid, 0, (size_t)count), memset(unseen, 0, (size_t)count);
    if (qfs != NULL && places != NULL && nfs2_pictures_open(&art, qfs, size, &missing)) {
        hs_picture_places(&art, places, count);
        for (int i = 0; i < count; ++i) {
            uint32_t width, height;
            uint8_t *rgba;
            if (places[i] == UINT16_MAX || !nfs2_picture_at(&art, places[i], &width, &height, &rgba, &missing)) continue;
            size_t gaps = 0;
            for (size_t k = 0; k < (size_t)width * height; ++k) gaps += rgba[4 * k + 3] < 128;
            solid[i] = gaps * 50 < (size_t)width * height;   /* under 2 % */
            unseen[i] = gaps * 50 >= 49 * (size_t)width * height;   /* from 98 % */
            free(rgba);
        }
        nfs2_pictures_free(&art);
    }
    free(places);
    free(qfs);
}

Nfs2Dress *nfs3_dress_new(const char *disc, int number, const Nfs3Frd *quads, const Nfs3Surface *surface, const double *start, int *absent, ExchangeError *err)
{
    *absent = 0;
    char rel[64];
    snprintf(rel, sizeof rel, "GAMEDATA/TRACKS/TRK%03d/TR%02d0.QFS", number, number);
    size_t size = 0;
    ExchangeError missing = {{0}};
    uint8_t *qfs = nfs3_disc_read(disc, rel, &size, &missing);
    if (qfs == NULL) return *absent = 1, NULL;
    Nfs2Dress *d = calloc(1, sizeof *d);
    int ok = d != NULL;
    if (!ok) exchange_fail(err, "out of memory");
    if (ok) {
        d->quads = quads, d->surface = surface, d->start = start, d->load = nfs2_picture_at;
        d->lit = surface != NULL;   /* its .FRD's vertices carry their baked light */
        d->number_count = quads->texture_count;
        d->numbers = malloc(((size_t)d->number_count + 1) * sizeof *d->numbers);
        d->pictures = calloc(2 * (size_t)d->number_count + 1, sizeof *d->pictures);
        if (d->numbers == NULL || d->pictures == NULL) ok = 0, exchange_fail(err, "out of memory");
    }
    /* a lane mark's picture is in another file: a number no .QFS has */
    for (int i = 0; ok && i < d->number_count; ++i) d->numbers[i] = quads->textures[i].lane ? UINT16_MAX : quads->textures[i].bitmap;
    ok = ok && nfs2_pictures_open(&d->art, qfs, size, err) && nfs3_objects(quads, &d->objects, err);
    free(qfs);
    if (ok) {
        d->painted = calloc(PAINTED_MOST, sizeof *d->painted);
        d->walled = calloc((size_t)quads->quad_count + 1, 1);
        ok = d->walled != NULL;
        if (!ok) exchange_fail(err, "out of memory");
        if (ok && d->painted == NULL) ok = 0, exchange_fail(err, "out of memory");
        ok = ok && lines_of(d, disc, "GAMEDATA/RENDER/PC/SFX.FSH", err);
    }
    if (ok) d->sky = nfs2_dress_nfs3_sky(&d->art, disc, number);
    if (!ok) nfs2_dress_free(d), d = NULL;
    return d;
}
