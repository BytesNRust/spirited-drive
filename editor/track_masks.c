#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* track_masks.h: the masks of an original track's folder. */
#include "track_masks.h"

#include "track_mask_make_psd.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "game/race/track_mask.h"
#include "formats/png.h"
#include "formats/psd_mask.h"
#include "formats/psd_read.h"
#include "formats/psd_write.h"

#ifdef __APPLE__
#define MTIME(st) ((double)(st).st_mtimespec.tv_sec + (double)(st).st_mtimespec.tv_nsec * 1e-9)
#elif defined(_WIN32)   /* MinGW's struct stat has whole seconds only */
#define MTIME(st) ((double)(st).st_mtime)
#else
#define MTIME(st) ((double)(st).st_mtim.tv_sec + (double)(st).st_mtim.tv_nsec * 1e-9)
#endif

typedef struct { uint8_t *marks; uint32_t w, h; } Marks;

static void say(char *why, size_t cap, const char *fmt, const char *a)
{
    if (why != NULL && cap > 0) snprintf(why, cap, fmt, a);
}

static int is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int mtime_of(const char *path, double *out)
{
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    *out = MTIME(st);
    return 1;
}

static int writable(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && (st.st_mode & 0200) != 0;
}

static void set_writable(const char *path, int on)
{
    struct stat st;
    if (stat(path, &st) == 0) (void)chmod(path, on ? (st.st_mode & 0777) | 0200 : st.st_mode & 0555);
}

static uint8_t *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    rewind(f);
    uint8_t *b = n > 0 ? malloc((size_t)n) : NULL;
    if (b != NULL && fread(b, 1, (size_t)n, f) != (size_t)n) free(b), b = NULL;
    fclose(f);
    *len = b != NULL ? (size_t)n : 0;
    return b;
}

/* a mask PNG as marks, the game's reading (track_mask.h): red 128 or more and not transparent is reflective; red and green 128 or more with blue under 128 a lamp, green a lit area */
static int png_marks(const char *path, Marks *out)
{
    size_t len;
    uint8_t *bytes = slurp(path, &len);
    if (bytes == NULL) return 0;
    PngImage img;
    const PngResult r = png_read(bytes, len, &img);
    free(bytes);
    if (r != PNG_OK) return 0;
    const size_t n = (size_t)img.width * img.height;
    out->marks = malloc(n > 0 ? n : 1);
    if (out->marks == NULL) return png_free(img.pixels), 0;
    for (size_t i = 0; i < n; ++i) {
        uint8_t px[4];
        if (img.indexed) memcpy(px, img.palette + img.pixels[i] * 3, 3), px[3] = 255;
        else memcpy(px, img.pixels + i * 4, 4);
        out->marks[i] = px[3] == 0 ? TRACK_MASK_NONE : track_mask_green(px) ? TRACK_MASK_LIT : px[0] < 128 ? TRACK_MASK_NONE : track_mask_yellow(px) ? TRACK_MASK_LAMP : TRACK_MASK_REFLECTIVE;
    }
    out->w = img.width, out->h = img.height;
    png_free(img.pixels);
    return 1;
}

static void count_marks(const Marks *m, TrackMaskRow *r)
{
    r->reflective = r->lamps = r->lit = 0;
    for (size_t i = 0; i < (size_t)m->w * m->h; ++i)
        r->reflective += m->marks[i] == TRACK_MASK_REFLECTIVE, r->lamps += m->marks[i] == TRACK_MASK_LAMP, r->lit += m->marks[i] == TRACK_MASK_LIT;
}

/* the RGBA PNG's and the PSD mask layer's colour of a mark */
static const uint8_t *mark_colour(int v)
{
    static const uint8_t COLOUR[4][4] = { { 0, 0, 0, 0 }, { 255, 255, 255, 255 }, { 255, 255, 0, 255 }, { 0, 255, 0, 255 } };   /* TRACK_MASK_* order */
    return COLOUR[v & 3];
}

static int same(const Marks *a, const Marks *b)
{
    return a->w == b->w && a->h == b->h && memcmp(a->marks, b->marks, (size_t)a->w * a->h) == 0;
}

