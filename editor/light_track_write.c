// Changing a track's light file (light_track.h): each change is made on a copy and kept only if the game's rules take it.
#include "light_track_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- writing ------------------------------------------------------------------------------------------------------------------------------------------------------

static LightTrack *clone(const LightTrack *f)
{
    LightTrack *c = calloc(1, sizeof *c);
    if (c == NULL) return NULL;
    *c = *f;
    c->lines = NULL, c->count = c->cap = 0;
    for (int i = 0; i < f->count; i++) {
        if (!light_track_push_line(c, f->lines[i].text, strlen(f->lines[i].text))) { light_track_free(c); free(c); return NULL; }
        c->lines[i].kind = f->lines[i].kind, c->lines[i].time = f->lines[i].time, c->lines[i].why = f->lines[i].why;
    }
    return c;
}

static int bad_count(const LightTrack *f)
{
    int n = 0;
    for (int i = 0; i < f->count; i++) n += f->lines[i].kind == LT_BAD;
    return n;
}

// the text of a line with its place kept: the old line's indent, comment and "\r", or the new ones' ("  " in a block, nothing in the facts)
static char *dress(const LightTrack *f, int time, const char *old, const char *body)
{
    char indent[16] = "";
    const size_t tail_cap = old != NULL ? strlen(old) + 4 : 4;
    char *tail = calloc(tail_cap, 1);   // a comment of any length is kept whole
    if (tail == NULL) return NULL;
    if (old != NULL) {
        size_t n = strspn(old, " \t");
        if (n >= sizeof indent) n = sizeof indent - 1;
        memcpy(indent, old, n), indent[n] = '\0';
        const char *hash = strchr(old, '#');
        if (hash != NULL) {
            while (hash > old && (hash[-1] == ' ' || hash[-1] == '\t')) --hash;
            snprintf(tail, tail_cap, " %s", hash + strspn(hash, " \t"));
        } else {
            const size_t len = strlen(old);
            if (len > 0 && old[len - 1] == '\r') snprintf(tail, tail_cap, "\r");
        }
    } else {
        if (time != LT_TIME_FACTS) snprintf(indent, sizeof indent, "  ");
        if (f->crlf) snprintf(tail, tail_cap, "\r");
    }
    const size_t n = strlen(indent) + strlen(body) + strlen(tail) + 1;
    char *text = malloc(n);
    if (text != NULL) snprintf(text, n, "%s%s%s", indent, body, tail);
    free(tail);
    return text;
}

static int is_blank_line(const LightTrackLine *ln)
{
    Words w;
    return !light_track_split(ln->text, &w) ? 0 : w.n == 0;
}

// the index a new line of `time` goes to (it is inserted there); *new_block is set when the time has no block yet
static int insert_at(const LightTrack *f, int time, int *new_block)
{
    *new_block = 0;
    int first_time = f->count;
    for (int i = 0; i < f->count; i++)
        if (f->lines[i].kind == K_TIME) { first_time = i; break; }
    int start = 0, end = first_time;
    if (time != LT_TIME_FACTS) {
        start = -1;
        for (int i = 0; i < f->count; i++)
            if (f->lines[i].kind == K_TIME && f->lines[i].time == time) start = i + 1;
        if (start < 0) { *new_block = 1; return f->count; }
        end = f->count;
        for (int i = start; i < f->count; i++)
            if (f->lines[i].kind == K_TIME) { end = i; break; }
    }
    int at = start;
    for (int i = start; i < end; i++)
        if (!is_blank_line(&f->lines[i])) at = i + 1;
    return at;
}

