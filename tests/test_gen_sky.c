/* viewer/gen_sky.h: the generated sky's colours, clouds and sun. */
#include "viewer/gen_sky.h"
#include "game/race/horizon.h"
#include "game/race/weather.h"
#include "test.h"

#include <stdlib.h>
#include <math.h>
#include <string.h>

enum { N = GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE };

static int apart(const uint8_t *a, const uint8_t *b)
{
    int n = 0;
    for (int i = 0; i < N; i++) n += abs(a[i] - b[i]) > 64;
    return n;
}

static void test_dusk_is_purple_over_orange(void)
{
    uint8_t low[3], top[3];
    gen_sky_colour(GEN_SKY_DUSK, 0.0f, low), gen_sky_colour(GEN_SKY_DUSK, 1.0f, top);
    CHECK(low[0] > 220 && low[1] > 90 && low[1] < 150 && low[2] < 70);
    CHECK(top[2] > top[0] && top[0] > top[1]);
}

static void test_every_hour_has_its_own_clouds(void)
{
    static uint8_t cover[GEN_SKY_HOURS][N];
    for (int h = 0; h < GEN_SKY_HOURS; h++) {
        gen_sky_clouds((GenSkyHour)h, cover[h]);
        long cloud = 0;
        for (int i = 0; i < N; i++) cloud += cover[h][i] > 128;
        CHECK(cloud > N / 100 && cloud < N / 2);   /* light clouds: some, never a covered sky */
    }
    for (int a = 0; a < GEN_SKY_HOURS; a++)
        for (int b = a + 1; b < GEN_SKY_HOURS; b++) CHECK(apart(cover[a], cover[b]) > N / 20);
}

static void test_clouds_tile(void)
{
    static uint8_t cover[N];
    gen_sky_clouds(GEN_SKY_DAY, cover);
    int worst = 0;
    for (int i = 0; i < GEN_SKY_CLOUD_SIDE; i++) {
        const int across = abs(cover[i * GEN_SKY_CLOUD_SIDE] - cover[i * GEN_SKY_CLOUD_SIDE + GEN_SKY_CLOUD_SIDE - 1]);
        const int down = abs(cover[i] - cover[N - GEN_SKY_CLOUD_SIDE + i]);
        worst = across > worst ? across : worst, worst = down > worst ? down : worst;
    }
    CHECK(worst < 48);   /* no seam where the picture repeats */
}

static void test_the_sun_has_a_soft_edge(void)
{
    CHECK(gen_sky_disc(0, 0, 12) == 255);
    CHECK(gen_sky_disc(13, 0, 12) == 0);
    CHECK(gen_sky_disc(12, 0, 12) > 0 && gen_sky_disc(12, 0, 12) < 255);
    int partial = 0;
    for (int y = -13; y <= 13; y++)
        for (int x = -13; x <= 13; x++) partial += gen_sky_disc(x, y, 12) > 0 && gen_sky_disc(x, y, 12) < 255;
    CHECK(partial > 30);   /* all round, not at four points */
}

/* the sky shows through the frame's marker pixels only, and what the frame's overlay already was is still laid over it */
static void add_one(const void *ctx, uint32_t *px, int x, int y, int n)
{
    (void)ctx, (void)x, (void)y;
    for (int i = 0; i < n; i++) px[i] += 1;
}

static void test_the_sky_shows_through_the_marker(void)
{
    static const uint8_t frame[2][6] = { { 7, 1, 7, 7, 1, 7 }, { 1, 7, 1, 1, 7, 1 } };
    static const uint32_t sky[2][6] = { { 100, 101, 102, 103, 104, 105 }, { 200, 201, 202, 203, 204, 205 } };
    const PlatformOverlay disc = { 3, 1, 2, 1, add_one, NULL, NULL };
    GenSkyUnder under = { &frame[0][0], &sky[0][0], 6, 2, 7, &disc, 0 };
    const PlatformOverlay o = gen_sky_under(&under);
    CHECK(o.x == 0 && o.y == 0 && o.w == 6 && o.h == 2);
    uint32_t top[6] = { 1, 1, 1, 1, 1, 1 }, part[4] = { 2, 2, 2, 2 };
    o.blend(o.ctx, top, 0, 0, 6);
    CHECK(top[0] == 100 && top[1] == 1 && top[2] == 102 && top[3] == 103 && top[4] == 1 && top[5] == 105);
    o.blend(o.ctx, part, 1, 1, 4);   /* columns 1..4 of the second row; the disc is at 3 and 4 */
    CHECK(part[0] == 201 && part[1] == 2 && part[2] == 3 && part[3] == 205);
}

/* the painted frame: gradient to the horizon, the ground under it, clouds that turn with the view, the sun where it is put */
enum { W = 320, H = 240, LINE = 160 };

static int near_rgb(uint32_t word, const uint8_t rgb[3], int by)
{
    return abs((int)(word >> 16 & 255) - rgb[0]) <= by && abs((int)(word >> 8 & 255) - rgb[1]) <= by && abs((int)(word & 255) - rgb[2]) <= by;
}

static void test_the_frame_is_painted_by_the_horizon(void)
{
    static uint8_t cover[N];
    static uint32_t out[H][W];
    GenSkyShot shot = { GEN_SKY_DUSK, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &out[0][0], 0, H);
    uint8_t top[3], low[3], ground[3], cloud[3];
    gen_sky_colour(GEN_SKY_DUSK, 10.5f / 11, top), gen_sky_colour(GEN_SKY_DUSK, 0.5f / 11, low),   /* the first and last of the 11 flat colours */ gen_sky_ground_colour(GEN_SKY_DUSK, ground);
    CHECK(near_rgb(out[0][10], top, 3));
    CHECK(near_rgb(out[LINE][10], low, 3));
    CHECK(near_rgb(out[LINE + 1][10], ground, 0) && near_rgb(out[H - 1][W - 1], ground, 0));
    memset(cover, 255, sizeof cover);
    gen_sky_paint(&shot, &out[0][0], 0, H);
    gen_sky_cloud_colour(GEN_SKY_DUSK, cloud);
    CHECK(near_rgb(out[10][10], cloud, 30) && !near_rgb(out[10][10], top, 30));
}

/* Restomod's fill under the horizon: from the colour of the picture's foot down to a calmer, darker one of it, not one flat colour */
static void test_the_ground_fades_from_the_picture(void)
{
    static uint8_t cover[N];
    static uint32_t out[H][W];
    static const uint8_t SEA[3] = { 40, 90, 160 };
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, SEA, 10 };
    gen_sky_paint(&shot, &out[0][0], 0, H);
    CHECK(near_rgb(out[LINE + 1][10], SEA, 0) && near_rgb(out[LINE + 10][W - 1], SEA, 0));
    int before = 40 + 90 + 160, rising = 0;
    for (int y = LINE + 1; y < H; y++) {
        const int sum = (int)((out[y][10] >> 16 & 255) + (out[y][10] >> 8 & 255) + (out[y][10] & 255));
        rising += sum > before + 2;
        before = sum;
    }
    const uint32_t far = out[H - 1][10];
    CHECK(!rising && before < (40 + 90 + 160) * 3 / 4);
    CHECK((far & 255) > (far >> 8 & 255) && (far >> 8 & 255) > (far >> 16 & 255));   /* still the sea's blue */
}

/* 1996's way: the clear sky in flat colours of the VGA's 6 bits, the sun, the clouds and the stars among them */
static int clear_colours(GenSkyHour hour, const uint8_t *cover, uint32_t *seen, int most)
{
    static uint32_t out[H][W];
    const GenSkyShot shot = { hour, W, H, LINE, 0, 1, 100, 50, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &out[0][0], 0, H);
    int n = 0;
    for (int y = 0; y <= LINE; y++)
        for (int x = 0; x < W; x++) {
            int i = 0;
            while (i < n && seen[i] != out[y][x]) i++;
            if (i == n && n < most) seen[n++] = out[y][x];
        }
    return n;
}

static void test_the_clear_sky_is_a_few_flat_colours(void)
{
    static uint8_t cover[N];
    for (int h = 0; h < GEN_SKY_HOURS; h++) {
        gen_sky_clouds((GenSkyHour)h, cover);
        uint32_t seen[128];   /* a flat ramp between each two of the sky's tones, never a colour per pixel */
        const int n = clear_colours((GenSkyHour)h, cover, seen, 128);
        CHECK(n <= 56);
        for (int i = 0; i < n; i++) CHECK((seen[i] & 0x030303u) == (seen[i] >> 6 & 0x030303u));   /* the two low bits are the top two again */
    }
}