static int is_psd(const char *name)
{
    const size_t n = strlen(name);
    if (n < 5 || strcmp(name + n - 4, ".psd") != 0) return 0;
    for (size_t i = 0; i + 4 < n; ++i) if (name[i] == '.') return 0;   /* a backup or a hidden file */
    return 1;
}

static int is_png(const char *name)
{
    const size_t n = strlen(name);
    return n >= 5 && name[0] != '.' && strcmp(name + n - 4, ".png") == 0;
}

static int rank(const char *name) { return strncmp(name, "slot_", 5) == 0 ? 0 : 1; }

static int by_name(const void *a, const void *b)
{
    const TrackMaskRow *x = a, *y = b;
    return rank(x->name) != rank(y->name) ? rank(x->name) - rank(y->name) : strcmp(x->name, y->name);
}

static TrackMaskRow *row_for(TrackMasks *m, const char *name)
{
    for (int i = 0; i < m->count; ++i) if (strcmp(m->row[i].name, name) == 0) return &m->row[i];
    if (m->count >= TM_MAX || strlen(name) >= TRACK_TEX_NAME) return NULL;
    TrackMaskRow *r = &m->row[m->count++];
    memset(r, 0, sizeof *r);
    snprintf(r->name, sizeof r->name, "%s", name);
    return r;
}

/* NAME.png's colour file: NAME_color.png */
static void colour_path(const char *png, char *out, size_t cap) { snprintf(out, cap, "%.*s_color.png", (int)strlen(png) - 4, png); }

static int is_colour_png(const char *file)
{
    const size_t n = strlen(file);
    return n > 10 && strcmp(file + n - 10, "_color.png") == 0;
}

/* a colour file as RGBA, NULL when it is not there or does not read */
static uint8_t *png_colour(const char *path, uint32_t *w, uint32_t *h)
{
    size_t len;
    uint8_t *bytes = slurp(path, &len);
    PngImage img;
    const int read = bytes != NULL && png_read(bytes, len, &img) == PNG_OK;
    free(bytes);
    if (!read) return NULL;
    const size_t n = (size_t)img.width * img.height;
    uint8_t *out = malloc(n > 0 ? n * 4 : 1);
    for (size_t i = 0; out != NULL && i < n; ++i) {
        if (img.indexed) memcpy(out + i * 4, img.palette + img.pixels[i] * 3, 3), out[i * 4 + 3] = 255;
        else memcpy(out + i * 4, img.pixels + i * 4, 4);
    }
    *w = img.width, *h = img.height;
    png_free(img.pixels);
    return out;
}

/* the PSD's colour layer where it marks a lit area or a lamp, the rest clear; NULL when that leaves nothing */
static uint8_t *psd_colour(const char *psd, const Marks *m)
{
    uint32_t w = 0, h = 0;
    uint8_t *const c = psd_track_color(psd, &w, &h);
    int any = 0;
    for (size_t i = 0; c != NULL && w == m->w && h == m->h && i < (size_t)w * h; ++i) {
        if ((m->marks[i] == TRACK_MASK_LIT || m->marks[i] == TRACK_MASK_LAMP) && c[i * 4 + 3] != 0) any = 1;
        else memset(c + i * 4, 0, 4);
    }
    if (!any) return free(c), NULL;
    return c;
}

/* whether the colour file beside `png` is what the PSD says (none when its colour layer says nothing) */
static int same_colour(const char *psd, const char *png, const Marks *m)
{
    char path[1140];
    colour_path(png, path, sizeof path);
    uint32_t w = 0, h = 0;
    uint8_t *const want = psd_colour(psd, m), *const have = png_colour(path, &w, &h);
    const int same = want == NULL ? have == NULL : have != NULL && w == m->w && h == m->h && memcmp(want, have, (size_t)w * h * 4) == 0;
    free(want), free(have);
    return same;
}

static void collect(const char *dir, int psd, TrackMasks *m)
{
    DIR *d = opendir(dir);
    for (struct dirent *e = d != NULL ? readdir(d) : NULL; e != NULL; e = readdir(d)) {
        if (psd ? !is_psd(e->d_name) : !is_png(e->d_name) || is_colour_png(e->d_name)) continue;
        char name[TRACK_TEX_NAME + 8];
        snprintf(name, sizeof name, "%.*s", (int)strlen(e->d_name) - 4, e->d_name);
        TrackMaskRow *r = row_for(m, name);
        if (r != NULL && psd) r->has_psd = 1;
        else if (r != NULL) r->has_png = 1;
    }
    if (d != NULL) closedir(d);
}

