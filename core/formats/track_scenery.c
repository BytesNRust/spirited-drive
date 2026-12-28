#include "formats/track_scenery.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "formats/chunk.h"
#include "formats/fam_build.h"
#include "formats/fsh.h"
#include "formats/track_frame.h"
#include "formats/tri.h"

enum { DESCRIPTOR_MODEL = 1, DESCRIPTOR_BITMAP = 4, UNITS_PER_M = 256, SCENERY_SLOTS_OFFSET = 0x16218 };   /* core/formats/tri.c */

/* what the CD's model descriptors hold after the two object numbers */
static const uint8_t MODEL_TAIL[TRI_DESCRIPTOR_SIZE - 4] = { 0x00, 0x80, 0x01, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00 };

static void put_u16(uint8_t *p, unsigned v)
{
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    put_u16(p, v & 0xffff), put_u16(p + 2, v >> 16);
}

double track_scenery_turn_lost(double turn_deg)
{
    return remainder(turn_deg - lround(turn_deg * 256.0 / 360.0) * 360.0 / 256.0, 360.0);
}

/* `item`'s place from its node in the road file's axes, 1/256 m; 0 when the node does not read */
static int item_world(const Tri *t, const TrackSceneryItem *item, int32_t world[3])
{
    TriNode node;
    if (item->node < 0 || tri_node(t, (uint32_t)item->node, &node) != TRI_OK) return 0;
    TrackFrame frame;
    track_frame_of_node(&node, &frame);
    const int32_t local[3] = { (int32_t)lround(item->side_m * UNITS_PER_M), (int32_t)lround(item->height_m * UNITS_PER_M), (int32_t)lround(item->along_m * UNITS_PER_M) };
    track_frame_to_world(&frame, local, world);
    return 1;
}

int track_scenery_holds(const Tri *t, const TrackSceneryItem *item)
{
    int32_t world[3];
    if (!(fabs(item->side_m) < 1000 && fabs(item->height_m) < 1000 && fabs(item->along_m) < 1000) || !item_world(t, item, world)) return 0;
    for (int k = 0; k < 3; ++k)
        if (world[k] < INT16_MIN || world[k] > INT16_MAX) return 0;
    return 1;
}

static int items_fit(const Tri *t, const TrackSceneryItem *items, int count, const TrackSceneryPicture *pictures, int picture_count, ExchangeError *err)
{
    if (count > TRI_SCENERY_MAX) return exchange_fail(err, "%d objects beside the road: a track holds at most %d", count, TRI_SCENERY_MAX), 0;
    if ((uint32_t)count > t->scenery_area) return exchange_fail(err, "%d objects beside the road: the road's file holds %u", count, (unsigned)t->scenery_area), 0;
    if (count > 0 && (uint32_t)picture_count > t->descriptor_count)
        return exchange_fail(err, "%d scenery pictures: the road's file holds %u", picture_count, (unsigned)t->descriptor_count), 0;
    for (int i = TRACK_SCENERY_BITMAPS_MAX; count > 0 && i < picture_count; ++i)
        if (pictures[i].model == 0) return exchange_fail(err, "scenery picture %d: the flat pictures are the first %d", i, TRACK_SCENERY_BITMAPS_MAX), 0;
    for (int i = 0; i < count; ++i) {
        const TrackSceneryItem *it = &items[i];
        if (it->node < 0 || (uint32_t)it->node >= t->node_count)
            return exchange_fail(err, "object %d: node %d is not on the road, which has nodes 0..%u", i, it->node, (unsigned)t->node_count - 1), 0;
        if (it->picture < 0 || it->picture >= picture_count || (pictures[it->picture].model == 0 && pictures[it->picture].width_px <= 0))
            return exchange_fail(err, "object %d: the stage art has no scenery picture %d (it has %d)", i, it->picture, picture_count), 0;
        if (!it->far_reach && !(fabs(it->side_m) <= TRACK_SCENERY_SIDE_MAX_M))
            return exchange_fail(err, "object %d: the side offset is at most %d m", i, TRACK_SCENERY_SIDE_MAX_M), 0;
        if (!it->far_reach && !(fabs(it->height_m) <= TRACK_SCENERY_HEIGHT_MAX_M))
            return exchange_fail(err, "object %d: the height is at most %d m", i, TRACK_SCENERY_HEIGHT_MAX_M), 0;
        if (!track_scenery_holds(t, it)) return exchange_fail(err, "object %d: farther from its node than a record holds", i), 0;
    }
    return 1;
}

/* the size of the picture `name` of the bank `chunk`, or 0 x 0 */
static TrackSceneryPicture size_of(const Chunk *chunk, const char *name)
{
    Fsh fsh;
    uint32_t index;
    FshEntry e;
    if (chunk->kind != CHUNK_KIND_BITMAP || chunk_bitmaps(chunk, &fsh) != FSH_OK || fsh_find(&fsh, name, &index) != FSH_OK || fsh_entry(&fsh, index, &e) != FSH_OK)
        return (TrackSceneryPicture){ 0, 0, 0 };
    return (TrackSceneryPicture){ e.width, e.height, 0 };
}