/* between two of them a scattered dot, not a hard edge nor a checkerboard (BYTES-859): a row has one or two of them */
static void test_the_gradient_is_dithered(void)
{
    static uint8_t cover[N];
    static uint32_t out[H][W];
    const GenSkyShot shot = { GEN_SKY_DUSK, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &out[0][0], 0, H);
    int mixed = 0, repeats = 1;
    for (int y = 0; y <= LINE; y++) {
        int others = 0;
        uint32_t other = out[y][0];
        for (int x = 0; x < W; x++) {
            if (out[y][x] != out[y][0]) {
                if (others == 0) other = out[y][x], others = 1;
                CHECK(out[y][x] == other);
            }
        }
        mixed += others;
    }
    CHECK(mixed > LINE / 4);
    for (int y = 0; y <= LINE; y++)
        for (int x = 4; x < W; x++) repeats = repeats && out[y][x] == out[y][x - 4];
    CHECK(!repeats);   /* the old 4 x 4 pattern came back every four pixels */
}

static void mood_paint(uint32_t *px, const char *track, GenSkyHour hour, const uint8_t *cover)
{
    GenSkyShot shot = { hour, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, NULL, NULL, NULL, 0 };
    shot.mood = track != NULL ? gen_sky_mood(track) : NULL;
    gen_sky_paint(&shot, px, 0, H);
}

/* the two tones the dots mix are close ones, so the grain hardly shows (BYTES-859): under an even half cover no pixel is far from its neighbour */
static void test_the_dots_mix_close_tones(void)
{
    static uint8_t cover[N];
    static uint32_t out[H][W];
    mood_paint(&out[0][0], "TR7", GEN_SKY_DAY, cover);
    int widest = 0;
    for (int y = 0; y < LINE / 2; y++)
        for (int x = 1; x < W; x++)
            for (int c = 0; c < 24; c += 8) {
                const int d = abs((int)(out[y][x] >> c & 255u) - (int)(out[y][x - 1] >> c & 255u));
                widest = d > widest ? d : widest;
            }
    CHECK(widest <= 20);   /* half the 41 it is without the tones between */
}

/* a mood per track (BYTES-821): the tracks the owner named have their own sky, the others today's */
static void test_moods(void)
{
    static const char *const OWN[] = { "CL1", "cl2", "CL3", "CY1", "CY2", "CY3", "TR3", "TR4", "TR6", "TR7" };
    static const char *const PLAIN[] = { "AL1", "AL2", "AL3", "TR1", "TR2", "TR5", "", "TR10" };
    for (size_t i = 0; i < sizeof OWN / sizeof *OWN; i++) CHECK(gen_sky_mood(OWN[i]) != NULL);
    for (size_t i = 0; i < sizeof PLAIN / sizeof *PLAIN; i++) CHECK(gen_sky_mood(PLAIN[i]) == NULL);
}


/* how far a pixel is from grey */
static int chroma(uint32_t p)
{
    const int r = (int)(p >> 16 & 255), g = (int)(p >> 8 & 255), b = (int)(p & 255);
    const int hi = r > g ? r > b ? r : b : g > b ? g : b, lo = r < g ? r < b ? r : b : g < b ? g : b;
    return hi - lo;
}

/* a night's star pixels: the star's colour, 6 bits a channel as the sky shows it */
static int star_pixels(uint32_t *px, const char *track, const uint8_t *cover)
{
    mood_paint(px, track, GEN_SKY_NIGHT, cover);
    int n = 0;
    for (int i = 0; i < W * (LINE + 1); i++) n += px[i] == 0x00BEC3D3u;
    return n;
}

static void test_mood_skies(void)
{
    static uint8_t cover[N];
    static uint32_t plain[H][W], mood[H][W];
    gen_sky_clouds(GEN_SKY_DAY, cover);
    /* Vertigo Ridge's and Industrial's are grey, day and dawn: no blue, no pink */
    static const char *const GREY[] = { "TR3", "TR7" };
    for (int t = 0; t < 2; t++)
        for (GenSkyHour hour = GEN_SKY_DAWN; hour <= GEN_SKY_DAY; hour++) {
            mood_paint(&mood[0][0], GREY[t], hour, cover);
            int most = 0;
            for (int y = 0; y <= LINE; y++)
                for (int x = 0; x < W; x++) most = chroma(mood[y][x]) > most ? chroma(mood[y][x]) : most;
            CHECK(most <= 48);
        }
    /* Coastal: banks low over the sea, the sky above as it was */
    mood_paint(&plain[0][0], NULL, GEN_SKY_DAY, cover);
    mood_paint(&mood[0][0], "CL1", GEN_SKY_DAY, cover);
    CHECK(memcmp(plain, mood, (size_t)(LINE - H * 9 / 64 - 8) * W * sizeof(uint32_t)) == 0);
    CHECK(memcmp(plain[LINE - H * 9 / 64], mood[LINE - H * 9 / 64], (size_t)(H * 9 / 64) * W * sizeof(uint32_t)) != 0);
    /* Lost Vegas: a darker night; its day is as it was */
    mood_paint(&mood[0][0], "TR4", GEN_SKY_DAY, cover);
    CHECK(memcmp(plain, mood, sizeof plain) == 0);
    mood_paint(&plain[0][0], NULL, GEN_SKY_NIGHT, cover);
    mood_paint(&mood[0][0], "TR4", GEN_SKY_NIGHT, cover);
    long before = 0, after = 0;
    for (int y = 0; y <= LINE; y++)
        for (int x = 0; x < W; x++) before += (long)(plain[y][x] & 255), after += (long)(mood[y][x] & 255);
    CHECK(after < before);
    /* a few stars are left between its night clouds */
    static uint8_t none[N];
    const int stars = star_pixels(&mood[0][0], "TR4", cover), all = star_pixels(&plain[0][0], NULL, none);
    CHECK(stars > 0 && stars < all);
}

/* City's noon: the CD's is a covered, near white sky; a cloudy shot's banks leave no clear blue, whatever the hour's cover */
static void test_a_cloudy_noon_is_near_white(void)
{
    static uint8_t cover[N];
    static uint32_t clear[H][W], cloudy[H][W];
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &clear[0][0], 0, H);
    shot.mood = gen_sky_mood("CY1");
    gen_sky_paint(&shot, &cloudy[0][0], 0, H);
    for (int y = 0; y <= LINE; y++)
        for (int x = 0; x < W; x++) {
            const int r = (int)(cloudy[y][x] >> 16 & 255), g = (int)(cloudy[y][x] >> 8 & 255), b = (int)(cloudy[y][x] & 255);
            CHECK(r >= 160 && g >= 190 && b >= 190 && b - r <= 70);
        }
    CHECK(clear[0][0] != cloudy[0][0]);
    shot.hour = GEN_SKY_DUSK;
    gen_sky_paint(&shot, &cloudy[0][0], 0, H);
    shot.mood = NULL;
    gen_sky_paint(&shot, &clear[0][0], 0, H);
    CHECK(memcmp(clear, cloudy, sizeof clear) != 0);   /* its own dusk (BYTES-821), not the noon's near white */
    CHECK((cloudy[0][0] >> 16 & 255) < 160);
}

/* City's broad banks are the cover read three times as large: where the cover comes round to its start they go on, with
 * no edge down the sky (BYTES-831). The columns walk a texel each across that place on one row. */
static void test_a_cloudy_noon_has_no_seam(void)
{
    static uint8_t cover[N];
    static uint32_t out[H][W];
    static GenSkyColumn columns[W];
    for (int i = 0; i < N; i++)
        cover[i] = (uint8_t)lroundf(50.0f - 50.0f * cosf((float)(i % GEN_SKY_CLOUD_SIDE) * 6.2831853f / GEN_SKY_CLOUD_SIDE));
    const int y = LINE / 2;
    const float focal = W * 0.714f, distance = focal / ((float)(LINE - y) + 0.035f * focal) * 64.0f;
    for (int x = 0; x < W; x++) columns[x] = (GenSkyColumn){ (float)(GEN_SKY_CLOUD_SIDE - W / 2 + x) / distance, 0 };
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, focal, gen_sky_mood("CY1"), columns, NULL, 0 };
    gen_sky_paint(&shot, &out[0][0], y, y + 1);
    int left = 0, right = 0;   /* eight columns each side: two of the dots' periods */
    for (int x = 0; x < 8; x++) left += (int)(out[y][W / 2 - 8 + x] & 255), right += (int)(out[y][W / 2 + x] & 255);
    CHECK(abs(left - right) <= 8 * 4);
}

