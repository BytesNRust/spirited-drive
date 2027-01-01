/* SPDX-License-Identifier: GPL-3.0-or-later */
/* road_reshape.h's list made on whole segments: cut and repeated, and the road, its scenery and the node-numbered text files moved with them. */
#include "formats/road_reshape.h"
#include "formats/road_reshape_private.h"
#include "formats/track_gen.h"
#include "formats/tri.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A rigid move of the road: turned by `turn` (14-bit) about the world's origin, then shifted (16.16 units). */
typedef struct {
    int turn;
    double x, y, z;
} Move;

static void turned_about(int turn, double *x, double *z)
{
    const double c = cos(radians(turn)), s = sin(radians(turn)), vx = *x, vz = *z;
    *x = vx * c + vz * s;
    *z = vz * c - vx * s;
}

/* the move that takes node `from` onto node `to`'s place and heading; `to` == `count`, the road's end, is one more step on from the last node: the closing
 * node is not read, the CD's stages leave it all zeros */
static Move onto(const uint8_t *tri, int from, int to, int count)
{
    const int real = to < count ? to : count - 1;
    const uint8_t *a = tri + TRI_NODES_OFFSET + (size_t)from * TRI_NODE_SIZE, *b = tri + TRI_NODES_OFFSET + (size_t)real * TRI_NODE_SIZE;
    const uint8_t *before = real < to ? b - TRI_NODE_SIZE : b;
    double target[3];
    for (int k = 0; k < 3; ++k) target[k] = get_i32(b + 8 + 4 * k) + ((double)get_i32(b + 8 + 4 * k) - get_i32(before + 8 + 4 * k));
    const int turn = wrapped(get_i16(b + 0x18) - get_i16(a + 0x18));
    double x = get_i32(a + 8), z = get_i32(a + 16);
    turned_about(turn, &x, &z);
    return (Move){ turn, target[0] - x, target[1] - get_i32(a + 12), target[2] - z };
}

/* `outer` after `inner` */
static Move composed(Move outer, Move inner)
{
    double x = inner.x, z = inner.z;
    turned_about(outer.turn, &x, &z);
    return (Move){ wrapped(outer.turn + inner.turn), x + outer.x, inner.y + outer.y, z + outer.z };
}

/* the spliced road being written: its nodes, speeds and terrain, from the input's */
typedef struct {
    const uint8_t *tri, *terrain_in;
    uint8_t *header, *terrain;
    int count;   /* the input's nodes, and its closing node */
} Splicing;

static void move_node(uint8_t *node, Move move)
{
    double x = get_i32(node + 8), z = get_i32(node + 16);
    turned_about(move.turn, &x, &z);
    put_i32(node + 8, (int32_t)llround(x + move.x));
    put_i32(node + 12, (int32_t)llround(get_i32(node + 12) + move.y));
    put_i32(node + 16, (int32_t)llround(z + move.z));
    if (move.turn != 0) {
        put_i16(node + 0x18, (get_i16(node + 0x18) + move.turn) & (ANGLE_TURN - 1));
        rotate(node + 0x1c, node + 0x20, move.turn);
    }
}

