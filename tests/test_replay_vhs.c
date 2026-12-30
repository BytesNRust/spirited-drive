/* port (replay_vhs): the tape's picture and sound, a small signal model per row */
#include "game/viewer/replay_vhs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

enum { W = 640, H = 480 };

static uint32_t plain[W * H], a[W * H], b[W * H];

static int red(uint32_t p) { return (int)((p >> 16) & 255); }
static int green(uint32_t p) { return (int)((p >> 8) & 255); }
static int blue(uint32_t p) { return (int)(p & 255); }
static int luma(uint32_t p) { return (77 * red(p) + 150 * green(p) + 29 * blue(p)) >> 8; }

/* the whole picture under the tape, the way the present hands it over: each row with the one above it */
static void run(const PlatformOverlay *o, uint32_t *image)
{
    static uint32_t source[W * H];
    memcpy(source, image, sizeof source);
    for (int y = 0; y < H; y++) o->row(o->ctx, image + y * W, source + (y > 0 ? y - 1 : 0) * W, y, W);
}

static void fill(uint32_t *image, uint32_t colour)
{
    for (int i = 0; i < W * H; i++) image[i] = colour;
}

static void stripes(uint32_t *image, int width, uint32_t left, uint32_t right)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) image[y * W + x] = x / width & 1 ? right : left;
}

static void halves(uint32_t *image, uint32_t left, uint32_t right)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) image[y * W + x] = x < W / 2 ? left : right;
}

static const PlatformOverlay *tape(VhsPicture *v, int level, uint32_t step)
{
    return vhs_picture(v, level, step, W, H, H, 0, NULL);
}

static void one_green(const void *ctx, uint32_t *px, int x, int y, int n)
{
    (void)ctx;
    if (y == 100 && x == 0) for (int i = 0; i < n; i++) px[i] = 0xff00ff00u;
}

/* a step with no tracking band, so that a row's picture is the tape's and nothing else */
static uint32_t quiet_step(void)
{
    uint32_t step = 0;
    while (vhs_band(step, 0, H) >= 0) step++;
    return step;
}

static int picture(void)
{
    VhsPicture v = { 0 };
    const PlatformOverlay under = { .w = W, .h = H, .blend = one_green };
    CHECK(vhs_picture(&v, VHS_OFF, 5, W, H, H, 0, NULL) == NULL);
    CHECK(vhs_picture(&v, VHS_OFF, 5, W, H, H, 0, &under) == &under);
    const PlatformOverlay *o = tape(&v, VHS_STRONG, 5);
    CHECK(o != NULL && o->row != NULL && o->x == 0 && o->y == 0 && o->w == W && o->h == H);
    stripes(plain, 2, 0xff2020c0u, 0xffc02020u), stripes(a, 2, 0xff2020c0u, 0xffc02020u), stripes(b, 2, 0xff2020c0u, 0xffc02020u);
    run(o, a), run(tape(&v, VHS_STRONG, 5), b);
    CHECK(memcmp(a, b, sizeof a) == 0);            /* the same step, the same picture */
    CHECK(memcmp(a, plain, sizeof a) != 0);
    stripes(b, 2, 0xff2020c0u, 0xffc02020u);
    run(tape(&v, VHS_STRONG, 6), b);
    CHECK(memcmp(a, b, sizeof a) != 0);            /* a later step moves the noise */
    /* PLAY in the top left, the time under it */
    fill(a, 0xff202020u);
    run(tape(&v, VHS_STRONG, 5), a);
    int play = 0, time = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W / 3; x++)
            if (luma(a[y * W + x]) > 200) play += y >= H / 8 && y < H / 5, time += y >= H / 5 && y < H / 4;
    CHECK(play > 50 && time > 50);
    /* the overlay underneath runs first */
    fill(b, 0xff202020u);
    run(vhs_picture(&v, VHS_LIGHT, 5, W, H, H, 0, &under), b);
    CHECK(green(b[100 * W + 200]) > 120);
    return 0;
}

/* red minus green at column `x`, over 64 lines: the streaks of noise average out */
static int fringe(const uint32_t *image, int x)
{
    int sum = 0;
    for (int y = 200; y < 264; y++) sum += red(image[y * W + x]) - green(image[y * W + x]);
    return sum / 64;
}