/* City's noon mixes its grey into the blue by a scattered dot, not the clear sky's 4 x 4 one, which read as a
 * checkerboard over so wide a pale sky (BYTES-831): an even half tone repeats neither along a row nor down a column */
static void test_a_cloudy_noons_dots_do_not_repeat(void)
{
    static uint8_t cover[N];   /* none: the banks' own even half tone */
    static uint32_t out[H][W];
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, gen_sky_mood("CY1"), NULL, NULL, 0 };
    gen_sky_paint(&shot, &out[0][0], 0, H);
    const int y = LINE / 2;
    for (int apart = 2; apart <= 8; apart += apart) {
        int across = 0, down = 0;
        for (int x = 0; x + apart < W; x++) across += out[y][x] != out[y][x + apart];
        for (int x = 0; x < W; x++) down += out[y][x] != out[y + apart][x];
        CHECK(across > W / 8 && down > W / 8);
    }
}

/* rain and snow: a covered sky of the weather's own colour, which it is at the horizon; no sun, and it drifts */
static void test_the_overcast_takes_the_weathers_colour(void)
{
    static uint8_t cover[N];
    static uint32_t out[H][W], later[H][W];
    static const uint8_t FOG[3] = { 120, 124, 130 };
    gen_sky_clouds(GEN_SKY_DAY, cover);
    static GenSkyDeck deck;
    gen_sky_deck(&deck, cover);
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 1, 100, 50, cover, FOG, 0, WEATHER_RAIN, &deck, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &out[0][0], 0, H);
    uint8_t sun[3];
    gen_sky_sun_colour(GEN_SKY_DAY, sun);
    CHECK(near_rgb(out[LINE][10], FOG, 3));
    CHECK(!near_rgb(out[50][100], sun, 40));
    int lowest = 255, highest = 0;
    for (int x = 0; x < W; x++) {
        const int g = (int)(out[60][x] >> 8 & 255);
        lowest = g < lowest ? g : lowest, highest = g > highest ? g : highest;
        CHECK(abs((int)(out[60][x] >> 16 & 255) - g) <= 8);   /* grey as the weather's colour is */
    }
    CHECK(highest - lowest >= 10);   /* clouds, not a flat fill */
    shot.drift = 40;
    gen_sky_paint(&shot, &later[0][0], 0, H);
    CHECK(memcmp(out, later, sizeof out) != 0);
}

/* a covered row's green, its darkest and lightest and its mean */
static void greens(const uint32_t *row, int *spread, int *mean)
{
    int lowest = 255, highest = 0, sum = 0;
    for (int x = 0; x < W; x++) {
        const int g = (int)(row[x] >> 8 & 255);
        lowest = g < lowest ? g : lowest, highest = g > highest ? g : highest, sum += g;
    }
    *spread = highest - lowest, *mean = sum / W;
}

static void paint_covered(int weather, uint32_t out[H][W])
{
    static uint8_t cover[N];
    static GenSkyDeck deck;
    static const uint8_t FOG[3] = { 150, 150, 150 };
    gen_sky_clouds(GEN_SKY_DAY, cover);
    gen_sky_deck(&deck, cover);
    const GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, FOG, 0, weather, &deck, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &out[0][0], 0, H);
}

static void test_the_storms_clouds_are_heavier_than_the_rains(void)
{
    static uint32_t rain[H][W], storm[H][W];
    paint_covered(WEATHER_RAIN, rain), paint_covered(WEATHER_STORM, storm);
    long rainy = 0, stormy = 0, rain_tone = 0, storm_tone = 0;   /* each row's spread against its own tone: the storm's sky is the darker one */
    for (int y = 20; y < 120; y += 20) {
        int spread, mean;
        greens(rain[y], &spread, &mean), rainy += spread, rain_tone += mean;
        greens(storm[y], &spread, &mean), stormy += spread, storm_tone += mean;
    }
    CHECK(stormy * rain_tone * 8 > rainy * storm_tone * 9);
}

/* fog: an almost plain sky, faint clouds high up only, none near the horizon; the tone is today's grey or the weather's own, flat */
static void test_fog_is_an_almost_plain_sky(void)
{
    static uint32_t fog[H][W], rain[H][W];
    paint_covered(WEATHER_FOG, fog), paint_covered(WEATHER_RAIN, rain);
    int spread, mean, other;
    greens(fog[LINE], &spread, &mean);
    CHECK(spread <= 2 && abs(mean - 150) <= 3);
    greens(fog[LINE - 30], &spread, &mean);
    CHECK(spread <= 2);
    int faint = 0, cloudy = 0, high_mean = 0;
    for (int y = 0; y < 40; y += 8) {
        greens(fog[y], &spread, &mean), greens(rain[y], &other, &mean);
        faint = spread > faint ? spread : faint, cloudy = other > cloudy ? other : cloudy;
        greens(fog[y], &spread, &mean), high_mean += mean;
    }
    CHECK(faint >= 2 && faint * 3 < cloudy);
    high_mean /= 5;
    if (GEN_SKY_FOG_LIGHT) CHECK(abs(high_mean - 150) <= 5);
    else CHECK(high_mean < 140);
}

/* at dawn and dusk the covered sky takes the hue of the CD's rain sky, at its own brightness */
static void test_a_hue_keeps_the_brightness(void)
{
    static const uint8_t OLIVE[3] = { 132, 124, 66 }, CD[3] = { 134, 74, 18 }, BLACK[3] = { 0, 0, 0 };
    uint8_t out[3];
    gen_sky_hue(OLIVE, CD, out);
    CHECK(abs((77 * out[0] + 150 * out[1] + 29 * out[2]) - (77 * 132 + 150 * 124 + 29 * 66)) < 512);
    CHECK(abs(out[0] * 74 - out[1] * 134) < 3 * 134 && abs(out[0] * 18 - out[2] * 134) < 3 * 134);
    gen_sky_hue(OLIVE, BLACK, out);   /* no hue to take */
    CHECK(out[0] == 132 && out[1] == 124 && out[2] == 66);
}

/* rain at dawn and dusk: the CD sky's hue at a third of its saturation, given to the sky as the colour the hour's light then shows as that warm grey */
static void test_the_rain_at_dawn_and_dusk_is_a_warm_grey(void)
{
    static const uint8_t DAWN_FOG[3] = { 132, 124, 66 }, DAWN_CD[3] = { 187, 104, 23 }, DUSK_FOG[3] = { 121, 94, 92 }, DUSK_CD[3] = { 171, 80, 30 };
    uint8_t out[3];
    gen_sky_warm_grey(GEN_SKY_DAWN, DAWN_FOG, DAWN_CD, out);
    CHECK(near_rgb((uint32_t)out[0] << 16 | (uint32_t)out[1] << 8 | out[2], (const uint8_t[3]){ 140, 88, 140 }, 3));
    gen_sky_warm_grey(GEN_SKY_DUSK, DUSK_FOG, DUSK_CD, out);
    CHECK(near_rgb((uint32_t)out[0] << 16 | (uint32_t)out[1] << 8 | out[2], (const uint8_t[3]){ 100, 96, 88 }, 3));
}

/* and towards the horizon it is a touch lighter and warmer than overhead */
static void test_the_rain_at_dawn_and_dusk_warms_to_the_horizon(void)
{
    static uint8_t cover[N];
    static uint32_t plain[H][W], warm[H][W];
    static const uint8_t GREY[3] = { 100, 100, 100 };
    gen_sky_clouds(GEN_SKY_DAY, cover);
    static GenSkyDeck deck;
    gen_sky_deck(&deck, cover);
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, GREY, 0, WEATHER_RAIN, &deck, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &plain[0][0], 0, H);
    for (int h = 0; h < 2; h++) {
        shot.hour = h ? GEN_SKY_DUSK : GEN_SKY_DAWN;
        gen_sky_paint(&shot, &warm[0][0], 0, H);
        int sum[2][3] = { { 0 } };
        for (int x = 0; x < W; x++)
            for (int c = 0; c < 3; c++) sum[0][c] += (int)(plain[LINE - 1][x] >> (16 - 8 * c) & 255), sum[1][c] += (int)(warm[LINE - 1][x] >> (16 - 8 * c) & 255);
        CHECK(sum[1][0] > sum[0][0] + 10 * W && sum[1][2] < sum[0][2] + 4 * W && sum[1][0] - sum[1][2] > 10 * W);
        CHECK(plain[0][W / 2] == warm[0][W / 2]);
    }
}