int track_scenery_pictures(const uint8_t *fam, size_t size, TrackSceneryPicture *out, int cap)
{
    Chunk root, scenery, child;
    if (chunk_open(&root, fam, size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_SCENERY, &scenery) != CHUNK_OK || scenery.kind != CHUNK_KIND_HEADER) return 0;
    const int one_bank = scenery.count == 1;   /* one bank holds them all as "0000", "0100", ... (game/race/track_art.c) */
    const int most = one_bank ? TRACK_SCENERY_BITMAPS_MAX : (int)scenery.count;
    int count = 0;
    for (int n = 0; n < most && n < cap; ++n) {
        TrackSceneryPicture p = { 0, 0, 0 };
        if (chunk_child(&scenery, one_bank ? 0u : (uint32_t)n, &child) == CHUNK_OK) {
            char name[8] = "0000";
            if (one_bank) snprintf(name, sizeof name, "%02d00", n);
            p = size_of(&child, name);
        }
        out[n] = p;
        if (p.width_px > 0) count = n + 1;
    }
    return count;
}

int track_scenery_room(uint8_t **tri, size_t *size, int pictures, int objects, ExchangeError *err)
{
    if (objects > TRI_SCENERY_MAX) return exchange_fail(err, "%d objects beside the road: a track holds at most %d", objects, TRI_SCENERY_MAX), 0;
    if (objects > TRI_SCENERY_NARROW && !tri_widen_scenery(tri, size)) return exchange_fail(err, "the road's file does not read"), 0;
    if (pictures > TRACK_SCENERY_PICTURES_MAX) return exchange_fail(err, "%d scenery pictures: a road's file holds at most %d", pictures, TRACK_SCENERY_PICTURES_MAX), 0;
    Tri t;
    TriParts parts;
    if (tri_open(&t, *tri, *size) != TRI_OK) return exchange_fail(err, "the road's file does not read"), 0;
    if ((uint32_t)pictures <= t.descriptor_count) return 1;
    if (tri_parts(&t, &parts) != TRI_OK) return exchange_fail(err, "the road's file does not read"), 0;
    uint8_t *descriptors = calloc((size_t)pictures, TRI_DESCRIPTOR_SIZE);
    if (descriptors == NULL) return exchange_fail(err, "out of memory"), 0;
    memcpy(descriptors, parts.descriptors, (size_t)t.descriptor_count * TRI_DESCRIPTOR_SIZE);
    parts.descriptors = descriptors, parts.descriptor_count = (uint32_t)pictures;
    const size_t wide = tri_write_size(&parts);
    uint8_t *made = malloc(wide);
    size_t len = 0;
    const int ok = made != NULL && tri_write(&parts, made, wide, &len) == TRI_OK;
    free(descriptors);
    if (!ok) return free(made), exchange_fail(err, "out of memory"), 0;
    free(*tri);
    *tri = made, *size = len;
    return 1;
}

void track_scenery_farther_first(TrackSceneryItem *items, double *aside, int count)
{
    for (int i = 1; i < count; ++i) {   /* an insertion sort: stable, and the items come nearly by node */
        const TrackSceneryItem item = items[i];
        const double far = aside[i];
        int k = i;
        for (; k > 0 && (items[k - 1].node > item.node || (items[k - 1].node == item.node && aside[k - 1] > far)); --k)
            items[k] = items[k - 1], aside[k] = aside[k - 1];
        items[k] = item, aside[k] = far;
    }
}

static int row_behind(const Tri *t, int node, const double (*points)[3], int count)
{
    enum { BACK_MOST = 16 };   /* rows: a road that turns back on itself would have no last one behind */
    TriNode from, at;
    if (tri_node(t, (uint32_t)node, &from) != TRI_OK) return node;
    for (int j = node; j >= 0 && j > node - BACK_MOST; --j) {
        if (tri_node(t, (uint32_t)j, &at) != TRI_OK) break;
        TrackFrame frame;
        track_frame_of_node(&at, &frame);
        int behind = 0;
        for (int i = 0; i < count && !behind; ++i) {
            const int32_t world[3] = { (int32_t)lround(points[i][0] * UNITS_PER_M) + (from.position.x - at.position.x) / 256,
                                       (int32_t)lround(points[i][1] * UNITS_PER_M) + (from.position.y - at.position.y) / 256,
                                       (int32_t)lround(points[i][2] * UNITS_PER_M) + (from.position.z - at.position.z) / 256 };
            int32_t local[3];
            track_frame_to_local(&frame, world, local);
            behind = local[2] < 0;
        }
        if (!behind) return j;
    }
    return node < BACK_MOST ? 0 : node - BACK_MOST;
}

/* Whether the mesh is low enough for the ground to paint over it, not just over its foot. */
static int lies_low(const double (*corners)[3], int count)
{
    const double TALL_M = 2.5;
    double bottom = 0, top = 0;
    for (int i = 0; i < count; ++i) {
        if (i == 0 || corners[i][1] < bottom) bottom = corners[i][1];
        if (i == 0 || corners[i][1] > top) top = corners[i][1];
    }
    return top - bottom < TALL_M;
}