static void paths(const char *dir, const char *name, char *psd, char *png, size_t cap)
{
    char src[1024], gen[1024];
    track_masks_folders(dir, src, gen, sizeof src);
    snprintf(psd, cap, "%s/%s.psd", src, name);
    snprintf(png, cap, "%s/%s.png", gen, name);
}

enum { COLOURS_COUNTED = 64 };   /* the game tells that many apart (lit_areas.h: LIT_EXTRA) */

/* adds the colours of `r`'s lit texels, from the PSD's colour layer or the PNG's colour file, to `seen` (RGB 5-5-5 each) */
static void count_colours(const char *dir, const TrackMaskRow *r, uint16_t seen[COLOURS_COUNTED], int *n)
{
    if (r->lit == 0) return;
    char psd[1100], png[1100], colour[1140];
    paths(dir, r->name, psd, png, sizeof psd);
    colour_path(png, colour, sizeof colour);
    uint32_t w = 0, h = 0;
    uint8_t *const rgba = r->has_psd ? psd_track_color(psd, &w, &h) : png_colour(colour, &w, &h);
    Marks m = { NULL, 0, 0 };
    char why[TM_NOTE];
    int lamp = 0;
    const int marked = rgba != NULL && (r->has_psd ? psd_track_mask(psd, &m.marks, &lamp, &m.w, &m.h, why, sizeof why) : png_marks(png, &m));
    for (size_t i = 0; marked && m.w == w && m.h == h && i < (size_t)w * h; ++i) {
        if (m.marks[i] != TRACK_MASK_LIT || rgba[i * 4 + 3] == 0) continue;
        const uint16_t c = (uint16_t)((rgba[i * 4] >> 3) << 10 | (rgba[i * 4 + 1] >> 3) << 5 | (rgba[i * 4 + 2] >> 3));
        int have = 0;
        for (int k = 0; k < *n && !have; ++k) have = seen[k] == c;
        if (!have && *n < COLOURS_COUNTED) seen[(*n)++] = c;
    }
    free(rgba), free(m.marks);
}

static void judge(const char *dir, TrackMaskRow *r)
{
    char psd[1100], png[1100], why[TM_NOTE] = "";
    paths(dir, r->name, psd, png, sizeof psd);
    Marks from_psd = { NULL, 0, 0 }, from_png = { NULL, 0, 0 };
    const int png_ok = r->has_png && png_marks(png, &from_png);
    if (!r->has_psd) {
        r->state = TM_PNG_SOURCE;
        if (png_ok) count_marks(&from_png, r), r->width = r->width != 0 ? r->width : (int)from_png.w, r->height = r->height != 0 ? r->height : (int)from_png.h;
        else snprintf(r->note, sizeof r->note, "the PNG does not read");
        free(from_png.marks);
        return;
    }
    int lamp = 0;
    if (!psd_track_mask(psd, &from_psd.marks, &lamp, &from_psd.w, &from_psd.h, why, sizeof why)) {
        r->state = TM_BAD;
        snprintf(r->note, sizeof r->note, "%s", why);
        free(from_png.marks);
        return;
    }
    if (r->width == 0) r->width = (int)from_psd.w, r->height = (int)from_psd.h;
    count_marks(&from_psd, r);
    double tp = 0, tg = 0;
    mtime_of(psd, &tp), mtime_of(png, &tg);
    const int painted = png_ok && writable(png) && tg > tp;   /* by hand, after the PSD was saved: Studio's own are read-only */
    if (psd_track_marks_count(from_psd.marks, (size_t)from_psd.w * from_psd.h) == 0)
        r->state = !r->has_png ? TM_EMPTY : !writable(png) ? TM_STALE : painted ? TM_CARRY : TM_EMPTY;
    else if (!r->has_png) r->state = TM_NEW;
    else if (png_ok && same(&from_psd, &from_png)) {
        char colour[1140];
        double tc = 0;
        colour_path(png, colour, sizeof colour);
        mtime_of(colour, &tc);
        r->state = same_colour(psd, png, &from_psd) ? TM_OK : writable(colour) && tc > tp ? TM_CARRY : TM_STALE;
    } else r->state = painted ? TM_CARRY : TM_STALE;
    if (r->state == TM_CARRY) count_marks(&from_png, r);   // what was painted: what the game uses until it is carried
    free(from_psd.marks), free(from_png.marks);
}