static void test_the_clouds_turn_with_the_view(void)
{
    static uint8_t cover[N];
    static uint32_t ahead[H][W], turned[H][W], around[H][W], halves[H][W];
    gen_sky_clouds(GEN_SKY_DAY, cover);
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &ahead[0][0], 0, H);
    gen_sky_paint(&shot, &halves[0][0], 0, 37), gen_sky_paint(&shot, &halves[0][0], 37, H);
    CHECK(memcmp(ahead, halves, sizeof ahead) == 0);
    shot.yaw = 1 << 22;
    gen_sky_paint(&shot, &turned[0][0], 0, H);
    CHECK(memcmp(ahead, turned, sizeof ahead) != 0);
    shot.yaw = 1 << 24;
    gen_sky_paint(&shot, &around[0][0], 0, H);
    CHECK(memcmp(ahead, around, sizeof ahead) == 0);
}

/* the sky is seen through the camera's own lens: the cloud a turned view has in the middle is the one the straight view had at the lens's angle for that
 * turn, and the sun stands at its own height over the horizon wherever the view is turned, as the clouds do */
static void test_the_sky_turns_as_the_lens_sees(void)
{
    static uint8_t cover[N];
    static uint32_t ahead[H][W], turned[H][W];
    gen_sky_clouds(GEN_SKY_DAY, cover);
    const float focal = (float)W * 0.34f;   /* 112 degrees across: 21:9 with a wider view */
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, focal, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &ahead[0][0], 0, H);
    const int across = (int)focal & ~63;   /* a whole number of dot patterns, 45 degrees or less */
    CHECK(across > 0 && across < W / 2);
    shot.yaw = (int32_t)(atanf((float)across / focal) * (16777216.0f / 6.2831853f));
    gen_sky_paint(&shot, &turned[0][0], 0, H);
    int same = 0;
    for (int y = 0; y < LINE; y++) same += turned[y][W / 2] == ahead[y][W / 2 + across];
    CHECK(same >= LINE * 9 / 10);

    const int32_t way[3] = { 3000, 1000, 4000 }, side[3] = { 5000, 1000, 0 };
    CHECK(gen_sky_body_row(100, 200.0f, way) == 60);
    CHECK(gen_sky_body_row(100, 200.0f, side) == 60);
}

/* the columns' directions worked out once a frame paint the same words as the row working them out itself, at every hour and weather */
static void test_the_columns_once_a_frame(void)
{
    static uint8_t cover[N];
    static uint32_t plain[H][W], tabled[H][W];
    static GenSkyColumn columns[W], elsewhere[W];
    static GenSkyDeck deck;
    static const uint8_t COVERED[3] = { 120, 124, 130 };
    static const int WEATHERS[WEATHER_COUNT] = { WEATHER_CLEAR, WEATHER_FOG, WEATHER_RAIN, WEATHER_STORM };
    for (int hour = 0; hour < GEN_SKY_HOURS; hour++) {
        gen_sky_clouds((GenSkyHour)hour, cover);
        gen_sky_deck(&deck, cover);
        for (int w = 0; w < WEATHER_COUNT; w++) {
            GenSkyShot shot = { (GenSkyHour)hour, W, H, LINE, 12345678, 1, 100, 50, cover, w == 0 ? NULL : COVERED, 7, WEATHERS[w], &deck, W * 0.5f, gen_sky_mood("CY1"), NULL, NULL, 0 };
            gen_sky_paint(&shot, &plain[0][0], 0, H);
            gen_sky_columns(&shot, columns);
            shot.columns = columns;
            gen_sky_paint(&shot, &tabled[0][0], 0, H);
            CHECK(memcmp(plain, tabled, sizeof plain) == 0);
            GenSkyShot turned = shot;
            turned.yaw += 1 << 21;
            gen_sky_columns(&turned, elsewhere);
            shot.columns = elsewhere;   /* the rows take the table's directions */
            gen_sky_paint(&shot, &tabled[0][0], 0, H);
            CHECK(memcmp(plain, tabled, sizeof plain) != 0);
        }
    }
}

/* a covered sky turns by the same lens (it kept the 4:3 one's, and turned too fast on a wide screen) */
static void test_the_covered_sky_turns_as_the_lens_sees(void)
{
    static uint8_t cover[N];
    static uint32_t ahead[H][W], turned[H][W];
    static GenSkyDeck deck;
    static const uint8_t FOG[3] = { 150, 150, 150 };
    gen_sky_clouds(GEN_SKY_DAY, cover);
    gen_sky_deck(&deck, cover);
    const float focal = (float)W * 0.34f;
    GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, FOG, 0, WEATHER_RAIN, &deck, focal, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &ahead[0][0], 0, H);
    const int across = (int)focal & ~7;   /* a whole number of dither patterns */
    shot.yaw = (int32_t)(atanf((float)across / focal) * (16777216.0f / 6.2831853f));
    gen_sky_paint(&shot, &turned[0][0], 0, H);
    int same = 0;
    for (int y = 0; y < LINE; y++) same += abs((int)(turned[y][W / 2] >> 8 & 255) - (int)(ahead[y][W / 2 + across] >> 8 & 255)) <= 2;
    CHECK(same >= LINE * 9 / 10);
}

/* the wind: under two texels of the cover a second (60 ticks), and every tick a little, not a jump every eighth */
static void test_the_covered_sky_drifts_slowly_and_evenly(void)
{
    CHECK(gen_sky_drift(0) == 0.0f);
    CHECK(fabsf(gen_sky_drift(60) - 1.875f) < 0.001f);
    CHECK(gen_sky_drift(1) > 0.0f && gen_sky_drift(2) > gen_sky_drift(1));
}

/* Render Scale 2x and 3x: 480 rows of the sky (blocks of 2 and 3 pixels); 1x keeps its 240. The stars are today's, as many and where they were, small in
 * their place and about one in ten as big as before */
static void test_the_sky_has_480_rows_over_1x(void)
{
    enum { WIDE = 1024, TALL = 1440 };
    static uint8_t cover[N], none[N];
    static uint32_t out[TALL][WIDE];
    gen_sky_clouds(GEN_SKY_DAY, cover);
    for (int scale = 1; scale <= 3; scale++) {
        const int height = 480 * scale, step = scale == 1 ? 2 : scale;
        const GenSkyShot shot = { GEN_SKY_DAY, WIDE, height, height - 60, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, WIDE * 0.714f, 0, NULL, NULL, 0 };
        gen_sky_paint(&shot, &out[0][0], 0, height);
        int uneven = 0, finer = 0;
        for (int y = 0; y + 2 * step <= height - 60; y += 2 * step) {
            for (int k = 1; k < step; k++) uneven += memcmp(out[y], out[y + k], sizeof out[y]) != 0;
            finer += memcmp(out[y], out[y + step], sizeof out[y]) != 0;
        }
        CHECK(uneven == 0 && finer > 0);
    }
    const GenSkyShot night = { GEN_SKY_NIGHT, WIDE, 960, 899, 0, 0, 0, 0, none, NULL, 0, 0, NULL, WIDE * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&night, &out[0][0], 0, 960);
    int stars = 0, big = 0, odd = 0;
    for (int y = 0; y < 800; y += 4)
        for (int x = 0; x < WIDE; x += 4) {
            int lit = 0;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) lit += (out[y + j][x + i] & 255) > 170;
            stars += lit > 0, big += lit == 16, odd += lit != 0 && lit != 4 && lit != 16;
        }
    CHECK(odd == 0);
    CHECK(stars > 40 && stars < 120);   /* one in 700 of 51200 cells: 73 */
    CHECK(big * 100 > stars * 3 && big * 100 < stars * 25);
}

enum { BOLT = 0xEBF0FF, GROWN = 9 };   /* a flash's tick by which the bolt is whole */

typedef struct { int pixels, top, bottom, left, right; } Core;

/* where the bolt's own colour is in `a` */
static Core core_of(uint32_t (*a)[W])
{
    Core c = { 0, H, -1, W, -1 };
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if ((a[y][x] & 0xffffffu) != BOLT) continue;
            c.pixels++;
            c.top = y < c.top ? y : c.top, c.bottom = y > c.bottom ? y : c.bottom;
            c.left = x < c.left ? x : c.left, c.right = x > c.right ? x : c.right;
        }
    return c;
}