/* the colour is smeared far more than the brightness, to the right, and comes from the line above; the brightness rings at an edge */
static int model(void)
{
    VhsPicture v = { 0 };
    const uint32_t step = quiet_step();
    for (int level = VHS_LIGHT; level <= VHS_STRONG; level++) {
        /* a red and a green of one brightness: the colour crosses the edge slowly */
        halves(a, 0xffa03c3cu, 0xff3c7a3cu);
        run(tape(&v, level, step), a);
        int from = -1, to = -1;
        const int left = fringe(a, W / 2 - 60), right = fringe(a, W / 2 + 60);
        CHECK(left - right > 60);
        for (int x = W / 2 - 40; x < W / 2 + 40; x++) {
            const int d = fringe(a, x);
            if (from < 0 && d < right + (left - right) * 8 / 10) from = x;
            if (to < 0 && d < right + (left - right) * 2 / 10) to = x;
        }
        CHECK(to - from >= 5 && to - from <= 30);
        CHECK((from + to) / 2 > W / 2);
        /* the brightness edge stays where it was, and overshoots on both sides */
        halves(a, 0xff3c3c3cu, 0xffbebebeu);
        run(tape(&v, level, step), a);
        int low = 255, high = 0, middle = -1;
        long flat_left = 0, flat_right = 0;
        for (int x = W / 2 - 12; x < W / 2 + 12; x++) {
            const int l = luma(a[240 * W + x]);
            low = l < low ? l : low, high = l > high ? l : high;
            if (middle < 0 && l > 125) middle = x;
        }
        for (int x = 0; x < 32; x++) flat_left += luma(a[240 * W + 200 + x]), flat_right += luma(a[240 * W + 420 + x]);
        CHECK(abs(middle - W / 2) <= 4);
        CHECK(high > flat_right / 32 + 8 && low < flat_left / 32 - 8);
    }
    /* colour one line down: a red row over a grey one */
    fill(a, 0xff707070u);
    for (int x = 0; x < W; x++) a[239 * W + x] = 0xffa04040u;
    run(tape(&v, VHS_STRONG, step), a);
    CHECK(red(a[240 * W + 320]) - green(a[240 * W + 320]) > 30);
    CHECK(abs(red(a[239 * W + 320]) - green(a[239 * W + 320])) < 25);
    /* no scan lines */
    fill(a, 0xff808080u);
    run(tape(&v, VHS_STRONG, step), a);
    long even = 0, odd = 0;
    for (int y = 200; y < 280; y += 2)
        for (int x = 0; x < W; x++) even += luma(a[y * W + x]), odd += luma(a[(y + 1) * W + x]);
    CHECK(labs(even - odd) / (40 * W) <= 2);
    /* lines sit a pixel or so apart */
    halves(a, 0xff202020u, 0xffd0d0d0u);
    run(tape(&v, VHS_STRONG, step), a);
    int first = W, last = 0;
    for (int y = 100; y < 400; y++) {
        int x = W / 2 - 16;
        while (x < W / 2 + 16 && luma(a[y * W + x]) < 120) x++;
        first = x < first ? x : first, last = x > last ? x : last;
    }
    CHECK(last > first && last - first <= 5);
    return 0;
}

/* where row `y`'s dark to light edge came out */
static int edge(const uint32_t *image, int y)
{
    for (int x = W / 4; x < 3 * W / 4; x++)
        if (luma(image[y * W + x]) > 120) return x;
    return 3 * W / 4;
}

/* the head switching's torn lines at the foot, the tracking band now and then and while the tape is wound or held, rare dropouts, colour noise */
static int noise(void)
{
    VhsPicture v = { 0 };
    const uint32_t step = quiet_step();
    halves(a, 0xff202020u, 0xffd0d0d0u);
    run(vhs_picture(&v, VHS_STRONG, step, W, H, 448, 0, NULL), a);
    CHECK(abs(edge(a, 447) - W / 2) >= 8);
    CHECK(abs(edge(a, 420) - W / 2) <= 4);
    CHECK(abs(edge(a, 448) - W / 2) == 0);
    int banded = 0;
    for (uint32_t s = 0; s < 3000; s++) banded += vhs_band(s, 0, H) >= 0;
    CHECK(banded > 3000 * 5 / 100 && banded < 3000 * 30 / 100);
    for (uint32_t s = 0; s < 300; s++) CHECK(vhs_band(s, 1, H) >= H / 3 && vhs_band(s, 1, H) < H);
    /* the band shifts its lines */
    halves(a, 0xff202020u, 0xffd0d0d0u);
    run(vhs_picture(&v, VHS_STRONG, step, W, H, H, 1, NULL), a);
    const int top = vhs_band(step, 1, H);
    int shifted = 0;
    for (int y = top; y < top + 20 && y < H - 16; y++) shifted += abs(edge(a, y) - W / 2) > 3;
    CHECK(shifted > 5);
    /* a held tape still moves */
    halves(b, 0xff202020u, 0xffd0d0d0u);
    for (int i = 0; i < 4; i++) vhs_picture(&v, VHS_STRONG, step, W, H, H, 1, NULL);
    run(vhs_picture(&v, VHS_STRONG, step, W, H, H, 1, NULL), b);
    CHECK(memcmp(a, b, sizeof a) != 0);
    /* dropouts: a few white specks over many frames */
    long white = 0, coloured = 0, rough = 0;
    for (uint32_t s = 0; s < 100; s++) {
        if (vhs_band(s, 0, H) >= 0) continue;
        fill(a, 0xff606060u);
        run(tape(&v, VHS_STRONG, s), a);
        for (int y = 0; y < H - 16; y++)
            for (int x = W / 2; x < W; x++) {
                const int c = red(a[y * W + x]) - blue(a[y * W + x]);
                white += luma(a[y * W + x]) > 180;
                coloured += c > 6 || c < -6;
                rough += x + 1 < W && abs(c - (red(a[y * W + x + 1]) - blue(a[y * W + x + 1]))) > 10;
            }
    }
    CHECK(white > 0 && white < 100L * (H - 16) * (W / 2) / 500);
    CHECK(coloured > 1000 && rough * 4 < coloured);   /* colour noise, in streaks */
    return 0;
}