void track_scenery_refile(const Tri *t, TrackSceneryItem *item, const double (*corners)[3], int count)
{
    if (!item->with_row && !lies_low(corners, count)) return;
    item->with_row = 1;
    TriNode from, to;
    const int node = row_behind(t, item->node, corners, count);
    if (node == item->node || tri_node(t, (uint32_t)item->node, &from) != TRI_OK || tri_node(t, (uint32_t)node, &to) != TRI_OK) return;
    TrackFrame frame;
    track_frame_of_node(&from, &frame);
    const int32_t local[3] = { (int32_t)lround(item->side_m * UNITS_PER_M), (int32_t)lround(item->height_m * UNITS_PER_M), (int32_t)lround(item->along_m * UNITS_PER_M) };
    int32_t world[3], moved[3];
    track_frame_to_world(&frame, local, world);
    world[0] += (from.position.x - to.position.x) / 256, world[1] += (from.position.y - to.position.y) / 256, world[2] += (from.position.z - to.position.z) / 256;
    track_frame_of_node(&to, &frame);
    track_frame_to_local(&frame, world, moved);
    item->node = node;
    item->side_m = moved[0] / (double)UNITS_PER_M, item->height_m = moved[1] / (double)UNITS_PER_M, item->along_m = moved[2] / (double)UNITS_PER_M;
    item->turn_deg = remainder(item->turn_deg + (from.orientation - to.orientation) * 360.0 / 16384, 360.0);
}

int track_scenery_place(uint8_t *tri, size_t size, const TrackSceneryItem *items, int count, const TrackSceneryPicture *pictures, int picture_count,
                        ExchangeError *err)
{
    if (count <= 0) return 1;
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) return exchange_fail(err, "the road's file does not read"), 0;
    if (!items_fit(&t, items, count, pictures, picture_count, err)) return 0;
    for (int i = 0; i < picture_count; ++i) {
        uint8_t *d = tri + t.descriptors_offset + (size_t)i * TRI_DESCRIPTOR_SIZE;
        memset(d, 0, TRI_DESCRIPTOR_SIZE);
        if (pictures[i].model > 0) {
            d[1] = DESCRIPTOR_MODEL;
            d[2] = d[3] = (uint8_t)(pictures[i].model - 1);
            if (t.descriptor_count > TRI_KINDS_NARROW) d[3] = (uint8_t)((pictures[i].model - 1) >> 8);
            memcpy(d + 4, MODEL_TAIL, sizeof MODEL_TAIL);
            continue;
        }
        d[1] = DESCRIPTOR_BITMAP;
        d[2] = (uint8_t)(i * 4);   /* resource_id / 4 is the scenery texture */
        const uint32_t width = (uint32_t)pictures[i].width_px * (65536 / TRACK_SCENERY_PX_PER_M), height = (uint32_t)pictures[i].height_px * (65536 / TRACK_SCENERY_PX_PER_M);
        put_u16(d + 4, width & 0xffff), put_u16(d + 6, width >> 16);
        put_u16(d + 0xc, height & 0xffff), put_u16(d + 0xe, height >> 16);
    }
    /* the race looks the objects near the car up by a search over the records, which must rise by node: written by node, the ones on one node
     * in the order they were placed but those drawn with their row first (the race draws a node's from the last back, and leaves the ones under the ground at the
     * first of the others). An insertion sort, which is stable and near free on a list that is already in order */
    int order[TRI_SCENERY_MAX];
    for (int i = 0; i < count; ++i) {
        int k = i;
        for (; k > 0 && (items[order[k - 1]].node > items[i].node || (items[order[k - 1]].node == items[i].node && items[order[k - 1]].with_row < items[i].with_row)); --k)
            order[k] = order[k - 1];
        order[k] = i;
    }
    uint8_t *slot = tri + t.scenery_offset;
    for (int n = 0; n < count; ++n, slot += TRI_SCENERY_SIZE) {
        const int i = order[n];
        int32_t world[3];
        if (!item_world(&t, &items[i], world)) return exchange_fail(err, "object %d: node %d does not read", i, items[i].node), 0;
        memset(slot, 0, TRI_SCENERY_SIZE);
        put_u32(slot, (uint32_t)items[i].node);
        tri_record_set_kind(slot, t.descriptor_count, (uint32_t)items[i].picture);
        double turn = fmod(items[i].turn_deg, 360.0);
        if (turn < 0) turn += 360.0;
        slot[5] = (uint8_t)(lround(turn * 256.0 / 360.0) & 0xff);
        slot[8] = items[i].with_row != 0;
        for (int k = 0; k < 3; ++k) put_u16(slot + 0xa + 2 * k, (uint16_t)(int16_t)world[k]);
    }
    if ((uint32_t)count < t.scenery_area) memset(slot, 0xff, 4);   /* the terminator */
    put_u32(tri + SCENERY_SLOTS_OFFSET, t.scenery_area);   /* 0040d6a0 allocates a state per slot: a placement past them is written unchecked */
    return 1;
}
