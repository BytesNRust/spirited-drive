#include "game/race/tv_label.h"

#include <string.h>

/* an 8-bit shape: type, the size at +4 and +6, the pixels from +16 */
enum { SHAPE_WIDTH = 4, SHAPE_HEIGHT = 6, SHAPE_PIXELS = 16 };
/* the original's words: where their letters stand, the grain right of the shortest, and how far ours may reach */
enum { LEFT = 3, TOP = 8, LETTER_H = 8, LETTER_MOST = 10, SPACE = 5, GRAIN_W = 24, RIGHT_EDGE = 3 };

/* the original's view words, by their place in the art: IN-CAR is not read */
enum { WORD_BUMPER = 1, WORD_TAIL, WORD_HELI, WORD_SKY, WORD_CHASE, WORDS, TEMPLATE = WORD_TAIL, SEGMENT_MOST = 12 };

/* the runs of letter columns each word has; TAIL's T and A touch */
static const int SEGMENTS[WORDS] = { 0, 6, 3, 4, 3, 5 };

static const struct {
    char letter;
    uint8_t word, segment, width;   /* width 0: the whole run */
} SOURCES[] = {
    { 'A', WORD_CHASE, 2, 0 }, { 'C', WORD_CHASE, 0, 0 },  { 'E', WORD_HELI, 1, 0 },   { 'H', WORD_HELI, 0, 0 },
    { 'I', WORD_HELI, 3, 0 },  { 'L', WORD_HELI, 2, 0 },   { 'P', WORD_BUMPER, 3, 0 }, { 'R', WORD_BUMPER, 5, 0 },
    { 'S', WORD_SKY, 0, 0 },   { 'T', WORD_TAIL, 0, 9 },   { 'U', WORD_BUMPER, 1, 0 },
};

/* the letters no view word has: '#' the words' core ink, '+' their soft one */
static const struct {
    char letter;
    const char *row[LETTER_H];
} DRAWN[] = {
    { 'N', { "##+   +##", "###+  +##", "####+ +##", "##+#+ +##", "##++#++##", "##+ +####", "##+  +###", "##+   +##" } },
    { 'V', { "##+   +##", "##+   +##", "+##   ##+", " ##+ +## ", " +## ##+ ", "  ##+##  ", "  +###+  ", "   +#+   " } },
    { 'X', { "##+   +##", "+##+ +##+", " +##+##+ ", "  +###+  ", "  +###+  ", " +##+##+ ", "+##+ +##+", "##+   +##" } },
};

typedef struct {
    uint8_t width;
    uint8_t ink[LETTER_H][LETTER_MOST];   /* 0: the grain shows */
} Glyph;

typedef struct {
    int width, height;
    const uint8_t *pixels;
    uint8_t grain[256];   /* the values above the letters: the button's face, not ink */
} Word;

static int word_of(Word *w, const uint8_t *shape)
{
    if (shape == NULL) return 0;
    w->width = shape[SHAPE_WIDTH] | shape[SHAPE_WIDTH + 1] << 8, w->height = shape[SHAPE_HEIGHT] | shape[SHAPE_HEIGHT + 1] << 8;
    if (w->width < GRAIN_W || w->height < TOP + LETTER_H) return 0;
    w->pixels = shape + SHAPE_PIXELS;
    memset(w->grain, 0, sizeof w->grain);
    for (int i = 0; i < TOP * w->width; i++) w->grain[w->pixels[i]] = 1;
    return 1;
}

static int inked(const Word *w, int x)
{
    for (int y = TOP; y < TOP + LETTER_H; y++)
        if (!w->grain[w->pixels[y * w->width + x]]) return 1;
    return 0;
}

/* the letter cut from its word; 0 when the word is not laid out as expected (another edition's) */
static int cut(Glyph *g, const uint8_t *const *words, int which, int segment, int width)
{
    Word w;
    if (!word_of(&w, words[which])) return 0;
    int start[SEGMENT_MOST], end[SEGMENT_MOST], n = 0;
    for (int x = 0; x < w.width; x++) {
        if (!inked(&w, x)) continue;
        if (n == 0 || end[n - 1] != x) {
            if (n == SEGMENT_MOST) return 0;
            start[n++] = x;
        }
        end[n - 1] = x + 1;
    }
    if (n != SEGMENTS[which]) return 0;
    const int run = end[segment] - start[segment];
    if (width == 0) width = run;
    if (width > run || width > LETTER_MOST) return 0;
    memset(g, 0, sizeof *g);
    g->width = (uint8_t)width;
    for (int y = 0; y < LETTER_H; y++)
        for (int x = 0; x < width; x++) {
            const uint8_t p = w.pixels[(TOP + y) * w.width + start[segment] + x];
            g->ink[y][x] = w.grain[p] ? 0 : p;
        }
    return 1;
}