int track_masks_scan(const char *dir, const TrackTexInfo *tex, int tex_count, TrackMasks *out, char *why, size_t why_cap)
{
    char src[1100], gen[1100];
    memset(out, 0, sizeof *out);
    track_masks_folders(dir, src, gen, sizeof src);
    if (!is_dir(src) && !is_dir(gen) && (tex == NULL || tex_count <= 0)) return say(why, why_cap, "%s has no art-source/masks or art-generated/track_masks", dir), 0;
    collect(src, 1, out);
    collect(gen, 0, out);
    qsort(out->row, (size_t)out->count, sizeof out->row[0], by_name);
    uint16_t colours[COLOURS_COUNTED];
    for (int i = 0; i < out->count; ++i) {
        TrackMaskRow *r = &out->row[i];
        for (int t = 0; tex != NULL && t < tex_count; ++t)
            if (strcmp(tex[t].name, r->name) == 0) r->width = tex[t].width, r->height = tex[t].height;
        judge(dir, r);
        count_colours(dir, r, colours, &out->lit_colours);
        out->to_make += r->state == TM_NEW || r->state == TM_STALE || r->state == TM_CARRY;
    }
    for (int t = 0; tex != NULL && t < tex_count; ++t) {   /* the textures that have no mask: a row each, so the table lists the whole track */
        int have = 0;
        for (int i = 0; i < out->count && !have; ++i) have = strcmp(out->row[i].name, tex[t].name) == 0;
        TrackMaskRow *r = have ? NULL : row_for(out, tex[t].name);
        if (r == NULL) continue;
        r->state = TM_NONE, r->width = tex[t].width, r->height = tex[t].height;
    }
    qsort(out->row, (size_t)out->count, sizeof out->row[0], by_name);
    return 1;
}

/* art-generated of an original track's folder, "" for a whole track's kit, whose masks folder is not locked */
static void generated_root(const char *dir, char *out, size_t cap)
{
    char src[1100], gen[1100], own[1100];
    track_masks_folders(dir, src, gen, sizeof src);
    snprintf(own, sizeof own, "%s/art-generated/track_masks", dir);
    if (strcmp(gen, own) == 0) snprintf(out, cap, "%s/art-generated", dir);
    else out[0] = '\0';
}

static const char NOTE[] = "What is in this folder is made by TNFS Studio from the PSDs in art-source/masks and is written again from them: it is read-only.\n"
                           "Paint the \"mask\" layer of a PSD there instead.\n";

void track_masks_lock(const char *dir, const TrackMasks *rows)
{
    char root[1100], note[1130];
    generated_root(dir, root, sizeof root);
    if (root[0] == '\0') return;
    int any = 0;
    for (int i = 0; i < rows->count; ++i) {
        char psd[1100], png[1100];
        if (rows->row[i].state != TM_OK) continue;
        paths(dir, rows->row[i].name, psd, png, sizeof psd);
        set_writable(png, 0);
        char colour[1140];
        colour_path(png, colour, sizeof colour);
        set_writable(colour, 0);
        any = 1;
    }
    snprintf(note, sizeof note, "%s/README.txt", root);
    if (!any || access(note, F_OK) == 0) return;
    FILE *f = fopen(note, "wb");
    if (f != NULL) fputs(NOTE, f), fclose(f);
}

/* `data` written beside `path` and renamed over it whole */
static int put_file(const char *path, const uint8_t *data, size_t len)
{
    char part[1160];
    snprintf(part, sizeof part, "%s.part", path);
    FILE *f = fopen(part, "wb");
    const int ok = f != NULL && fwrite(data, 1, len, f) == len;
    if (f != NULL) fclose(f);
    set_writable(path, 1);   /* a read-only file cannot be renamed over on Windows */
    if (!ok || rename(part, path) != 0) return remove(part), 0;
    return 1;
}