// Replaces the i-th line of the kind with `body`, or adds one (i = -1): all on a copy, which replaces the file only if the game's rules still hold.
static int change(LightTrack *f, int time, int kind, int i, const char *body, char *why, size_t cap)
{
    if (body == NULL) return light_track_fail(why, cap, "that value cannot be written in the file");
    LightTrack *work = clone(f);
    if (work == NULL) return light_track_fail(why, cap, "out of memory");
    int pos = -1;
    if (i >= 0) {
        pos = light_track_nth(work, time, kind, i);
        if (pos < 0) { light_track_free(work); free(work); return light_track_fail(why, cap, "there is no such line"); }
        char *text = dress(work, time, work->lines[pos].text, body);
        if (text == NULL) { light_track_free(work); free(work); return light_track_fail(why, cap, "out of memory"); }
        free(work->lines[pos].text);
        work->lines[pos].text = text;
    } else {
        int new_block;
        pos = insert_at(work, time, &new_block);
        char head[16];
        snprintf(head, sizeof head, "time %c", time >= 0 ? "ABCN"[time] : 'A');
        char *lines[3] = { NULL, NULL, NULL };
        const int extra = new_block ? 3 : 1;   // a blank line, `time X`, the line
        if (new_block) {
            lines[0] = dress(work, time, NULL, ""), lines[1] = dress(work, LT_TIME_FACTS, NULL, head);
            if (lines[0] != NULL && !work->crlf) lines[0][0] = '\0';
        }
        lines[extra - 1] = dress(work, time, NULL, body);
        int good = 1;
        for (int k = 0; k < extra; k++) good = good && lines[k] != NULL;
        for (int k = 0; good && k < extra; k++) good = light_track_push_line(work, "", 0);   // room: the new lines are moved into place below
        if (!good) {
            for (int k = 0; k < extra; k++) free(lines[k]);
            light_track_free(work);
            free(work);
            return light_track_fail(why, cap, "out of memory");
        }
        for (int k = 0; k < extra; k++) free(work->lines[work->count - 1 - k].text);
        for (int k = work->count - 1 - extra; k >= pos; k--) work->lines[k + extra] = work->lines[k];
        for (int k = 0; k < extra; k++) work->lines[pos + k] = (LightTrackLine){ lines[k], LT_OTHER, LT_TIME_FACTS, NULL };
        pos += extra - 1;
        if (pos + 1 >= work->count) work->final_newline = 1;
    }
    if (!light_track_classify(work)) { light_track_free(work); free(work); return light_track_fail(why, cap, "out of memory"); }
    // the line itself must be the kind asked, and no line may have become one the game refuses
    int ok = work->lines[pos].kind == kind && bad_count(work) <= bad_count(f);
    if (!ok) {
        char text[LT_WHY];
        const char *reason = work->lines[pos].kind == LT_BAD && work->lines[pos].why != NULL ? work->lines[pos].why : NULL;
        int line = pos + 1;
        for (int k = 0; reason == NULL && k < work->count; k++)
            if (work->lines[k].kind == LT_BAD && (k >= f->count || f->lines[k].kind != LT_BAD)) reason = work->lines[k].why, line = k + 1;
        snprintf(text, sizeof text, "line %d: %s", line, reason != NULL ? reason : "the game would refuse the file");
        light_track_free(work);
        free(work);
        return light_track_fail(why, cap, text);
    }
    light_track_free(f);
    *f = *work;
    free(work);
    return 1;
}

// a line that was added (i < 0) takes its place in the order of its kind
static int sorted(LightTrack *f, int time, int kind, int i, int ok)
{
    if (ok && i < 0) light_track_sort(f, time, kind);
    return ok;
}

static int kind_ok(int time, int facts)
{
    return facts ? time == LT_TIME_FACTS : time >= 0 && time < LT_TIMES;
}

int light_track_set_tunnel(LightTrack *f, int i, const LightTrackTunnel *v, char *why, size_t cap)
{
    char body[96];
    int n = snprintf(body, sizeof body, "tunnel %u %u%s", v->from, v->to, v->lit ? " lit" : "");
    if (!v->lit && v->has_gradient && n > 0 && (size_t)n < sizeof body) snprintf(body + n, sizeof body - (size_t)n, " gradient %d", v->gradient < 0 ? 0 : v->gradient > LT_MAX_GRADIENT ? LT_MAX_GRADIENT : v->gradient);   // a hall has no mouth to grade
    return sorted(f, LT_TIME_FACTS, LT_TUNNEL, i, change(f, LT_TIME_FACTS, LT_TUNNEL, i, body, why, cap));
}

int light_track_set_snow(LightTrack *f, int on, char *why, size_t cap)
{
    char body[16];
    snprintf(body, sizeof body, "snow %d", on != 0);
    return change(f, LT_TIME_FACTS, LT_SNOW, light_track_count(f, LT_TIME_FACTS, LT_SNOW) > 0 ? 0 : -1, body, why, cap);
}

int light_track_set_snow_map(LightTrack *f, int i, const LightTrackSnowMap *v, char *why, size_t cap)
{
    if (v->from >= LT_SNOW_SLOTS || v->to >= LT_SNOW_SLOTS) return light_track_fail(why, cap, "a texture slot is 0..143");
    char body[32];
    snprintf(body, sizeof body, "snow_map %u %u", v->from, v->to);
    return change(f, LT_TIME_FACTS, LT_SNOW_MAP, i, body, why, cap);
}