static int source(Glyph *g, const uint8_t *const *words, char letter)
{
    for (size_t i = 0; i < sizeof SOURCES / sizeof SOURCES[0]; i++)
        if (SOURCES[i].letter == letter) return cut(g, words, SOURCES[i].word, SOURCES[i].segment, SOURCES[i].width);
    return 0;
}

/* the two commonest inks of the E: the letters' core and their soft edge */
static void inks_of(const Glyph *e, uint8_t *core, uint8_t *soft)
{
    int n[256] = { 0 };
    for (int y = 0; y < LETTER_H; y++)
        for (int x = 0; x < e->width; x++) n[e->ink[y][x]]++;
    n[0] = 0;
    int a = 0, b = 0;
    for (int i = 1; i < 256; i++) {
        if (n[i] > n[a]) b = a, a = i;
        else if (n[i] > n[b]) b = i;
    }
    *core = (uint8_t)a, *soft = (uint8_t)(b != 0 ? b : a);
}

/* O is the U with its bottom on top too; F the E standing on the H's left leg; D the O with that leg and the E's bars */
static int letter_of(Glyph *g, const uint8_t *const *words, char letter)
{
    Glyph e, h, u;
    if (letter == 'O' || letter == 'D') {
        if (!source(&u, words, 'U')) return 0;
        *g = u;
        for (int y = 0; y < LETTER_H / 2; y++) memcpy(g->ink[y], u.ink[LETTER_H - 1 - y], sizeof g->ink[y]);
        if (letter == 'O') return 1;
    }
    if (letter == 'F' || letter == 'D') {
        if (!source(&e, words, 'E') || !source(&h, words, 'H') || h.width < 3 || e.width < 5) return 0;
        if (letter == 'F') {
            *g = e;
            for (int y = 5; y < LETTER_H; y++) memset(g->ink[y], 0, sizeof g->ink[y]), memcpy(g->ink[y], h.ink[y], 3);
            return 1;
        }
        for (int y = 0; y < LETTER_H; y++) {
            memcpy(g->ink[y], h.ink[y], 3);
            const int bar = y < 2 || y >= LETTER_H - 2;
            g->ink[y][3] = bar ? e.ink[y][3] : 0, g->ink[y][4] = bar ? e.ink[y][4] : g->ink[y][4];
        }
        return 1;
    }
    for (size_t i = 0; i < sizeof DRAWN / sizeof DRAWN[0]; i++) {
        if (DRAWN[i].letter != letter) continue;
        uint8_t core, soft;
        if (!source(&e, words, 'E')) return 0;
        inks_of(&e, &core, &soft);
        memset(g, 0, sizeof *g);
        g->width = 9;
        for (int y = 0; y < LETTER_H; y++)
            for (int x = 0; x < g->width; x++) g->ink[y][x] = DRAWN[i].row[y][x] == '#' ? core : DRAWN[i].row[y][x] == '+' ? soft : 0;
        return 1;
    }
    return source(g, words, letter);
}

enum { TEXT_MOST = 16 };

int tv_label_shape(uint8_t *out, size_t size, const uint8_t *const *words, const char *text)
{
    Word w;
    if (words == NULL || !word_of(&w, words[TEMPLATE])) return -1;
    const uint8_t *word = words[TEMPLATE];
    const int width = w.width, height = w.height;
    if (size < SHAPE_PIXELS + (size_t)width * (size_t)height) return -1;

    Glyph glyph[TEXT_MOST];
    int letters = 0, wide = LEFT, gaps = 0;
    for (const char *c = text; *c != 0; c++) {
        if (*c == ' ') {
            wide += SPACE;
            continue;
        }
        if (letters == TEXT_MOST || !letter_of(&glyph[letters], words, *c)) return -1;
        wide += glyph[letters].width, gaps += c[1] != 0 && c[1] != ' ';
        letters++;
    }
    /* the original's words leave two columns between letters; a long one of ours one */
    const int gap = wide + 2 * gaps <= width - RIGHT_EDGE ? 2 : 1;
    if (wide + gap * gaps > width) return -1;

    uint8_t *to = out + SHAPE_PIXELS;
    memcpy(out, word, SHAPE_PIXELS);
    for (int y = 0; y < height; y++)
        for (int i = 0; i < width; i++) to[y * width + i] = w.pixels[y * width + width - GRAIN_W + i % GRAIN_W];
    int x = LEFT, k = 0;
    for (const char *c = text; *c != 0; c++) {
        if (*c == ' ') {
            x += SPACE;
            continue;
        }
        const Glyph *g = &glyph[k++];
        for (int y = 0; y < LETTER_H; y++)
            for (int i = 0; i < g->width; i++)
                if (g->ink[y][i] != 0) to[(TOP + y) * width + x + i] = g->ink[y][i];
        x += g->width + (c[1] != 0 && c[1] != ' ' ? gap : 0);
    }
    return 0;
}