static long energy(const int16_t *f, int n)
{
    long e = 0;
    for (int i = 0; i < n; i++) e += labs((long)f[2 * i]);
    return e / n;
}

static int sound(void)
{
    enum { N = 4096, LONG = 66150 };
    static int16_t f[2 * N], g[2 * N], tone[2 * LONG];
    static VhsSound s;
    for (int i = 0; i < 2 * N; i++) f[i] = g[i] = (int16_t)((i / 2) & 1 ? 8000 : -8000);   /* the highest tone */
    vhs_sound(&s, VHS_OFF, f, N);
    CHECK(memcmp(f, g, sizeof f) == 0);
    vhs_sound(&s, VHS_LIGHT, f, N);
    CHECK(energy(f + N, N / 2) < 6000);            /* muffled */
    memset(f, 0, sizeof f);
    s = (VhsSound){ 0 };
    vhs_sound(&s, VHS_LIGHT, f, N);
    const long light = energy(f, N);
    memset(g, 0, sizeof g);
    s = (VhsSound){ 0 };
    vhs_sound(&s, VHS_STRONG, g, N);
    CHECK(light > 20 && energy(g, N) > light && energy(g, N) < 1500);   /* a light hiss over silence */
    /* wow: a steady tone (a square wave, 22 frames a half) comes out with its pitch wavering */
    for (int i = 0; i < LONG; i++) tone[2 * i] = tone[2 * i + 1] = (int16_t)(i / 22 & 1 ? 9000 : -9000);
    s = (VhsSound){ 0 };
    for (int i = 0; i < LONG; i += 441) vhs_sound(&s, VHS_STRONG, tone + 2 * i, 441);
    long fewest = 1000000, most = 0;
    for (int from = 4410; from + 4410 <= LONG; from += 4410) {   /* the frames from the first crossing to the hundredth after it */
        int first = -1, last = -1, crossings = -1;
        for (int i = from + 1; i < LONG && crossings < 150; i++)
            if (tone[2 * (i - 1)] < 0 && tone[2 * i] >= 0) {
                if (first < 0) first = i;
                last = i, crossings++;
            }
        if (crossings < 150) break;
        fewest = last - first < fewest ? last - first : fewest, most = last - first > most ? last - first : most;
    }
    CHECK((most - fewest) * 1000 > most * 3);
    CHECK((most - fewest) * 100 < most * 3);
    return 0;
}

/* the recording on screen: a replay file, or the in-race replay seeking (2) or paused (4); not the race (1), not its end (3) */
static int shown(void)
{
    CHECK(vhs_replay_shown(1, 1));
    CHECK(vhs_replay_shown(0, 2) && vhs_replay_shown(0, 3) && vhs_replay_shown(0, 4));   /* playing, winding, stopped */
    CHECK(!vhs_replay_shown(0, 0) && !vhs_replay_shown(0, 1));
    return 0;
}