/* the PNG of one PSD's marks, written beside its name and renamed whole; grey without lamps or lit areas, RGBA with them */
static int write_png(const char *dir, const char *name, char *why, size_t cap)
{
    char psd[1100], png[1100], colour[1140], text[TM_NOTE] = "";
    paths(dir, name, psd, png, sizeof psd);
    Marks m = { NULL, 0, 0 };
    int lamp = 0;
    if (!psd_track_mask(psd, &m.marks, &lamp, &m.w, &m.h, text, sizeof text)) return say(why, cap, "%s", text), 0;
    if (psd_track_marks_count(m.marks, (size_t)m.w * m.h) == 0) return free(m.marks), say(why, cap, "%s: nothing is painted in the PSD's mask layer", name), 0;
    const size_t n = (size_t)m.w * m.h;
    uint8_t *px = malloc(n * (lamp ? 4 : 1)), *out = NULL;
    size_t len = 0;
    if (px == NULL) return free(m.marks), say(why, cap, "%s: out of memory", name), 0;
    for (size_t i = 0; i < n; ++i) {
        const int v = m.marks[i];
        if (lamp) {
            memcpy(px + i * 4, mark_colour(v), 4);
        } else {
            px[i] = v != TRACK_MASK_NONE ? 255 : 0;
        }
    }
    const PngResult r = lamp ? png_write_rgba(px, m.w, m.h, &out, &len) : png_write_grey(px, m.w, m.h, &out, &len);
    free(px);
    uint8_t *const night = psd_colour(psd, &m), *night_png = NULL;
    size_t night_len = 0;
    const int night_bad = night != NULL && png_write_rgba(night, m.w, m.h, &night_png, &night_len) != PNG_OK;
    free(night), free(m.marks);
    if (r != PNG_OK || night_bad) return png_free(out), png_free(night_png), say(why, cap, "%s: cannot encode the PNG", name), 0;
    char src[1100], folder[1100];
    track_masks_folders(dir, src, folder, sizeof folder);
    char *cut = strrchr(folder, '/');   /* art-generated first, where there is one (a kit's stage is there already) */
    *cut = '\0';
    mkdir(folder, 0777);
    *cut = '/';
    mkdir(folder, 0777);
    colour_path(png, colour, sizeof colour);
    int ok = put_file(png, out, len);
    if (ok && night_png != NULL) ok = put_file(colour, night_png, night_len);
    else if (ok) set_writable(colour, 1), remove(colour);   /* the layer is gone or says nothing */
    png_free(out), png_free(night_png);
    if (!ok) return say(why, cap, "cannot write %s", png), 0;
    char root[1100];
    generated_root(dir, root, sizeof root);
    if (root[0] != '\0') set_writable(png, 0), set_writable(colour, 0);
    return 1;
}

/* the PSD's texture layer, under either of its names, over its whole canvas (w x h x 4, malloc'd); NULL when it has none. `*name` gets the name it has. */
static uint8_t *texture_layer(const uint8_t *bytes, size_t len, int *w, int *h, const char **name)
{
    static const char *const want[] = { TRACK_MASK_TEXTURE_LAYER, TRACK_MASK_REFERENCE_LAYER };
    PsdFile psd;
    char why[TM_NOTE];
    if (!psd_parse(bytes, len, want, 2, &psd, why, sizeof why)) return NULL;
    const PsdLayer *l = psd_find_layer(&psd, want, 2);
    if (l != NULL) *name = want[psd_find_layer(&psd, want + 1, 1) == l];
    uint8_t *out = l != NULL && l->rgba != NULL ? calloc((size_t)psd.width * psd.height, 4) : NULL;
    if (out != NULL) {
        *w = (int)psd.width, *h = (int)psd.height;
        for (int y = l->top < 0 ? 0 : l->top; y < l->bottom && y < *h; ++y)
            for (int x = l->left < 0 ? 0 : l->left; x < l->right && x < *w; ++x)
                memcpy(out + ((size_t)y * (size_t)*w + (size_t)x) * 4, l->rgba + ((size_t)(y - l->top) * (size_t)(l->right - l->left) + (size_t)(x - l->left)) * 4, 4);
    }
    psd_free(&psd);
    return out;
}