int light_track_set_gain(LightTrack *f, int i, const LightTrackGain *v, char *why, size_t cap)
{
    if (v->slot >= LT_SNOW_SLOTS || !(v->gain >= 1.0 && v->gain <= 8.0)) return light_track_fail(why, cap, "a texture slot is 0..143 and its gain 1..8");
    char body[48];
    snprintf(body, sizeof body, "texture_gain %u %.10g", v->slot, v->gain);
    return change(f, LT_TIME_FACTS, LT_GAIN, i, body, why, cap);
}

int light_track_set_painted(LightTrack *f, int i, const LightTrackPainted *v, char *why, size_t cap)
{
    if (v->from > v->to) return light_track_fail(why, cap, "a stretch runs from a node to a later one");
    char body[48];
    snprintf(body, sizeof body, "as_painted %u %u", v->from, v->to);
    return change(f, LT_TIME_FACTS, LT_PAINTED, i, body, why, cap);
}

static void put_real(char *body, size_t cap, double v, int has)
{
    if (has) snprintf(body + strlen(body), cap - strlen(body), " %.10g", v);
    else snprintf(body + strlen(body), cap - strlen(body), " -");
}

int light_track_set_sun(LightTrack *f, int time, const LightTrackSun *v, char *why, size_t cap)
{
    if (!kind_ok(time, 0)) return light_track_fail(why, cap, "no such time");
    char body[160] = "sun";
    put_real(body, sizeof body, v->azimuth, v->has_azimuth);
    put_real(body, sizeof body, v->elevation, v->has_elevation);
    put_real(body, sizeof body, v->shadow, v->has_shadow);
    if (v->has_reach) snprintf(body + strlen(body), sizeof body - strlen(body), " %.10g", v->reach);
    return change(f, time, LT_SUN, light_track_count(f, time, LT_SUN) > 0 ? 0 : -1, body, why, cap);
}

int light_track_set_look(LightTrack *f, int time, int i, const LightTrackLook *v, char *why, size_t cap)
{
    if (!kind_ok(time, 0)) return light_track_fail(why, cap, "no such time");
    char body[256] = "tunnel_look";
    if (v->has_nodes) snprintf(body + strlen(body), sizeof body - strlen(body), " %u %u", v->from, v->to);
    if (v->has_light) snprintf(body + strlen(body), sizeof body - strlen(body), " %.10g", v->light);
    if (v->has_colour) snprintf(body + strlen(body), sizeof body - strlen(body), " %s", v->colour);
    if (v->has_lamps) {
        snprintf(body + strlen(body), sizeof body - strlen(body), " lamps %.10g", v->lamps);
        if (v->has_lamp_colour) snprintf(body + strlen(body), sizeof body - strlen(body), " %s", v->lamp_colour);
    }
    if (v->has_reach) snprintf(body + strlen(body), sizeof body - strlen(body), " reach %.10g", v->reach);
    if (v->has_walls) snprintf(body + strlen(body), sizeof body - strlen(body), " walls %.10g", v->walls);
    return change(f, time, LT_LOOK, i, body, why, cap);
}

int light_track_set_lamp(LightTrack *f, int time, int i, const LightTrackLamp *v, char *why, size_t cap)
{
    if (!kind_ok(time, 0)) return light_track_fail(why, cap, "no such time");
    char body[96];
    snprintf(body, sizeof body, "lamp %u %u", v->node, v->percent);
    if (v->has_colour) snprintf(body + strlen(body), sizeof body - strlen(body), " %s", v->colour);
    if (v->has_radius) snprintf(body + strlen(body), sizeof body - strlen(body), " %u", v->radius);
    if (v->has_strip) {
        char strip[48];
        const char *t = (v->mask & LT_ALL_POINTS) == LT_ALL_POINTS ? "all" : light_track_strip_text(v->mask, strip, sizeof strip);
        if (t == NULL) return light_track_fail(why, cap, "a strip is left, right, road, all or a list of points (none picked is no strip)");
        snprintf(body + strlen(body), sizeof body - strlen(body), " %s", t);
    }
    return sorted(f, time, LT_LAMP, i, change(f, time, LT_LAMP, i, body, why, cap));
}