/* the replay's controls strip (its top row 448 of 480) is left as it is, what the overlay underneath draws there too */
static int strip(void)
{
    VhsPicture v = { 0 };
    const PlatformOverlay under = { .w = W, .h = H, .blend = one_green };
    CHECK(vhs_clear_from(480, 0) == 448 && vhs_clear_from(960, 0) == 896 && vhs_clear_from(200, 0) == 180);
    CHECK(vhs_clear_from(480, 1) == 480);                             /* the controls hidden: the whole picture */
    stripes(plain, 2, 0xff2020c0u, 0xffc02020u), stripes(a, 2, 0xff2020c0u, 0xffc02020u);
    run(vhs_picture(&v, VHS_STRONG, 5, W, H, 448, 0, NULL), a);
    CHECK(memcmp(a + 448 * W, plain + 448 * W, 32 * W * sizeof *a) == 0);
    CHECK(memcmp(a + 447 * W, plain + 447 * W, W * sizeof *a) != 0);
    stripes(a, 2, 0xff2020c0u, 0xffc02020u);
    run(vhs_picture(&v, VHS_LIGHT, 5, W, H, 100, 0, &under), a);
    CHECK(a[100 * W + 200] == 0xff00ff00u);
    return 0;
}

/* red minus green in the middle of a plain reddish picture of `height` rows under the tape; line 200 of 480 is clear of the letters */
static int chroma(int level, int height)
{
    static uint32_t row[W * 3], above[W * 3];
    const int width = W * height / 480;
    VhsPicture v = { 0 };
    const PlatformOverlay *o = vhs_picture(&v, level, quiet_step(), width, height, height, 0, NULL);
    for (int x = 0; x < width; x++) row[x] = above[x] = 0xff905050u;
    o->row(o->ctx, row, above, 200 * height / 480, width);
    return red(row[width / 2]) - green(row[width / 2]);
}

/* the colour is the same at every render scale */
static int scales(void)
{
    for (int level = VHS_LIGHT; level <= VHS_STRONG; level++)
        for (int height = 960; height <= 1440; height += 480) CHECK(abs(chroma(level, height) - chroma(level, 480)) <= 4);
    return 0;
}

/* the pixels of the letters' own white in the top left, one mark each */
static void label(int deck, uint8_t *marks)
{
    VhsPicture v = { 0 };
    fill(a, 0xff202020u);
    run(vhs_picture(&v, VHS_LIGHT, 5, W, H, H, deck, NULL), a);
    for (int y = 0; y < H / 5; y++)
        for (int x = 0; x < W / 3; x++) marks[y * (W / 3) + x] = a[y * W + x] == 0xfff0f0f0u;
}

/* the label says what the deck is doing: PLAY, REW, FF, PAUSE */
static int deck(void)
{
    /* the race's phase and the replay control held: 1 and 2 are back and end, 3 back, 4 forward, 5 and up the play buttons */
    CHECK(vhs_deck(1, 0, 0) == VHS_PLAYING && vhs_deck(2, 0, 0) == VHS_PLAYING && vhs_deck(3, 0, 0) == VHS_CATCHING);
    CHECK(vhs_deck(2, 0, 1) == VHS_PAUSED);   /* the pause button: the phase stays 2 and the tick count stands */
    CHECK(vhs_deck(1, 0, 1) == VHS_PLAYING);
    CHECK(vhs_deck(4, 0, 0) == VHS_PAUSED && vhs_deck(4, 5, 0) == VHS_PAUSED);
    CHECK(vhs_deck(4, 1, 0) == VHS_REWINDING && vhs_deck(4, 3, 0) == VHS_REWINDING);
    CHECK(vhs_deck(4, 2, 0) == VHS_FORWARDING && vhs_deck(4, 4, 0) == VHS_FORWARDING);
    static uint8_t marks[5][W / 3 * (H / 5)];
    const int states[5] = { VHS_PLAYING, VHS_CATCHING, VHS_PAUSED, VHS_REWINDING, VHS_FORWARDING };
    for (int i = 0; i < 5; i++) label(states[i], marks[i]);
    CHECK(memcmp(marks[0], marks[1], sizeof marks[0]) == 0);   /* catching up still says PLAY */
    for (int i = 1; i < 5; i++)
        for (int j = i + 1; j < 5; j++) CHECK(memcmp(marks[i], marks[j], sizeof marks[0]) != 0);
    int pause = 0;
    for (int y = 0; y < H / 5; y++)
        for (int x = W / 16 + 6 * 6 * 3; x < W / 3; x++) pause += marks[2][y * (W / 3) + x];
    CHECK(pause > 0);   /* PAUSE || is longer than PLAY >, and not cut off */
    return 0;
}