uint8_t *track_mask_psd_marked(const uint8_t *rgba, int w, int h, const uint8_t *marks, const uint8_t *colour, uint32_t mw, uint32_t mh, const char *layer, size_t *len)
{
    uint8_t *mask = w > 0 && h > 0 ? calloc((size_t)w * (size_t)h, 4) : NULL;
    if (mask == NULL) return NULL;
    for (int y = 0; marks != NULL && y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const unsigned char v = marks[((size_t)y * mh / (size_t)h) * mw + (size_t)x * mw / (size_t)w];
            memcpy(mask + ((size_t)y * (size_t)w + (size_t)x) * 4, mark_colour(v), 4);
        }
    uint8_t *night = colour != NULL && w > 0 && h > 0 ? calloc((size_t)w * (size_t)h, 4) : NULL;
    for (int y = 0; night != NULL && y < h; ++y)
        for (int x = 0; x < w; ++x)
            memcpy(night + ((size_t)y * (size_t)w + (size_t)x) * 4, colour + (((size_t)y * mh / (size_t)h) * mw + (size_t)x * mw / (size_t)w) * 4, 4);
    /* the texture's layer keeps its see-through texels (psd_write_masked would write it opaque); "color", when there is one, between it and the mask */
    PsdOutLayer layers[3] = { { layer, rgba, 1, 255, 0 } };
    int n = 1;
    if (night != NULL) layers[n++] = (PsdOutLayer){ "color", night, 1, 255, 0 };
    layers[n++] = (PsdOutLayer){ "mask", mask, 1, 128, 0 };
    uint8_t *const bytes = psd_write(layers, n, w, h, len);
    free(mask), free(night);
    return bytes;
}

uint8_t *track_mask_old_marks(const char *old_psd, const char *png, uint32_t *w, uint32_t *h)
{
    Marks from_psd = { NULL, 0, 0 }, from_png = { NULL, 0, 0 };
    char why[TM_NOTE] = "";
    int lamp = 0;
    if (!psd_track_mask(old_psd, &from_psd.marks, &lamp, &from_psd.w, &from_psd.h, why, sizeof why) || psd_track_marks_count(from_psd.marks, (size_t)from_psd.w * from_psd.h) == 0)
        free(from_psd.marks), from_psd.marks = NULL;
    double tp = 0, tg = 0;
    mtime_of(old_psd, &tp), mtime_of(png, &tg);
    const int painted = writable(png) && tg > tp;
    Marks use = from_psd;
    if ((from_psd.marks == NULL || painted) && png_marks(png, &from_png)) free(from_psd.marks), use = from_png;
    *w = use.w, *h = use.h;
    return use.marks;
}

int track_masks_carry(const char *dir, const char *name, const uint8_t *tex_rgba, int w, int h, int reference, char *why, size_t why_cap)
{
    char psd[1100], png[1100], part[1130], kept[1140];
    paths(dir, name, psd, png, sizeof psd);
    Marks m = { NULL, 0, 0 };
    if (!png_marks(png, &m)) return say(why, why_cap, "%s.png does not read", name), 0;
    size_t old_len = 0;
    const char *layer = reference ? TRACK_MASK_REFERENCE_LAYER : TRACK_MASK_TEXTURE_LAYER;   /* a PSD that is there keeps the name its layer has */
    uint8_t *old = slurp(psd, &old_len), *own = old != NULL ? texture_layer(old, old_len, &w, &h, &layer) : NULL;
    const int had = old != NULL;
    free(old);
    const uint8_t *base = own != NULL ? own : tex_rgba;
    size_t len = 0;
    char colour[1140];
    colour_path(png, colour, sizeof colour);
    uint32_t cw = 0, ch = 0;
    uint8_t *night = png_colour(colour, &cw, &ch);   /* the file's, else the PSD's own */
    if (night == NULL && had) night = psd_track_color(psd, &cw, &ch);
    uint8_t *bytes = base != NULL ? track_mask_psd_marked(base, w, h, m.marks, cw == m.w && ch == m.h ? night : NULL, m.w, m.h, layer, &len) : NULL;
    free(own), free(night), free(m.marks);
    if (bytes == NULL) return say(why, why_cap, "%s: there is no texture to make its PSD from", name), 0;
    char src[1100], gen[1100];
    track_masks_folders(dir, src, gen, sizeof src);
    char *cut = strrchr(src, '/');   /* art-source first, where there is one */
    *cut = '\0';
    mkdir(src, 0777);
    *cut = '/';
    mkdir(src, 0777);
    snprintf(part, sizeof part, "%s/.%s.psd.part", src, name);
    snprintf(kept, sizeof kept, "%s/%s.before-masks.psd", src, name);
    for (int i = 2; access(kept, F_OK) == 0 && i < 100; ++i) snprintf(kept, sizeof kept, "%s/%s.before-masks-%d.psd", src, name, i);
    FILE *f = fopen(part, "wb");
    int ok = f != NULL && fwrite(bytes, 1, len, f) == len;
    if (f != NULL) ok = fclose(f) == 0 && ok;
    free(bytes);
    if (ok && had) ok = access(kept, F_OK) != 0 && rename(psd, kept) == 0;
    if (ok && rename(part, psd) != 0) ok = 0, (void)(had && rename(kept, psd));
    if (!ok) return remove(part), say(why, why_cap, "cannot write %s", psd), 0;
    return write_png(dir, name, why, why_cap);
}