int light_track_set_brightness(LightTrack *f, int time, int i, const LightTrackBrightness *v, char *why, size_t cap)
{
    if (!kind_ok(time, 0)) return light_track_fail(why, cap, "no such time");
    char strip[48], body[96];
    const char *s = light_track_strip_text(v->mask, strip, sizeof strip);
    if (s == NULL) return light_track_fail(why, cap, "a strip is left, right, road, all or a list of points (none picked is no strip)");
    snprintf(body, sizeof body, "brightness %u %u %u%s%s", v->from, v->to, v->percent, s[0] != '\0' ? " " : "", s);
    return sorted(f, time, LT_BRIGHTNESS, i, change(f, time, LT_BRIGHTNESS, i, body, why, cap));
}

int light_track_set_tone(LightTrack *f, int time, int i, const LightTrackTone *v, char *why, size_t cap)
{
    if (!kind_ok(time, 0)) return light_track_fail(why, cap, "no such time");
    char strip[48], body[96];
    const char *s = light_track_strip_text(v->mask, strip, sizeof strip);
    if (s == NULL) return light_track_fail(why, cap, "a strip is left, right, road, all or a list of points (none picked is no strip)");
    if (strlen(v->colour) != 6 || !light_track_is_hex6(v->colour)) return light_track_fail(why, cap, "a tone's colour is six hex digits");
    snprintf(body, sizeof body, "tone %u %u%s%s %s:%u", v->from, v->to, s[0] != '\0' ? " " : "", s, v->colour, v->percent);
    return sorted(f, time, LT_TONE, i, change(f, time, LT_TONE, i, body, why, cap));
}

int light_track_set_rows(LightTrack *f, int time, int i, const LightTrackRows *v, char *why, size_t cap)
{
    if (!kind_ok(time, 0)) return light_track_fail(why, cap, "no such time");
    char body[160];
    snprintf(body, sizeof body, "rows %u %u", v->from, v->to);
    for (int p = 0; p < LT_POINTS; p++) snprintf(body + strlen(body), sizeof body - strlen(body), " %u", v->value[p]);
    return change(f, time, LT_ROWS, i, body, why, cap);
}

int light_track_sun_auto(int time, LightTrackSun *out)
{
    static const double AZIMUTH[LT_TIMES] = { 90.0, 180.0, 270.0, 0.0 }, HEIGHT[LT_TIMES] = { 15.0, 50.0, 12.0, 12.0 }, SHADOW[LT_TIMES] = { 55.0, 55.0, 55.0, 100.0 };
    if (time < 0 || time >= LT_TIMES) return 0;
    *out = (LightTrackSun){ 1, 1, 1, AZIMUTH[time], HEIGHT[time], SHADOW[time], 0, 0.0 };
    return 1;
}

// ---- order ------------------------------------------------------------------------------------------------------------------------------------------------------

typedef struct { unsigned from, to, mask; } SortKey;

static int sort_key(const LightTrack *f, int time, int kind, int i, SortKey *k)
{
    if (kind == LT_BRIGHTNESS) {
        LightTrackBrightness v;
        return light_track_get_brightness(f, time, i, &v) && (*k = (SortKey){ v.from, v.to, v.mask }, 1);
    }
    if (kind == LT_TONE) {
        LightTrackTone v;
        return light_track_get_tone(f, time, i, &v) && (*k = (SortKey){ v.from, v.to, v.mask }, 1);
    }
    if (kind == LT_LAMP) {
        LightTrackLamp v;
        return light_track_get_lamp(f, time, i, &v) && (*k = (SortKey){ v.node, v.node, 0 }, 1);
    }
    LightTrackTunnel v;
    return kind == LT_TUNNEL && light_track_get_tunnel(f, i, &v) && (*k = (SortKey){ v.from, v.to, 0 }, 1);
}

// whether the order of two lines of a kind changes what the game makes: a later brightness scales the points again (whole numbers, so not exactly alike in either order) where the two
// share a node and a point; a node has one tone, the last line's, so two tones that share a node matter whatever their points; lamps and tunnels do not depend on their order
static int order_matters(int kind, const SortKey *a, const SortKey *b)
{
    if (kind != LT_BRIGHTNESS && kind != LT_TONE) return 0;
    return a->from <= b->to && b->from <= a->to && (kind == LT_TONE || (a->mask & b->mask) != 0);
}