/* the deck's display (label and time): Always keeps it, Fades takes it off after five seconds of playing and brings it back while the deck does anything else */
static int display(void)
{
    VhsDisplay always = { 0 };
    CHECK(vhs_display(&always, 0, 1, 10, VHS_PLAYING) && vhs_display(&always, 0, 1, 900, VHS_PLAYING));
    VhsDisplay d = { 0 };
    CHECK(vhs_display(&d, 1, 1, 10, VHS_PLAYING) && vhs_display(&d, 1, 1, 309, VHS_PLAYING));
    CHECK(!vhs_display(&d, 1, 1, 310, VHS_PLAYING) && !vhs_display(&d, 1, 1, 900, VHS_PLAYING));
    /* the run up to where the replay was asked to go is labelled PLAY and is playing: it neither brings the display back nor starts the count again */
    CHECK(!vhs_display(&d, 1, 1, 900, VHS_CATCHING));
    VhsDisplay c = { 0 };
    CHECK(vhs_display(&c, 1, 1, 2, VHS_CATCHING) && vhs_display(&c, 1, 1, 301, VHS_PLAYING) && !vhs_display(&c, 1, 1, 302, VHS_PLAYING));
    CHECK(vhs_display(&d, 1, 1, 901, VHS_PAUSED) && vhs_display(&d, 1, 1, 1400, VHS_PAUSED));
    CHECK(vhs_display(&d, 1, 1, 1401, VHS_PLAYING) && vhs_display(&d, 1, 1, 1699, VHS_PLAYING));
    CHECK(!vhs_display(&d, 1, 1, 1702, VHS_PLAYING));
    CHECK(vhs_display(&d, 1, 1, 40, VHS_PLAYING));    /* the recording started again */
    CHECK(!vhs_display(&d, 1, 1, 400, VHS_PLAYING));
    CHECK(!vhs_display(&d, 1, 0, 401, VHS_PLAYING));  /* no tape: nothing to show */
    CHECK(vhs_display(&d, 1, 1, 500, VHS_PLAYING));   /* another replay after the race was back */
    /* the picture without the letters is the tape all the same */
    VhsPicture v = { .no_letters = 1 };
    fill(a, 0xff202020u);
    run(vhs_picture(&v, VHS_LIGHT, 5, W, H, H, VHS_PLAYING, NULL), a);
    int white = 0;
    for (int y = 0; y < H / 4; y++)
        for (int x = 0; x < W / 3; x++) white += a[y * W + x] == 0xfff0f0f0u;
    CHECK(white < 20);
    return 0;
}

/* the letters' marks at race step `step` with the deck paused or playing */
static void marks_at(uint32_t step, int deck_state, uint8_t *marks)
{
    VhsPicture v = { 0 };
    fill(a, 0xff202020u);
    run(vhs_picture(&v, VHS_LIGHT, step, W, H, H, deck_state, NULL), a);
    for (int y = 0; y < H / 4; y++)
        for (int x = 0; x < W / 3; x++) marks[y * (W / 3) + x] = a[y * W + x] == 0xfff0f0f0u;
}

/* the counter is the race's clock, as the HUD and the replay's controls show it: 60 steps a second, 00 at the green light (step 300) and negative before it */
static int counter(void)
{
    static const struct { uint32_t step; const char *time; } at[] = {
        { 0, "-0:00:05" }, { 240, "-0:00:01" }, { 299, "-0:00:01" }, { 300, "0:00:00" }, { 359, "0:00:00" }, { 360, "0:00:01" }, { 300 + 3600 + 540, "0:01:09" },
    };
    for (size_t i = 0; i < sizeof at / sizeof *at; i++) {
        char text[16];
        vhs_counter(at[i].step, text, sizeof text);
        CHECK(strcmp(text, at[i].time) == 0);
    }
    /* drawn, with its minus: before the green and after it differ by more than the digits */
    static uint8_t before[W / 3 * (H / 4)], after[W / 3 * (H / 4)];
    marks_at(240, VHS_PLAYING, before);
    marks_at(360, VHS_PLAYING, after);
    CHECK(memcmp(before, after, sizeof before) != 0);
    return 0;
}

/* PAUSE is followed by two bars, || */
static int pause_bars(void)
{
    static uint8_t marks[W / 3 * (H / 4)];
    marks_at(360, VHS_PAUSED, marks);
    const int s = H / 160, y = H / 7 + 3 * s, from = H / 16 + 6 * 6 * s;
    int bars = 0;
    for (int x = from; x < W / 3; x++) bars += marks[y * (W / 3) + x] && !marks[y * (W / 3) + x - 1];
    CHECK(bars == 2);
    return 0;
}

int main(void)
{
    return picture() || model() || noise() || sound() || shown() || deck() || counter() || pause_bars() || display() || strip() || scales();
}