/* the terrain row of node `j`, turned */
static void turn_row(uint8_t *terrain, int j, int turn)
{
    uint8_t *row = terrain + (size_t)(j / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (j % TRI_NODES_PER_SEGMENT);
    for (int p = 0; p < ROW_POINTS; ++p) rotate(row + 6 * p, row + 6 * p + 4, turn);
}

/* the input's node `i`, moved, as node `j`: with the node that starts a segment go the segment's chunk and speeds, each row turned with its node */
static void put_node(const Splicing *s, int i, int j, Move move)
{
    uint8_t *node = s->header + TRI_NODES_OFFSET + (size_t)j * TRI_NODE_SIZE;
    memcpy(node, s->tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE, TRI_NODE_SIZE);
    static const uint8_t zeros[TRI_NODE_SIZE];
    if (i == s->count && memcmp(node, zeros, sizeof zeros) == 0) return;   /* an empty closing node stays empty */
    move_node(node, move);
    if (i == s->count) return;
    uint8_t *chunk = s->terrain + (size_t)(j / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE;
    if (j % TRI_NODES_PER_SEGMENT == 0) {
        memcpy(chunk, s->terrain_in + (size_t)(i / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE, TRI_SEGMENT_SIZE);
        memcpy(s->header + TRI_SPEEDS_OFFSET + 3 * (size_t)(j / TRI_NODES_PER_SEGMENT), s->tri + TRI_SPEEDS_OFFSET + 3 * (size_t)(i / TRI_NODES_PER_SEGMENT), 3);
    }
    if (move.turn != 0) turn_row(s->terrain, j, move.turn);
}

/* 1 when every splice is whole segments within the road, none over another, and the road left keeps a track's length */
static int splices_ok(const RoadReshapeList *list, int count, ExchangeError *err)
{
    int nodes = count;
    for (int i = 0; i < list->splice_count; ++i) {
        const RoadSplice *c = &list->splice[i];
        const int n = abs(c->nodes), low = c->nodes < 0 ? c->at : c->at - n;
        if (n == 0 || n % TRI_NODES_PER_SEGMENT != 0 || c->at % TRI_NODES_PER_SEGMENT != 0)
            return exchange_fail(err, "reshape.tsv: node %d, %d nodes: cuts and inserts are whole segments, multiples of 4", c->at, n), 0;
        if (c->nodes < 0 && c->at < TRI_NODES_PER_SEGMENT) return exchange_fail(err, "reshape.tsv: the first segment cannot be cut"), 0;
        if (c->at > count || (c->nodes < 0 && c->at + n > count)) return exchange_fail(err, "reshape.tsv: node %d: the road ends at node %d", c->at, count), 0;
        if (low < 0) return exchange_fail(err, "reshape.tsv: there are no %d nodes to repeat before node %d", n, c->at), 0;
        for (int e = 0; e < i; ++e) {
            const RoadSplice *o = &list->splice[e];
            const int other = o->nodes < 0 ? o->at : o->at - o->nodes;
            if (c->nodes > 0 && o->at == c->at && o->nodes == c->nodes) continue;   /* the same stretch repeated again: one more copy */
            if (low < other + abs(o->nodes) && other < low + n) return exchange_fail(err, "reshape.tsv: the stretches at nodes %d and %d overlap", o->at, c->at), 0;
        }
        nodes += c->nodes;
    }
    const int segments = nodes / TRI_NODES_PER_SEGMENT;
    if (segments < TRACK_GEN_MIN_SEGMENTS || segments > TRACK_GEN_MAX_SEGMENTS)
        return exchange_fail(err, "reshape.tsv: the road would have %d segments (%d to %d)", segments, TRACK_GEN_MIN_SEGMENTS, TRACK_GEN_MAX_SEGMENTS), 0;
    return 1;
}

/* where the copy an insert splice makes went: its first node, and the turn it got */
typedef struct {
    int first, turn;
} Copy;

/* the nodes of the spliced road in order; moved_to[i] and turned[i] say where the input's node i went (-1: cut), copy[e] where splice e's copy went.
 * The new road's node count. */
static int walk(const Splicing *s, const RoadReshapeList *list, int *moved_to, int *turned, Copy *copy)
{
    Move move = { 0, 0, 0, 0 };
    int j = 0;
    for (int i = 0; i <= s->count; ++i) {
        for (int e = 0; e < list->splice_count; ++e) {   /* a copy goes in before a cut at the same node */
            const RoadSplice *c = &list->splice[e];
            if (c->at != i || c->nodes < 0) continue;
            move = composed(move, onto(s->tri, i - c->nodes, i, s->count));
            copy[e] = (Copy){ j, move.turn };
            for (int from = i - c->nodes; from < i; ++from) put_node(s, from, j++, move);
        }
        int cut = 0;
        for (int e = 0; e < list->splice_count; ++e)
            if (list->splice[e].at == i && list->splice[e].nodes < 0) cut = -list->splice[e].nodes;
        if (cut > 0) {
            move = composed(move, onto(s->tri, i + cut, i, s->count));
            for (int gone = i; gone < i + cut; ++gone) moved_to[gone] = -1;
            i += cut - 1;
            continue;
        }
        moved_to[i] = j;
        turned[i] = move.turn;
        put_node(s, i, j++, move);
    }
    return j - 1;
}

/* the first splice from `from` on that repeats node `node`, -1 none (a stretch repeated twice has two) */
static int repeating(const RoadReshapeList *list, int32_t node, int from)
{
    for (int e = from; e < list->splice_count; ++e) {
        const RoadSplice *c = &list->splice[e];
        if (c->nodes > 0 && node >= c->at - c->nodes && node < c->at) return e;
    }
    return -1;
}

void road_reshape_carry(uint8_t *header, uint8_t *terrain, uint8_t *scenery, uint32_t records, int from, int count, int turn, const int32_t to[3])
{
    const uint8_t *pivot = header + TRI_NODES_OFFSET + (size_t)from * TRI_NODE_SIZE;
    double x = get_i32(pivot + 8), z = get_i32(pivot + 16);
    turned_about(turn, &x, &z);
    const Move move = { wrapped(turn), to[0] - x, (double)to[1] - get_i32(pivot + 12), to[2] - z };
    for (int i = from; i <= count; ++i) {
        uint8_t *node = header + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        static const uint8_t zeros[TRI_NODE_SIZE];
        if (i == count && memcmp(node, zeros, sizeof zeros) == 0) break;   /* an empty closing node stays empty */
        move_node(node, move);
        if (i < count && move.turn != 0) turn_row(terrain, i, move.turn);
    }
    for (uint32_t k = 0; k < records && move.turn != 0; ++k) {
        uint8_t *record = scenery + (size_t)k * TRI_SCENERY_SIZE;
        const int32_t node = get_i32(record);
        if (node >= from && node <= count) rotate(record + 10, record + 14, move.turn);
    }
}

/* a record at node `node`, turned with its node, put where its node's order is among the `kept` ones (the CD's records are in node order) */
static void put_record(uint8_t *out, size_t kept, const uint8_t *record, int node, int turn)
{
    uint8_t r[TRI_SCENERY_SIZE];
    memcpy(r, record, sizeof r);
    put_i32(r, node);
    if (turn != 0) rotate(r + 10, r + 14, turn);
    size_t at = kept;
    while (at > 0 && get_i32(out + (at - 1) * TRI_SCENERY_SIZE) > node) --at;
    memmove(out + (at + 1) * TRI_SCENERY_SIZE, out + at * TRI_SCENERY_SIZE, (kept - at) * TRI_SCENERY_SIZE);
    memcpy(out + at * TRI_SCENERY_SIZE, r, sizeof r);
}

/* the scenery records of the nodes that stay, at their new index, and of the repeated ones in their copy too while there is room, the -1 after
 * them. `in` and `out` hold TRI_SCENERY_MAX records, `out` a copy of `in` on the way in. */
static void splice_scenery(uint8_t *out, const uint8_t *in, uint32_t records, int count, const RoadReshapeList *list, const int *moved_to, const int *turned,
                           const Copy *copy)
{
    size_t kept = 0;
    for (uint32_t i = 0; i < records; ++i) {
        const uint8_t *r = in + (size_t)i * TRI_SCENERY_SIZE;
        const int32_t node = get_i32(r);
        if (node < 0 || node > count) memcpy(out + kept++ * TRI_SCENERY_SIZE, r, TRI_SCENERY_SIZE);
        else if (moved_to[node] >= 0) put_record(out, kept++, r, moved_to[node], turned[node]);
    }
    for (uint32_t i = 0; i < records && kept < TRI_SCENERY_MAX; ++i) {
        const uint8_t *r = in + (size_t)i * TRI_SCENERY_SIZE;
        const int32_t node = get_i32(r);
        for (int e = node >= 0 ? repeating(list, node, 0) : -1; e >= 0 && kept < TRI_SCENERY_MAX; e = repeating(list, node, e + 1))
            put_record(out, kept++, r, copy[e].first + node - (list->splice[e].at - list->splice[e].nodes), copy[e].turn);
    }
    if (kept < TRI_SCENERY_MAX) memset(out + kept * TRI_SCENERY_SIZE, 0xff, 4);
}

/* the records the list would leave: those that stay and their copies */
static long scenery_wanted(const uint8_t *tri, const Tri *t, const RoadReshapeList *list)
{
    long wanted = 0;
    for (uint32_t i = 0; i < t->scenery_count; ++i) {
        const int32_t node = get_i32(tri + t->scenery_offset + (size_t)i * TRI_SCENERY_SIZE);
        if (node < 0 || road_reshape_built_index(list, node) >= 0) ++wanted;
        for (int e = node >= 0 ? repeating(list, node, 0) : -1; e >= 0; e = repeating(list, node, e + 1)) ++wanted;
    }
    return wanted;
}

int road_reshape_scenery_left(const uint8_t *tri, size_t size, const RoadReshapeList *list)
{
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) return 0;
    const long wanted = scenery_wanted(tri, &t, list);
    return wanted > TRI_SCENERY_MAX ? (int)(wanted - TRI_SCENERY_MAX) : 0;
}

int road_reshape_splice(const uint8_t *tri, size_t size, const RoadReshapeList *list, uint8_t **out, size_t *out_size, ExchangeError *err)
{
    *out = NULL;
    *out_size = 0;
    if (list->splice_count == 0) {
        if ((*out = malloc(size)) == NULL) return exchange_fail(err, "out of memory"), 0;
        memcpy(*out, tri, size);
        *out_size = size;
        return 1;
    }
    Tri t;
    TriParts parts;
    if (tri_open(&t, tri, size) != TRI_OK || tri_parts(&t, &parts) != TRI_OK) return exchange_fail(err, "reshape.tsv: the road is not a TRI"), 0;
    if (tri_is_circuit(&t)) return exchange_fail(err, "reshape.tsv: a circuit's road cannot be cut or lengthened (its ring is a power of two segments)"), 0;
    const int count = (int)t.node_count;
    if (!splices_ok(list, count, err)) return 0;

    enum { SCENERY_BYTES = TRI_SCENERY_MAX * TRI_SCENERY_SIZE };
    uint8_t *header = malloc(TRI_HEADER_SIZE), *scenery = calloc(1, SCENERY_BYTES);
    uint8_t *terrain = malloc((size_t)TRI_SEGMENT_CAPACITY * TRI_SEGMENT_SIZE);
    int *moved_to = malloc(2 * ((size_t)count + 1) * sizeof *moved_to);
    int ok = header != NULL && scenery != NULL && terrain != NULL && moved_to != NULL;
    if (ok) {
        int *turned = moved_to + count + 1;
        memcpy(header, parts.header, TRI_HEADER_SIZE);
        memset(header + TRI_NODES_OFFSET, 0, (size_t)TRI_NODE_CAPACITY * TRI_NODE_SIZE);
        memset(header + TRI_SPEEDS_OFFSET, 0, 3 * TRI_SEGMENT_CAPACITY);
        const Splicing s = { tri, parts.terrain, header, terrain, count };
        Copy copy[ROAD_SPLICE_MAX] = { { 0, 0 } };
        const int nodes = walk(&s, list, moved_to, turned, copy);
        memcpy(scenery, parts.scenery, (size_t)t.scenery_area * TRI_SCENERY_SIZE);
        splice_scenery(scenery, parts.scenery, t.scenery_count, count, list, moved_to, turned, copy);
        if (scenery_wanted(tri, &t, list) > (long)t.scenery_area)   /* the copies' objects do not fit: a wider list */
            for (int i = 0; i < 4; ++i) header[0x16218 + i] = (uint8_t)((uint32_t)TRI_SCENERY_MAX >> (8 * i));   /* slots: tri.c */
        parts.header = header;
        parts.scenery = scenery;
        parts.terrain = terrain;
        parts.segment_count = (uint32_t)(nodes / TRI_NODES_PER_SEGMENT);
        const size_t cap = tri_write_size(&parts);
        *out = malloc(cap);
        ok = *out != NULL && tri_write(&parts, *out, cap, out_size) == TRI_OK;
    }
    if (!ok) {
        free(*out);
        *out = NULL;
        exchange_fail(err, "reshape.tsv: cannot write the road");
    }
    free(header), free(scenery), free(terrain), free(moved_to);
    return ok;
}

/* the next word of [*at, end): its start and, in *stop, its end; end when the line has no more */
static const char *word_at(const char **at, const char *end, const char **stop)
{
    const char *p = *at;
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r')) ++p;
    const char *q = p;
    while (q < end && *q != ' ' && *q != '\t' && *q != '\r') ++q;
    *at = *stop = q;
    return p;
}

/* 1 for a node number: digits, fewer than the six of a colour */
static int node_word(const char *word, const char *stop, int *node)
{
    if (word == stop || stop - word > 5) return 0;
    *node = 0;
    for (const char *p = word; p < stop; ++p) {
        if (*p < '0' || *p > '9') return 0;
        *node = 10 * *node + (*p - '0');
    }
    return 1;
}

static int is_word(const char *word, const char *stop, const char *name)
{
    return (size_t)(stop - word) == strlen(name) && memcmp(word, name, strlen(name)) == 0;
}

/* One line [line, end) of a light or places file into `out` (`cap` bytes), its nodes moved; the bytes written, 0 for a line that goes */
typedef struct { int from, to; } Span;

/* the built nodes of [a, b], `shift` nodes on (a copy's); the cut ends go, and nothing is added where all is cut */
static void add_span(const RoadReshapeList *list, int a, int b, int shift, Span *span, int *count)
{
    while (a <= b && road_reshape_built_index(list, a) < 0) ++a;
    while (b >= a && road_reshape_built_index(list, b) < 0) --b;
    if (a <= b) span[(*count)++] = (Span){ road_reshape_built_index(list, a) + shift, road_reshape_built_index(list, b) + shift };
}

static int by_from(const void *x, const void *y) { return ((const Span *)x)->from - ((const Span *)y)->from; }

/* the built spans lit as [a, b]: its own nodes (apart where a copy went inside) and the copies of those a repeat takes, joined where they touch */
static int range_spans(const RoadReshapeList *list, int a, int b, int copies, Span *span)
{
    int count = 0;
    if (!copies) {
        add_span(list, a, b, 0, span, &count);
        return count;
    }
    for (int from = a, to; from <= b; from = to + 1) {
        to = b;
        for (int i = 0; i < list->splice_count; ++i)
            if (list->splice[i].nodes > 0 && list->splice[i].at > from && list->splice[i].at - 1 < to) to = list->splice[i].at - 1;
        add_span(list, from, to, 0, span, &count);
    }
    for (int i = 0; i < list->splice_count; ++i) {
        const RoadSplice *c = &list->splice[i];
        const int first = c->at - c->nodes;
        if (c->nodes <= 0 || a >= c->at || b < first) continue;
        /* the copy starts after the stretch's last node, so its nodes are a stretch's length after their own */
        int copy = 1;
        for (int k = 0; k < i; ++k) copy += list->splice[k].at == c->at && list->splice[k].nodes == c->nodes;
        add_span(list, a > first ? a : first, b < c->at - 1 ? b : c->at - 1, c->nodes * copy, span, &count);
    }
    qsort(span, (size_t)count, sizeof *span, by_from);
    int joined = 0;
    for (int i = 0; i < count; ++i) {
        if (joined > 0 && span[i].from <= span[joined - 1].to + 1) {
            if (span[i].to > span[joined - 1].to) span[joined - 1].to = span[i].to;
        } else {
            span[joined++] = span[i];
        }
    }
    return joined;
}

/* a light or places line's node numbers: LINE_ONE (a lamp or a paint line: a), LINE_RANGE (a to b) or LINE_OTHER; where each number is written */
enum { LINE_OTHER, LINE_ONE, LINE_RANGE };
typedef struct {
    const char *first, *first_end, *second, *second_end;
    int a, b;
} NodeLine;

static int node_line(const char *line, const char *end, NodeLine *l)
{
    static const char *const ranged[] = { "tunnel", "canyon", "car_dim", "brightness", "tone", "rows", "tunnel_look" };
    const char *at = line, *stop, *key = word_at(&at, end, &stop), *key_end = stop;
    l->first = word_at(&at, end, &stop), l->first_end = stop;
    l->second = word_at(&at, end, &stop), l->second_end = stop;
    for (size_t i = 0; i < sizeof ranged / sizeof ranged[0]; ++i)
        if (is_word(key, key_end, ranged[i]))
            return node_word(l->first, l->first_end, &l->a) && node_word(l->second, l->second_end, &l->b) && l->a <= l->b ? LINE_RANGE : LINE_OTHER;
    return (is_word(key, key_end, "lamp") || is_word(key, key_end, "paint")) && node_word(l->first, l->first_end, &l->a) ? LINE_ONE : LINE_OTHER;
}

static size_t write_one(const char *line, const char *end, const NodeLine *l, int node, char *out, size_t cap)
{
    return (size_t)snprintf(out, cap, "%.*s%d%.*s", (int)(l->first - line), line, node, (int)(end - l->first_end), l->first_end);
}

static size_t write_range(const char *line, const char *end, const NodeLine *l, int from, int to, char *out, size_t cap)
{
    return (size_t)snprintf(out, cap, "%.*s%d%.*s%d%.*s", (int)(l->first - line), line, from, (int)(l->second - l->first_end), l->first_end, to, (int)(end - l->second_end),
                            l->second_end);
}

static size_t remap_line(const RoadReshapeList *list, const char *line, const char *end, int copies, char *out, size_t cap)
{
    NodeLine l;
    const int kind = node_line(line, end, &l);
    const int a = l.a;
    if (kind == LINE_ONE) {   /* a line of one node: it goes with it */
        const int node = road_reshape_built_index(list, a);
        if (node < 0) return 0;
        size_t wrote = write_one(line, end, &l, node, out, cap);
        int copy = 0;
        for (int e = repeating(list, a, 0); e >= 0; e = repeating(list, a, e + 1)) {   /* the copies start after the repeated stretch's last node */
            const RoadSplice *c = &list->splice[e];
            const int copied = road_reshape_built_index(list, c->at - 1) + 1 + c->nodes * copy++ + a - (c->at - c->nodes);
            out[wrote++] = '\n';
            wrote += write_one(line, end, &l, copied, out + wrote, cap - wrote);
        }
        return wrote;
    }
    if (kind == LINE_OTHER) {
        memcpy(out, line, (size_t)(end - line));
        return (size_t)(end - line);
    }
    Span span[2 * ROAD_SPLICE_MAX + 1];
    const int spans = range_spans(list, a, l.b, copies, span);
    size_t wrote = 0;
    for (int i = 0; i < spans; ++i) {
        if (i > 0) out[wrote++] = '\n';
        wrote += write_range(line, end, &l, span[i].from, span[i].to, out + wrote, cap - wrote);
    }
    return wrote;
}

/* whether the game still takes the range lines (track_light_track.c): 64 of a kind in a time, the track's tunnels counted with each time's looks */
static int ranges_fit(const char *text, size_t len)
{
    static const char *const key[] = { "tunnel", "tunnel_look", "brightness", "tone" };
    int count[4] = { 0 };
    for (size_t at = 0; at < len;) {
        size_t end = at;
        while (end < len && text[end] != '\n') ++end;
        const char *p = text + at, *stop, *word = word_at(&p, text + end, &stop);
        if (is_word(word, stop, "time")) count[1] = count[2] = count[3] = 0;
        for (int i = 0; i < 4; ++i)
            if (is_word(word, stop, key[i])) ++count[i];
        if (count[0] + count[1] > 64 || count[2] > 64 || count[3] > 64) return 0;
        at = end + 1;
    }
    return 1;
}

static size_t remap_text(const RoadReshapeList *list, const char *text, size_t len, int copies, char *out, size_t cap)
{
    size_t used = 0;
    for (size_t at = 0; at < len;) {
        size_t end = at;
        while (end < len && text[end] != '\n') ++end;
        const size_t wrote = remap_line(list, text + at, text + end, copies, out + used, cap - used);
        used += wrote;
        if (end < len && (wrote > 0 || end == at)) out[used++] = '\n';
        at = end + 1;
    }
    return used;
}

char *road_reshape_remap(const RoadReshapeList *list, const char *text, size_t len, size_t *out_len)
{
    *out_len = 0;
    const size_t cap = (2 * ROAD_SPLICE_MAX + 2) * (len + 64);   /* a line is written once a span at most */
    char *out = malloc(cap);
    if (out == NULL) return NULL;
    size_t used = remap_text(list, text, len, 1, out, cap);
    if (!ranges_fit(out, used)) used = remap_text(list, text, len, 0, out, cap);   /* better a copy unlit than a file the game refuses */
    *out_len = used;
    return out;
}

char *road_reshape_renumber(const char *text, size_t len, int first, int last, int delta, size_t *out_len)
{
    *out_len = 0;
    const size_t cap = 2 * len + 64;   /* a number grows by a few digits at most */
    char *out = malloc(cap);
    if (out == NULL) return NULL;
    size_t used = 0;
    for (size_t at = 0; at < len;) {
        size_t end = at;
        while (end < len && text[end] != '\n') ++end;
        const char *line = text + at, *line_end = text + end;
        NodeLine l;
        const int kind = node_line(line, line_end, &l);
        size_t wrote = 0;
        if (kind == LINE_ONE) {
            if (l.a < first || l.a >= last) wrote = write_one(line, line_end, &l, l.a < first ? l.a : l.a + delta, out + used, cap - used);
        } else if (kind == LINE_RANGE) {
            const int a = l.a >= first && l.a < last ? last : l.a, b = l.b >= first && l.b < last ? first - 1 : l.b;
            if (a <= b) wrote = write_range(line, line_end, &l, a < first ? a : a + delta, b < first ? b : b + delta, out + used, cap - used);
        } else {
            memcpy(out + used, line, (size_t)(line_end - line));
            wrote = (size_t)(line_end - line);
        }
        used += wrote;
        if (end < len && (wrote > 0 || end == at)) out[used++] = '\n';
        at = end + 1;
    }
    *out_len = used;
    return out;
}