int light_track_sort(LightTrack *f, int time, int kind)
{
    if (kind != LT_BRIGHTNESS && kind != LT_TONE && kind != LT_LAMP && kind != LT_TUNNEL) return -1;
    if (kind == LT_TUNNEL) time = LT_TIME_FACTS;
    const int n = light_track_count(f, time, kind);
    if (n < 2) return 0;
    int *pos = malloc((size_t)n * sizeof *pos), *order = malloc((size_t)n * sizeof *order);
    SortKey *key = malloc((size_t)n * sizeof *key);
    LightTrackLine *lines = malloc((size_t)f->count * sizeof *lines);
    int moved = -1;
    if (pos == NULL || order == NULL || key == NULL || lines == NULL) goto done;
    for (int i = 0; i < n; i++) {
        pos[i] = light_track_nth(f, time, kind, i), order[i] = i;
        if (pos[i] < 0 || !sort_key(f, time, kind, i, &key[i])) goto done;
    }
    moved = 0;
    for (int a = 1; a < n; a++)   // stable: a line moves up past one with a later start, never past one it cannot change places with
        for (int b = a; b > 0 && key[order[b - 1]].from > key[order[b]].from && !order_matters(kind, &key[order[b - 1]], &key[order[b]]); b--) {
            const int t = order[b - 1];
            order[b - 1] = order[b], order[b] = t, moved++;
        }
    if (moved == 0) goto done;
    memcpy(lines, f->lines, (size_t)f->count * sizeof *lines);
    for (int i = 0; i < n; i++) f->lines[pos[i]] = lines[pos[order[i]]];
    if (!light_track_classify(f)) moved = -1;
done:
    free(pos), free(order), free(key), free(lines);
    return moved;
}

int light_track_remove(LightTrack *f, int time, int kind, int i, char *why, size_t cap)
{
    if (kind <= LT_OTHER || kind >= LT_OWNED) return light_track_fail(why, cap, "that line is not one the panel edits");
    LightTrack *work = clone(f);
    if (work == NULL) return light_track_fail(why, cap, "out of memory");
    const int pos = light_track_nth(work, time, kind, i);
    if (pos < 0) { light_track_free(work); free(work); return light_track_fail(why, cap, "there is no such line"); }
    free(work->lines[pos].text);
    for (int k = pos; k + 1 < work->count; k++) work->lines[k] = work->lines[k + 1];
    work->count--;
    if (!light_track_classify(work)) { light_track_free(work); free(work); return light_track_fail(why, cap, "out of memory"); }
    if (bad_count(work) > bad_count(f)) {
        const char *reason = NULL;
        int line = 0;
        for (int k = 0; reason == NULL && k < work->count; k++)
            if (work->lines[k].kind == LT_BAD && (k + (k >= pos) >= f->count || f->lines[k + (k >= pos)].kind != LT_BAD)) reason = work->lines[k].why, line = k + 1;
        char text[LT_WHY];
        snprintf(text, sizeof text, "line %d would stop being well-formed: %s", line, reason != NULL ? reason : "the game would refuse it");
        light_track_free(work);
        free(work);
        return light_track_fail(why, cap, text);
    }
    light_track_free(f);
    *f = *work;
    free(work);
    return 1;
}

void light_track_paint_offsets(const LightTrack *f, int time, unsigned nodes, int *out)
{
    memset(out, 0, (size_t)nodes * LT_POINTS * sizeof *out);
    for (int k = 0; k < f->count; k++) {
        Words w;
        LightTrackPaint v;
        if (f->lines[k].kind != LT_PAINT || f->lines[k].time != time || !light_track_split(f->lines[k].text, &w) || light_track_parse_paint(&w, f->nodes, &v) != NULL || v.node >= nodes) continue;
        memcpy(out + (size_t)v.node * LT_POINTS, v.value, sizeof v.value);
    }
}

static int painted(const LightTrackPaint *v)
{
    for (int p = 0; p < LT_POINTS; p++)
        if (v->value[p] != 0) return 1;
    return 0;
}

static char *paint_text(const LightTrack *f, int time, const char *old, const LightTrackPaint *v)
{
    char body[128];
    snprintf(body, sizeof body, "paint %u", v->node);
    for (int p = 0; p < LT_POINTS; p++) snprintf(body + strlen(body), sizeof body - strlen(body), " %d", v->value[p]);
    return dress(f, time, old, body);
}