static int changed(uint32_t (*a)[W], uint32_t (*b)[W], int first, int last)
{
    int n = 0;
    for (int y = first; y < last; y++)
        for (int x = 0; x < W; x++) n += a[y][x] != b[y][x];
    return n;
}

static void storm_shot(GenSkyShot *shot)
{
    static uint8_t cover[N];
    static GenSkyDeck deck;
    static const uint8_t GREY[3] = { 110, 116, 128 };
    gen_sky_clouds(GEN_SKY_DAY, cover);
    gen_sky_deck(&deck, cover);
    *shot = (GenSkyShot){ GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, GREY, 0, WEATHER_STORM, &deck, (float)W * 0.714f, 0, NULL, NULL, 0 };
}

/* a strike with a bolt (not the clouds' glow alone) whose thunder comes after `lo`..`hi` ticks */
static uint32_t strike_with_a_bolt(const GenSkyShot *shot, int lo, int hi)
{
    static uint32_t out[H][W];
    for (uint32_t strike = 1000; strike < 9000; strike++) {
        const int delay = weather_thunder_delay(strike);
        if (delay < lo || delay > hi) continue;
        const GenSkyBolt bolt = { strike, GROWN, 15, 0.0f };
        memset(out, 0, sizeof out);
        gen_sky_bolt(shot, &bolt, &out[0][0], 0, H);
        const Core c = core_of(out);
        if (c.pixels > 0 && c.bottom >= LINE - 2) return strike;
    }
    return 0;
}

static void test_the_storm_sky_is_darker_with_a_pale_horizon(void)
{
    static uint32_t storm[H][W], rain[H][W];
    GenSkyShot shot;
    storm_shot(&shot);
    gen_sky_paint(&shot, &storm[0][0], 0, H);
    shot.weather = WEATHER_RAIN;
    gen_sky_paint(&shot, &rain[0][0], 0, H);
    long high_storm = 0, high_rain = 0, low_storm = 0;
    for (int x = 0; x < W; x++) {
        for (int y = 0; y < 16; y++) high_storm += storm[y][x] >> 8 & 255, high_rain += rain[y][x] >> 8 & 255;
        for (int y = LINE - 16; y < LINE; y++) low_storm += storm[y][x] >> 8 & 255;
    }
    CHECK(high_storm * 100 < high_rain * 82);
    CHECK(low_storm * 100 > high_storm * 130);
}

static void test_a_bolt_falls_to_the_horizon(void)
{
    static uint32_t sky[H][W], lit[H][W], split[H][W];
    GenSkyShot shot;
    storm_shot(&shot);
    gen_sky_paint(&shot, &sky[0][0], 0, H);
    GenSkyBolt bolt = { strike_with_a_bolt(&shot, 30, 240), GROWN, 15, 0.0f };
    memcpy(lit, sky, sizeof sky);
    gen_sky_bolt(&shot, &bolt, &lit[0][0], 0, H);
    const Core c = core_of(lit);
    CHECK(c.pixels > 0 && c.bottom >= LINE - 2 && c.bottom <= LINE && c.top < LINE - H / 10);
    CHECK(c.left < W / 2 + W / 5 && c.right > W / 2 - W / 5);   /* straight ahead */
    CHECK(changed(lit, sky, LINE + 1, H) == 0);
    memcpy(split, sky, sizeof sky);
    gen_sky_bolt(&shot, &bolt, &split[0][0], 0, 37);
    gen_sky_bolt(&shot, &bolt, &split[0][0], 37, H);
    CHECK(memcmp(split, lit, sizeof lit) == 0);
    bolt.age = 15;   /* the bolt is gone before the flash is: the clouds still glow */
    memcpy(lit, sky, sizeof sky);
    gen_sky_bolt(&shot, &bolt, &lit[0][0], 0, H);
    CHECK(core_of(lit).pixels == 0 && changed(lit, sky, 0, H) > 0);
    bolt.age = GROWN, bolt.level = 0;
    memcpy(lit, sky, sizeof sky);
    gen_sky_bolt(&shot, &bolt, &lit[0][0], 0, H);
    CHECK(changed(lit, sky, 0, H) == 0);
}

static void test_a_bolt_keeps_to_the_compass(void)
{
    static uint32_t ahead[H][W], turned[H][W];
    GenSkyShot shot;
    storm_shot(&shot);
    const GenSkyBolt bolt = { strike_with_a_bolt(&shot, 30, 240), GROWN, 15, 0.0f };
    gen_sky_bolt(&shot, &bolt, &ahead[0][0], 0, H);
    shot.yaw = (int32_t)(atanf(64.0f / shot.focal) * (16777216.0f / 6.2831853f));
    gen_sky_bolt(&shot, &bolt, &turned[0][0], 0, H);
    const Core a = core_of(ahead), b = core_of(turned);
    CHECK(abs((a.left - b.left) - 64) <= 6);
    shot.yaw = 1 << 23;   /* behind: none of it */
    memset(turned, 0, sizeof turned);
    gen_sky_bolt(&shot, &bolt, &turned[0][0], 0, H);
    CHECK(core_of(turned).pixels == 0);
}

/* the thunder's delay is the distance: over many strikes, the near ones stand taller and draw more */
static void test_a_near_bolt_is_larger(void)
{
    static uint32_t out[H][W];
    GenSkyShot shot;
    storm_shot(&shot);
    long tall[2] = { 0, 0 }, drawn[2] = { 0, 0 }, count[2] = { 0, 0 };
    for (uint32_t strike = 1000; strike < 9000; strike++) {
        const int delay = weather_thunder_delay(strike), far = delay >= 210;
        if (delay > 60 && !far) continue;
        if (count[far] >= 20) continue;
        const GenSkyBolt bolt = { strike, GROWN, 15, 0.0f };
        memset(out, 0, sizeof out);
        gen_sky_bolt(&shot, &bolt, &out[0][0], 0, H);
        const Core c = core_of(out);
        if (c.pixels == 0) continue;
        tall[far] += LINE - c.top, drawn[far] += c.pixels, count[far]++;
    }
    CHECK(count[0] == 20 && count[1] == 20);
    CHECK(tall[0] > tall[1] + 20 * (H / 24));
    CHECK(drawn[0] > drawn[1]);
}

/* born small under the cloud, it grows downwards, its branches with it, and is gone at once */
static void test_a_bolt_grows(void)
{
    static uint32_t out[H][W];
    GenSkyShot shot;
    storm_shot(&shot);
    GenSkyBolt bolt = { strike_with_a_bolt(&shot, 30, 90), 0, 15, 0.0f };
    Core at[4];
    static const int AGES[4] = { 0, 4, GROWN, 14 };
    for (int i = 0; i < 4; i++) {
        bolt.age = AGES[i];
        memset(out, 0, sizeof out);
        gen_sky_bolt(&shot, &bolt, &out[0][0], 0, H);
        at[i] = core_of(out);
    }
    CHECK(at[0].pixels > 0 && at[0].pixels * 3 < at[2].pixels && at[0].pixels < at[1].pixels && at[1].pixels < at[2].pixels);
    CHECK(at[0].bottom < at[1].bottom && at[1].bottom < at[2].bottom);
    CHECK(at[0].top == at[2].top);
    CHECK(at[3].pixels == 0);
}

/* no two alike: narrow forks and wide trees; most fall to the ground at the horizon, some stop in the air */
static void test_the_bolts_differ(void)
{
    static uint32_t out[H][W];
    GenSkyShot shot;
    storm_shot(&shot);
    int ground = 0, air = 0, drawn = 0, narrow = 0, wide = 0;
    for (uint32_t strike = 1000; strike < 1200; strike++) {
        const GenSkyBolt bolt = { strike, GROWN, 15, 0.0f };
        memset(out, 0, sizeof out);
        gen_sky_bolt(&shot, &bolt, &out[0][0], 0, H);
        const Core c = core_of(out);
        if (c.pixels == 0) continue;
        drawn++;
        ground += c.bottom >= LINE - 2;
        air += c.bottom < LINE - H / 40;
        const int across = c.right - c.left + 1, down = c.bottom - c.top + 1;
        narrow += across * 2 < down;
        wide += across > down;
    }
    CHECK(ground > drawn / 2 && air > drawn / 8 && ground + air <= drawn);
    CHECK(narrow > drawn / 10 && wide > drawn / 10);
}