double track_masks_newest_psd(const char *dir)
{
    char src[1100];
    double newest = 0;
    char gen[1100];
    track_masks_folders(dir, src, gen, sizeof src);
    DIR *d = opendir(src);
    for (struct dirent *e = d != NULL ? readdir(d) : NULL; e != NULL; e = readdir(d)) {
        double t = 0;
        char path[1500];
        if (!is_psd(e->d_name)) continue;
        snprintf(path, sizeof path, "%s/%s", src, e->d_name);
        if (mtime_of(path, &t) && t > newest) newest = t;
    }
    if (d != NULL) closedir(d);
    return newest;
}

int track_masks_generate(const char *dir, const TrackMasks *rows, int *written, char *why, size_t why_cap)
{
    *written = 0;
    for (int i = 0; i < rows->count; ++i) {
        const TrackMaskRow *r = &rows->row[i];
        if (r->state == TM_CARRY) {
            char why_not[TM_NOTE];
            *written += track_masks_carry(dir, r->name, NULL, 0, 0, 0, why_not, sizeof why_not);   /* one that cannot be carried stays as it is */
            continue;
        }
        if (r->state != TM_NEW && r->state != TM_STALE) continue;
        char psd[1100], png[1100];
        paths(dir, r->name, psd, png, sizeof psd);
        Marks m = { NULL, 0, 0 };
        int lamp = 0;
        char text[TM_NOTE];
        const int emptied = psd_track_mask(psd, &m.marks, &lamp, &m.w, &m.h, text, sizeof text) && psd_track_marks_count(m.marks, (size_t)m.w * m.h) == 0;
        free(m.marks);
        if (emptied) {
            set_writable(png, 1);
            if (remove(png) != 0) return say(why, why_cap, "cannot remove %s", png), 0;
        } else if (!write_png(dir, r->name, why, why_cap)) return 0;
        ++*written;
    }
    TrackMasks *after = malloc(sizeof *after);   /* big: not on the stack */
    char why_scan[TM_NOTE];
    if (after != NULL && track_masks_scan(dir, NULL, 0, after, why_scan, sizeof why_scan)) track_masks_lock(dir, after);
    free(after);
    return 1;
}

int track_masks_regenerate(const char *dir, const char *name, char *why, size_t why_cap)
{
    char psd[1100], png[1100];
    paths(dir, name, psd, png, sizeof psd);
    struct stat st;
    if (stat(psd, &st) != 0) return say(why, why_cap, "%s has no PSD to make it from", name), 0;
    return write_png(dir, name, why, why_cap);
}

int track_masks_load(const char *dir, const char *name, unsigned char **marks, unsigned *w, unsigned *h)
{
    char psd[1100], png[1100];
    paths(dir, name, psd, png, sizeof psd);
    Marks m = { NULL, 0, 0 };
    if (!png_marks(png, &m)) return 0;
    *marks = m.marks, *w = m.w, *h = m.h;
    return 1;
}

static int is_mask_item(const OriginalPublishItem *it) { return strncmp(it->file, "track_masks/", 12) == 0; }

int track_masks_publish_plan(const char *dir, const char *data_dir, const char *stem, OriginalPublish *plan, char *why, size_t why_cap)
{
    char gen[1100];
    snprintf(gen, sizeof gen, "%s/art-generated/track_masks", dir);
    return track_masks_plan_from(gen, data_dir, stem, plan, why, why_cap);
}