/* all the nodes in one pass over the file: a stroke writes hundreds of lines, and a change() each would copy the file as many times */
int light_track_set_paint(LightTrack *f, int time, const LightTrackPaint *v, int n, char *why, size_t cap)
{
    if (!kind_ok(time, 0)) return light_track_fail(why, cap, "no such time");
    for (int i = 0; i < n; i++) {
        if (v[i].node >= f->nodes) return light_track_fail(why, cap, "the node of a paint line is inside the track");
        for (int p = 0; p < LT_POINTS; p++)
            if (v[i].value[p] < -255 || v[i].value[p] > 255) return light_track_fail(why, cap, "the offsets of a paint line are -255..255");
    }
    LightTrack *work = clone(f);
    int *wanted = malloc((size_t)f->nodes * sizeof *wanted);   /* the entry of v for a node, -1 none */
    int *line = malloc((size_t)f->nodes * sizeof *line);       /* the node's last paint line in the file, -1 none */
    LightTrackLine *lines = NULL;
    int ok = work != NULL && wanted != NULL && line != NULL;
    for (unsigned k = 0; ok && k < f->nodes; k++) wanted[k] = line[k] = -1;
    for (int i = 0; ok && i < n; i++) wanted[v[i].node] = i;
    for (int k = 0; ok && k < work->count; k++) {
        Words w;
        LightTrackPaint old;
        if (work->lines[k].kind != LT_PAINT || work->lines[k].time != time || !light_track_split(work->lines[k].text, &w) || light_track_parse_paint(&w, work->nodes, &old) != NULL) continue;
        line[old.node] = k;
    }
    int new_block = 0, at = ok ? insert_at(work, time, &new_block) : 0, added = 0, count = 0;
    for (int i = 0; ok && i < n; i++)
        if (wanted[v[i].node] == i && line[v[i].node] < 0 && painted(&v[i])) added++;
    new_block = new_block && added > 0;
    if (ok) ok = (lines = malloc((size_t)(work->count + added + 3) * sizeof *lines)) != NULL;
    for (int k = 0; ok && k <= work->count; k++) {
        if (k == at && added > 0) {
            if (new_block) {
                char head[16];
                snprintf(head, sizeof head, "time %c", "ABCN"[time]);
                char *blank = dress(work, time, NULL, ""), *title = dress(work, LT_TIME_FACTS, NULL, head);
                if (blank != NULL && !work->crlf) blank[0] = '\0';
                lines[count++] = (LightTrackLine){ blank, LT_OTHER, LT_TIME_FACTS, NULL };
                lines[count++] = (LightTrackLine){ title, LT_OTHER, LT_TIME_FACTS, NULL };
                ok = blank != NULL && title != NULL;
            }
            for (int i = 0; i < n; i++) {
                if (wanted[v[i].node] != i || line[v[i].node] >= 0 || !painted(&v[i])) continue;
                char *text = paint_text(work, time, NULL, &v[i]);
                lines[count++] = (LightTrackLine){ text, LT_OTHER, LT_TIME_FACTS, NULL };
                ok = ok && text != NULL;
            }
            if (at >= work->count) work->final_newline = 1;
        }
        if (k == work->count) break;
        LightTrackLine old = work->lines[k];
        work->lines[k].text = NULL;
        Words w;
        LightTrackPaint p;
        const int mine = old.kind == LT_PAINT && old.time == time && light_track_split(old.text, &w) && light_track_parse_paint(&w, work->nodes, &p) == NULL && wanted[p.node] >= 0;
        if (mine) {
            const LightTrackPaint *to = &v[wanted[p.node]];
            char *text = line[p.node] == k && painted(to) ? paint_text(work, time, old.text, to) : NULL;
            const int drop = line[p.node] != k || !painted(to);
            free(old.text);
            if (drop) continue;
            old.text = text;
            ok = ok && text != NULL;
        }
        lines[count++] = old;
    }
    if (ok) {
        free(work->lines);
        work->lines = lines, work->count = count, work->cap = work->count;
        lines = NULL;
        ok = light_track_classify(work) && bad_count(work) <= bad_count(f);
    }
    free(wanted), free(line);
    if (!ok) {
        if (lines != NULL) {
            for (int k = 0; k < count; k++) free(lines[k].text);
            free(lines);
        }
        if (work != NULL) light_track_free(work);
        free(work);
        return light_track_fail(why, cap, "the paint could not be written");
    }
    light_track_free(f);
    *f = *work;
    free(work);
    return 1;
}

const char *light_track_cell_format(double value)
{
    return fabs(value - floor(value + 0.5)) < 0.05 ? "%.0f" : "%.1f";
}