/* the trunk's thickness on a shot `height` rows tall: the thinnest run of the bolt's colour through its foot on the horizon's row, over the strikes that
 * reach it and whose thunder comes after `lo`..`hi` ticks */
static int trunk_at_the_foot(int height, int lo, int hi)
{
    enum { WIDE = 1024, TALL = 1440 };
    static uint32_t out[TALL][WIDE];
    GenSkyShot shot;
    storm_shot(&shot);
    shot.width = WIDE, shot.height = height, shot.line = height - 60, shot.focal = (float)WIDE * 0.714f;
    int thinnest = WIDE, strikes = 0;
    for (uint32_t strike = 1000; strike < 9000 && strikes < 40; strike++) {
        const int delay = weather_thunder_delay(strike);
        if (delay < lo || delay > hi) continue;
        const GenSkyBolt bolt = { strike, GROWN, 15, 0.0f };
        uint32_t *const row = out[shot.line];
        memset(row, 0, sizeof out[0]);
        gen_sky_bolt(&shot, &bolt, &out[0][0], shot.line, shot.line + 1);
        if ((row[WIDE / 2] & 0xffffffu) != BOLT) continue;
        int left = WIDE / 2, right = WIDE / 2;
        while (left > 0 && (row[left - 1] & 0xffffffu) == BOLT) left--;
        while (right < WIDE - 1 && (row[right + 1] & 0xffffffu) == BOLT) right++;
        strikes++;
        thinnest = right - left + 1 < thinnest ? right - left + 1 : thinnest;
    }
    CHECK(strikes > 5);
    return thinnest;
}

/* finer from Render Scale 2x up: at 2x a near trunk is 3 pixels and a far one 1, at 3x 4 and 2; 1x keeps its 4 and 2 */
static void test_the_bolts_are_thin_over_1x(void)
{
    CHECK(trunk_at_the_foot(480, 30, 90) == 4 && trunk_at_the_foot(480, 200, 240) == 2);
    CHECK(trunk_at_the_foot(960, 30, 90) == 3 && trunk_at_the_foot(960, 200, 240) == 1);
    CHECK(trunk_at_the_foot(1440, 30, 90) == 4 && trunk_at_the_foot(1440, 200, 240) == 2);
}

static void test_the_strikes_are_mostly_ahead_and_some_only_glow(void)
{
    static uint32_t out[H][W];
    GenSkyShot shot;
    storm_shot(&shot);
    shot.yaw = 3 << 20;
    const float heading = 6.2831853f * 3.0f / 16.0f, half = atanf((float)W / 2 / shot.focal);
    int ahead = 0, glow_only = 0;
    for (uint32_t strike = 1000; strike < 1400; strike++) {
        const float at = gen_sky_bolt_azimuth(&shot, strike);
        CHECK(at == gen_sky_bolt_azimuth(&shot, strike));
        const float off = fabsf(remainderf(at - heading, 6.2831853f));
        ahead += off < half;
        const GenSkyBolt bolt = { strike, 0, 15, heading };
        memset(out, 0, sizeof out);
        gen_sky_bolt(&shot, &bolt, &out[0][0], 0, H);
        glow_only += core_of(out).pixels == 0;
    }
    CHECK(ahead > 220 && ahead < 380);
    CHECK(glow_only > 60 && glow_only < 140);
}

/* the flash whitens the storm's sky part of the way only: a bolt on a white sky is not seen */
static void test_the_flash_leaves_the_bolt_seen(void)
{
    CHECK(gen_sky_flash_level(0) == 0 && gen_sky_flash_level(1) == 1 && gen_sky_flash_level(15) == 6);
    for (int level = 1; level <= 15; level++) CHECK(gen_sky_flash_level(level) >= gen_sky_flash_level(level - 1));
}

static void test_the_sun_and_the_stars(void)
{
    static uint8_t cover[N];
    static uint32_t out[H][W];
    GenSkyShot shot = { GEN_SKY_DUSK, W, H, LINE, 0, 1, 100, 50, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, &out[0][0], 0, H);
    uint8_t sun[3];
    gen_sky_sun_colour(GEN_SKY_DUSK, sun);
    CHECK(near_rgb(out[50][100], sun, 3) && !near_rgb(out[50][130], sun, 20));
    int stars[2] = { 0, 0 };
    for (int night = 0; night < 2; night++) {
        shot.hour = night ? GEN_SKY_NIGHT : GEN_SKY_DUSK, shot.body = 0;
        gen_sky_paint(&shot, &out[0][0], 0, H);
        for (int y = 0; y < LINE - 20; y++)
            for (int x = 0; x < W; x++) stars[night] += (out[y][x] & 255) > 170;
    }
    CHECK(stars[0] == 0 && stars[1] > 10 && stars[1] < 400);
}

/* the track's horizon picture with its sky cut out: the land's texels as they were, the sky's one marker the land does not use */
static void test_the_art_is_cut_to_its_land(void)
{
    static const uint8_t art[6] = { 3, 255, 9, 254, 9, 3 }, land[6] = { 0, 1, 0, 1, 1, 0 };
    uint8_t out[6];
    CHECK(gen_sky_cut(art, land, 6, out, 255) == 253);
    CHECK(out[0] == 253 && out[1] == 255 && out[2] == 253 && out[3] == 254 && out[4] == 9 && out[5] == 253);
    static uint8_t all[256], every[256], cut[256];
    for (int i = 0; i < 256; i++) all[i] = (uint8_t)i, every[i] = 1;
    CHECK(gen_sky_cut(all, every, 256, cut, 255) == -1);
}

/* the picture's soft edge: the land's first rows that are still partly sky take the hill's colour; a clean edge, and land too thin to tell, stay */
static void test_the_edge_is_cleaned_of_sky(void)
{
    /* 1 sky blue, 2 a mix of sky and hill, 3 the hill, 4 the hill's own lighter green */
    static uint8_t palette[768];
    static const uint8_t rgb[5][3] = { { 0, 0, 0 }, { 95, 175, 224 }, { 97, 157, 186 }, { 101, 123, 107 }, { 108, 130, 110 } };
    memcpy(palette, rgb, sizeof rgb);
    static const uint8_t land[6][4] = { { 0, 0, 0, 0 }, { 1, 1, 1, 1 }, { 1, 1, 1, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 } };
    uint8_t art[6][4] = { { 1, 1, 1, 1 }, { 2, 4, 2, 2 }, { 3, 2, 3, 1 }, { 3, 3, 1, 1 }, { 3, 3, 1, 1 }, { 3, 3, 1, 1 } };
    gen_sky_clean_edge(&art[0][0], &land[0][0], 4, 6, palette);
    CHECK(art[1][0] == 3);                               /* the blue row */
    CHECK(art[1][1] == 4 && art[2][1] == 3);             /* the hill's own lighter texel stays; a blue second row is cleaned */
    CHECK(art[1][2] == 2);                               /* two texels of land: thin, left whole */
    CHECK(art[1][3] == 2);                               /* one */
    CHECK(art[0][0] == 1 && art[3][0] == 3);             /* the sky and the hill under are not touched */
}

/* the wider dither's shares: three rows of land under the sky, none where the land is thinner */
static void test_the_edge_has_its_shares_of_sky(void)
{
    static const uint8_t land[5][2] = { { 0, 0 }, { 1, 1 }, { 1, 1 }, { 1, 0 }, { 1, 0 } };
    uint8_t cover[5][2];
    gen_sky_edge_cover(&land[0][0], 2, 5, &cover[0][0]);
    CHECK(cover[0][0] == 0 && cover[1][0] == 153 && cover[2][0] == 89 && cover[3][0] == 38 && cover[4][0] == 0);
    CHECK(cover[1][1] == 0 && cover[2][1] == 0);
}

/* a second marker under a ceiling: the mirror's, apart from the view's */
static void test_a_second_marker_stays_below_the_ceiling(void)
{
    static const uint8_t art[3] = { 3, 253, 9 }, land[3] = { 0, 1, 0 };
    uint8_t out[3];
    CHECK(gen_sky_cut(art, land, 3, out, 254) == 254 && out[0] == 254);
    CHECK(gen_sky_cut(art, land, 3, out, 253) == 252 && out[0] == 252 && out[1] == 253);
}