int track_masks_plan_from(const char *gen, const char *data_dir, const char *stem, OriginalPublish *plan, char *why, size_t why_cap)
{
    DIR *d = opendir(gen);
    if (d == NULL) return 1;   /* no masks: nothing to publish */
    for (struct dirent *e = readdir(d); e != NULL; e = readdir(d)) {
        if (!is_png(e->d_name)) continue;
        if (plan->count >= OT_PUBLISH_MAX) return closedir(d), say(why, why_cap, "%s: too many masks to publish", stem), 0;
        OriginalPublishItem *it = &plan->item[plan->count];
        memset(it, 0, sizeof *it);
        snprintf(it->file, sizeof it->file, "track_masks/%s/%s", stem, e->d_name);
        char mine[1200], theirs[1200];
        snprintf(mine, sizeof mine, "%s/%s", gen, e->d_name);
        snprintf(theirs, sizeof theirs, "%s/%s", data_dir, it->file);
        Marks a = { NULL, 0, 0 }, b = { NULL, 0, 0 };
        if (!png_marks(mine, &a)) { closedir(d); return say(why, why_cap, "%s does not read as a PNG", mine), 0; }
        if (!png_marks(theirs, &b)) it->state = OT_NEW, ++plan->added;
        else if (same(&a, &b)) it->state = OT_SAME, ++plan->same;
        else {
            it->state = OT_CHANGED, ++plan->changed;
            if (a.w != b.w || a.h != b.h) {
                it->lines_added = it->lines_removed = -1;   // another size: texels cannot be matched, the text says so
            } else {
                for (size_t i = 0; i < (size_t)a.w * a.h; ++i) {
                    if (a.marks[i] == b.marks[i]) continue;   // a texel that changes class (reflective to lamp) counts as the old mark lost and the new one gained
                    it->lines_added += a.marks[i] != TRACK_MASK_NONE;
                    it->lines_removed += b.marks[i] != TRACK_MASK_NONE;
                }
            }
        }
        free(a.marks), free(b.marks);
        ++plan->count;
    }
    closedir(d);
    return 1;
}

int track_masks_publish(const char *dir, const char *data_dir, const OriginalPublish *plan, int *written, char *why, size_t why_cap)
{
    char gen[1100];
    snprintf(gen, sizeof gen, "%s/art-generated/track_masks", dir);
    return track_masks_publish_from(gen, data_dir, plan, written, why, why_cap);
}

int track_masks_publish_from(const char *gen, const char *data_dir, const OriginalPublish *plan, int *written, char *why, size_t why_cap)
{
    for (int i = 0; i < plan->count; ++i) {
        const OriginalPublishItem *it = &plan->item[i];
        if (!is_mask_item(it) || it->state == OT_SAME) continue;
        char mine[1200], theirs[1200], folder[1200];
        snprintf(mine, sizeof mine, "%s/%s", gen, strrchr(it->file, '/') + 1);
        snprintf(theirs, sizeof theirs, "%s/%s", data_dir, it->file);
        snprintf(folder, sizeof folder, "%s/track_masks", data_dir);
        mkdir(folder, 0777);
        snprintf(folder, sizeof folder, "%s/%.*s", data_dir, (int)(strrchr(it->file, '/') - it->file), it->file);
        mkdir(folder, 0777);
        size_t len;
        uint8_t *b = slurp(mine, &len);
        FILE *f = b != NULL ? fopen(theirs, "wb") : NULL;
        const int ok = f != NULL && fwrite(b, 1, len, f) == len;
        if (f != NULL) fclose(f);
        free(b);
        if (!ok) return say(why, why_cap, "cannot write %s into the game's data", it->file), 0;
        ++*written;
    }
    return 1;
}

const char *track_mask_state_text(TrackMaskState s)
{
    switch (s) {
    case TM_OK: return "ok";
    case TM_NEW: return "new";
    case TM_STALE: return "stale";
    case TM_CARRY: return "painted in the PNG";
    case TM_PNG_SOURCE: return "PNG is the source";
    case TM_EMPTY: return "no mask painted in the PSD";
    case TM_BAD: return "unreadable PSD";
    case TM_NONE: return "no mask";
    }
    return "";
}