/* a sea horizon: the rows the drawing hazes over take the sea's own, turned over, and at dawn and dusk the far sea leans to the sky's low colour */
static void test_the_sea_fills_the_haze_and_takes_the_skys_low_colour(void)
{
    static uint8_t palette[768], usable[256], texels[4 * 40];
    for (int i = 0; i < 256; i++) palette[3 * i] = palette[3 * i + 1] = palette[3 * i + 2] = (uint8_t)i, usable[i] = 1;
    for (int y = 0; y < 40; y++) memset(texels + 4 * y, y < 10 ? 250 : y < 14 ? 200 : 20 + y, 4);   /* sky, haze, sea from row 14 */
    gen_sky_sea(texels, 4, 40, 10, 14, palette, usable, (const uint8_t[3]){ 240, 240, 240 }, 0.0f);
    CHECK(texels[4 * 9] == 250);
    for (int y = 10; y < 14; y++) CHECK(texels[4 * y] == 20 + (27 - y));   /* row 13 is row 14's, row 12 row 15's */
    CHECK(texels[4 * 14] == 34 && texels[4 * 39] == 59);
    gen_sky_sea(texels, 4, 40, 10, 14, palette, usable, (const uint8_t[3]){ 240, 240, 240 }, 0.6f);
    CHECK(texels[4 * 9] == 250);
    const int horizon = texels[4 * 10] + texels[4 * 10 + 1] + texels[4 * 10 + 2] + texels[4 * 10 + 3];
    CHECK(horizon > 4 * 120 && horizon < 4 * 200);   /* 0.6 of the way from about 37 to 240 */
    CHECK(texels[4 * 18] > 38 && texels[4 * 18] < horizon / 4);   /* fading */
    CHECK(texels[4 * 30] == 50);   /* the near sea as drawn */
    for (int y = 14; y < 40; y++) memset(texels + 4 * y, 20 + y, 4);
    gen_sky_sea(texels, 4, 40, 2, 14, palette, usable, (const uint8_t[3]){ 240, 240, 240 }, 0.0f);
    for (int y = 2; y < 14; y++) CHECK(texels[4 * y] >= 34 && texels[4 * y] <= 39);   /* a tall haze: only the far rows */
}

/* the mist at the hills' foot (Vertigo Ridge, Industrial): the land leans to the sky's low colour, most at the level row and under it, least at
 * the crests; the sky's marker stays */
static void test_the_haze_stands_on_the_hills_foot(void)
{
    static uint8_t palette[768], usable[256], texels[4 * 40];
    for (int i = 0; i < 256; i++) palette[3 * i] = palette[3 * i + 1] = palette[3 * i + 2] = (uint8_t)i, usable[i] = 1;
    usable[250] = 0;
    for (int y = 0; y < 40; y++) memset(texels + 4 * y, y < 10 ? 250 : 20, 4);
    texels[4 * 20 + 1] = 250;   /* a gap between two hills */
    gen_sky_haze(texels, 4, 40, 30, palette, usable, 250, (const uint8_t[3]){ 240, 240, 240 }, 0.8f);
    for (int x = 0; x < 4; x++) CHECK(texels[4 * 9 + x] == 250);
    CHECK(texels[4 * 20 + 1] == 250);
    CHECK(texels[4 * 10] >= 12 && texels[4 * 10] < 70);        /* the crest: hardly any (the dither's 8) */
    CHECK(texels[4 * 15] > 80 && texels[4 * 15] < 140);        /* a quarter of the way down */
    CHECK(texels[4 * 20] > 185 && texels[4 * 20] < 205);       /* half way: all of it */
    CHECK(texels[4 * 30] > 185 && texels[4 * 30] < 205);       /* the level row: 0.8 of the way */
    CHECK(texels[4 * 39] > 185 && texels[4 * 39] < 205);       /* and under it */
}

static void test_only_the_misty_tracks_have_a_haze(void)
{
    CHECK(gen_sky_mood("TR3")->haze > 0.0f && gen_sky_mood("TR7")->haze > 0.0f);
    static const char *const CLEAR[] = { "CL1", "CY1", "TR4", "TR6" };
    for (size_t i = 0; i < sizeof CLEAR / sizeof *CLEAR; i++) CHECK(gen_sky_mood(CLEAR[i])->haze == 0.0f);
}

/* a haze taller than the far water (CL3's): no drawing shows twice in it, each row is one of the far rows slid along */
static void test_a_tall_haze_takes_the_far_rows_without_repeating(void)
{
    enum { W = 64, H = 40, TOP = 2, SEA = 23 };
    static uint8_t palette[768], usable[256], texels[W * H];
    for (int i = 0; i < 256; i++) palette[3 * i] = palette[3 * i + 1] = palette[3 * i + 2] = (uint8_t)i, usable[i] = 1;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) texels[W * y + x] = (uint8_t)((y * 41 + x * x * 7 + x) % 251);
    gen_sky_sea(texels, W, H, TOP, SEA, palette, usable, (const uint8_t[3]){ 0, 0, 0 }, 0.0f);
    for (int y = TOP; y < SEA; y++) {
        int found = 0;
        for (int from = SEA; from < SEA + 6 && !found; from++)
            for (int shift = 0; shift < W && !found; shift++) {
                int x = 0;
                while (x < W && texels[W * y + x] == texels[W * from + (x + shift) % W]) x++;
                found = x == W;
            }
        CHECK(found);
        for (int other = TOP; other < y; other++) CHECK(memcmp(texels + W * y, texels + W * other, W) != 0);
    }
}

/* a mirror's sky is the rear one turned over: column x takes column flip - x, kept inside the picture */
static void test_the_mirror_takes_its_sky_turned_over(void)
{
    static const uint8_t frame[6] = { 7, 7, 1, 7, 7, 7 };
    static const uint32_t sky[6] = { 100, 101, 102, 103, 104, 105 };
    const GenSkyUnder under = { frame, sky, 6, 1, 7, NULL, 4 };
    const PlatformOverlay o = gen_sky_under(&under);
    uint32_t row[6] = { 1, 1, 1, 1, 1, 1 };
    o.blend(o.ctx, row, 0, 0, 6);
    CHECK(row[0] == 104 && row[1] == 103 && row[2] == 1 && row[3] == 101 && row[4] == 100 && row[5] == 100);
}

/* where the mirror's sky is on the picture: the rows with a run of its marker (a stray pixel is not one), and their ends */
static void test_the_mirror_is_found_by_its_marker(void)
{
    static uint8_t frame[20][64];
    frame[1][2] = 7;                                    /* a stray */
    for (int y = 4; y < 9; y++) memset(&frame[y][10], 7, 40);
    memset(&frame[9][10], 7, 17);                       /* the road covers the rest */
    GenSkyBox box;
    CHECK(gen_sky_find(&frame[0][0], 64, 20, 7, &box) && box.left == 10 && box.right == 49 && box.top == 4 && box.bottom == 9);
    CHECK(!gen_sky_find(&frame[0][0], 64, 20, 8, &box));
}

/* the hour's light on the world, to go with its sky: dawn and dusk have their own, noon and night keep the track's */
static void test_dawn_and_dusk_light_the_world(void)
{
    float tint[3] = { 1, 1, 1 };
    CHECK(gen_sky_tint(GEN_SKY_DUSK, tint) && tint[0] > 0.97f && tint[1] < 0.67f && tint[2] < 0.39f);
    CHECK(gen_sky_tint(GEN_SKY_DAWN, tint) && tint[0] < 0.91f && tint[1] > 0.73f && tint[2] > 0.71f);
    CHECK(!gen_sky_tint(GEN_SKY_DAY, tint) && !gen_sky_tint(GEN_SKY_NIGHT, tint) && tint[0] < 0.91f);
}

/* the sun's way from the eye, the light's own angles: azimuth 0 toward +x, a quarter turn toward +z, y up */
static void test_the_sun_stands_where_the_light_has_it(void)
{
    int32_t w[3];
    gen_sky_sun_way(0.0f, 0.0f, w);
    CHECK(w[0] == 1 << 20 && w[1] == 0 && w[2] == 0);
    gen_sky_sun_way(1.57079633f, 0.0f, w);
    CHECK(abs(w[0]) <= 1 && abs(w[2] - (1 << 20)) <= 1);
    gen_sky_sun_way(3.14159265f, 0.52359878f, w);
    CHECK(w[0] < -900000 && abs(w[1] - (1 << 19)) <= 1 && abs(w[2]) <= 1);
}

/* what fills the frame under the picture takes its last pixel: with the foot's row that is the marker, so the ground that fades shows there */
static uint8_t under_fill;
static void keep_fill(void *user, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t colour) { (void)user, (void)x, (void)y, (void)w, (void)h; under_fill = colour; }
static void no_band(void *user, const FshEntry *horz, int32_t x_offset, int32_t first_row, int32_t x, int32_t y) { (void)user, (void)horz, (void)x_offset, (void)first_row, (void)x, (void)y; }

static void test_under_the_picture_is_marked(void)
{
    uint8_t texels[4 * 3] = { 9, 9, 9, 9, 1, 2, 3, 4 };
    gen_sky_foot_row(texels, 4, 2, 0, 9);
    CHECK(texels[4] == 1 && texels[7] == 4);
    FshEntry art = { 0 };
    art.width = 4, art.height = 3, art.payload = texels, art.payload_size = sizeof texels;
    const HorizonBox box = { 0, 0, 100, 100 };
    const HorizonFlatSink sink = { NULL, keep_fill, no_band };
    horizon_flat(&art, 0, 0, 0, 1 << 16, &box, 50, &sink);
    CHECK(under_fill == 9);

    /* a picture with a flat skirt under its texture: the skirt is marked too, the ground fades from the texture */
    uint8_t skirt[4 * 4] = { 1, 2, 3, 4, 5, 5, 5, 5, 5, 5, 5, 5 };
    gen_sky_foot_row(skirt, 4, 3, 0, 9);
    CHECK(skirt[0] == 1 && skirt[3] == 4);
    CHECK(skirt[4] == 9 && skirt[11] == 9 && skirt[15] == 9);

    /* flat rows that reach above the picture's level row are land (Lost Vegas' black city under its mountains): none is marked; wholly under it, they are */
    uint8_t town[4 * 5] = { 1, 2, 3, 4, 1, 2, 3, 4, 5, 5, 5, 5, 5, 5, 5, 5 };
    gen_sky_foot_row(town, 4, 4, 3, 9);
    CHECK(town[8] == 5 && town[15] == 5 && town[16] == 9);
    gen_sky_foot_row(town, 4, 4, 1, 9);
    CHECK(town[4] == 1 && town[8] == 9 && town[15] == 9);
}

/* a mirror's sky has no ground of its own: the horizon's colour goes on under it, to its picture */
static void test_no_ground_behind(void)
{
    static uint8_t cover[N];
    static uint32_t px[W * H];
    const GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, NULL, -1 };
    gen_sky_paint(&shot, px, 0, H);
    CHECK(memcmp(px + (size_t)(LINE + 1) * W, px + (size_t)LINE * W, W * sizeof *px) == 0);
    CHECK(memcmp(px + (size_t)(H - 1) * W, px + (size_t)LINE * W, W * sizeof *px) == 0);
    gen_sky_paint(&shot, px, LINE + 10, H);   /* a mirror whose rows are all under the line */
    CHECK(memcmp(px + (size_t)(LINE + 10) * W, px + (size_t)LINE * W, W * sizeof *px) == 0);
}

/* the margin a tilted sky is sheared from: rows above the frame's top, painted before `out` */
static void test_rows_above_the_frame(void)
{
    static uint8_t cover[N];
    static uint32_t px[W * (H + 12)], plain[W * H];
    const GenSkyShot shot = { GEN_SKY_DAY, W, H, LINE, 0, 0, 0, 0, cover, NULL, 0, 0, NULL, W * 0.714f, 0, NULL, NULL, 0 };
    gen_sky_paint(&shot, px + 12 * W, -12, H);
    gen_sky_paint(&shot, plain, 0, H);
    CHECK(memcmp(px + 12 * W, plain, sizeof plain) == 0);
}

/* the covered sky's pixels as they were when its rows were worked out one block at a time: every weather, hour and block size, widths that leave a
 * short group at the row's end. The columns are given, so no maths of the machine's library is in the words. */
static void test_the_covered_sky_keeps_its_pixels(void)
{
    static uint8_t cover[N];
    static GenSkyDeck deck;
    static uint32_t out[480 * 646];
    static GenSkyColumn columns[646];
    static const uint8_t HORIZON[3] = { 150, 156, 166 };
    static const int WEATHERS[] = { WEATHER_RAIN, WEATHER_STORM, WEATHER_FOG }, SIZES[][2] = { { 322, 200 }, { 646, 480 } };
    gen_sky_clouds(GEN_SKY_DAY, cover);
    gen_sky_deck(&deck, cover);
    uint64_t hash = 1469598103934665603ull;
    for (int w = 0; w < 3; w++)
        for (int size = 0; size < 2; size++)
            for (int frame = 0; frame < 8; frame++) {
                const int width = SIZES[size][0], height = SIZES[size][1];
                for (int x = 0; x < width; x++) {
                    const float side = (float)(x - width / 2 + frame * 137) / 400.0f, k = 1.0f + side * side;
                    columns[x] = (GenSkyColumn){ (1.0f - side * side) / k, 2.0f * side / k };   /* a point of the unit circle */
                }
                GenSkyShot shot = { (GenSkyHour)(frame % GEN_SKY_HOURS), width, height, height / 2 + frame, 0, 0, 0, 0, cover, HORIZON,
                                    (float)frame * 93.7f - 200.0f, WEATHERS[w], &deck, (float)width * 0.714f, NULL, columns, NULL, -1 };
                gen_sky_paint(&shot, out, 0, height);
                for (int i = 0; i < width * height; i++) hash = (hash ^ out[i]) * 1099511628211ull;
            }
    if (hash != 0xae59c08f979a4c68ull) fprintf(stderr, "covered sky %016llx\n", (unsigned long long)hash);
    CHECK(hash == 0xae59c08f979a4c68ull);
}

int main(void)
{
    test_the_covered_sky_keeps_its_pixels();
    test_moods();
    test_mood_skies();
    test_dusk_is_purple_over_orange();
    test_every_hour_has_its_own_clouds();
    test_clouds_tile();
    test_the_sun_has_a_soft_edge();
    test_the_sky_shows_through_the_marker();
    test_the_edge_is_cleaned_of_sky();
    test_the_edge_has_its_shares_of_sky();
    test_the_frame_is_painted_by_the_horizon();
    test_under_the_picture_is_marked();
    test_no_ground_behind();
    test_rows_above_the_frame();
    test_the_clouds_turn_with_the_view();
    test_the_sky_turns_as_the_lens_sees();
    test_the_covered_sky_turns_as_the_lens_sees();
    test_the_covered_sky_drifts_slowly_and_evenly();
    test_the_clear_sky_is_a_few_flat_colours();
    test_a_cloudy_noon_has_no_seam();
    test_a_cloudy_noons_dots_do_not_repeat();
    test_the_storm_sky_is_darker_with_a_pale_horizon();
    test_a_bolt_falls_to_the_horizon();
    test_a_bolt_keeps_to_the_compass();
    test_a_near_bolt_is_larger();
    test_the_bolts_are_thin_over_1x();
    test_a_bolt_grows();
    test_the_bolts_differ();
    test_the_strikes_are_mostly_ahead_and_some_only_glow();
    test_the_flash_leaves_the_bolt_seen();
    test_the_gradient_is_dithered();
    test_the_dots_mix_close_tones();
    test_a_cloudy_noon_is_near_white();
    test_the_overcast_takes_the_weathers_colour();
    test_the_storms_clouds_are_heavier_than_the_rains();
    test_fog_is_an_almost_plain_sky();
    test_a_hue_keeps_the_brightness();
    test_the_rain_at_dawn_and_dusk_is_a_warm_grey();
    test_the_rain_at_dawn_and_dusk_warms_to_the_horizon();
    test_the_columns_once_a_frame();
    test_the_sky_has_480_rows_over_1x();
    test_the_sun_and_the_stars();
    test_the_art_is_cut_to_its_land();
    test_the_ground_fades_from_the_picture();
    test_a_second_marker_stays_below_the_ceiling();
    test_the_sea_fills_the_haze_and_takes_the_skys_low_colour();
    test_the_haze_stands_on_the_hills_foot();
    test_only_the_misty_tracks_have_a_haze();
    test_a_tall_haze_takes_the_far_rows_without_repeating();
    test_the_mirror_takes_its_sky_turned_over();
    test_the_mirror_is_found_by_its_marker();
    test_dawn_and_dusk_light_the_world();
    test_the_sun_stands_where_the_light_has_it();
    return TEST_REPORT();
}
