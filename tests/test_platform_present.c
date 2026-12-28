/* platform_present through the texture's locked memory against the buffer-and-upload path and a per-pixel reference. SDL's
 * dummy video driver and its software renderer: what the renderer drew is read back with SDL_RenderReadPixels.
 * Included, not linked, to reach the renderer and the pacing (platform_sdl3.c and platform_present_sdl3.c). */
#include "platform/sdl3/platform_sdl3.c"
#include "platform/sdl3/platform_present_sdl3.c"
#include "platform/sdl3/input_script.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t *readback(void)
{
    SDL_Surface *s = SDL_RenderReadPixels(sdl3_renderer, NULL);
    if (s == NULL) return NULL;
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_XRGB8888);
    SDL_DestroySurface(s);
    if (c == NULL) return NULL;
    uint32_t *out = malloc((size_t)c->w * (size_t)c->h * 4);
    if (out != NULL)
        for (int y = 0; y < c->h; y++) memcpy(out + (size_t)y * (size_t)c->w, (uint8_t *)c->pixels + (size_t)y * (size_t)c->pitch, (size_t)c->w * 4);
    SDL_DestroySurface(c);
    return out;
}

static void present_case(int width, int height, int threads, unsigned seed)
{
    PlatformConfig config = { width, height, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    uint8_t *px = malloc((size_t)width * (size_t)height);
    uint32_t *want = malloc((size_t)width * (size_t)height * 4);
    PlatformColor palette[256];
    for (int i = 0; i < 256; i++)
        palette[i] = (PlatformColor){ (uint8_t)(i * 7 + seed), (uint8_t)(i * 13 + 5 * seed), (uint8_t)(255 - i + seed) };
    platform_set_present_threads(threads);
    for (int frame = 0; frame < 3; frame++) {
        for (size_t i = 0; i < (size_t)width * height; i++) px[i] = (uint8_t)(((i + (size_t)frame * 977) * 2654435761u) >> 23);
        for (size_t i = 0; i < (size_t)width * height; i++)
            want[i] = (uint32_t)palette[px[i]].r << 16 | (uint32_t)palette[px[i]].g << 8 | palette[px[i]].b;
        for (int lock = 1; lock >= 0; lock--) {   /* locked texture, then the buffer and upload */
            platform_set_present_lock(lock);
            platform_present(px, palette);
            uint32_t *got = readback();
            CHECK(got != NULL);
            CHECK(got != NULL && memcmp(got, want, (size_t)width * height * 4) == 0);
            free(got);
        }
    }
    platform_set_present_lock(1);
    free(px), free(want);
    platform_shutdown();
}

/* platform_present_split: each pixel through the palette its mask value names, on the locked texture and on the buffer */
static void split_case(int width, int height, int threads, unsigned seed)
{
    PlatformConfig config = { width, height, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    const size_t count = (size_t)width * (size_t)height;
    uint8_t *px = malloc(count), *mask = malloc(count);
    uint32_t *want = malloc(count * 4);
    PlatformColor palette[256], world[256], half[256], lit[256], colour[2][256];
    for (int i = 0; i < 256; i++) {
        palette[i] = (PlatformColor){ (uint8_t)(i * 7 + seed), (uint8_t)(i * 13 + 5 * seed), (uint8_t)(255 - i + seed) };
        world[i] = (PlatformColor){ (uint8_t)(palette[i].r / 2), (uint8_t)(palette[i].g / 3), (uint8_t)(palette[i].b / 5) };
        half[i] = (PlatformColor){ (uint8_t)((palette[i].r + world[i].r) / 2), (uint8_t)((palette[i].g + world[i].g) / 2),
                                   (uint8_t)((palette[i].b + world[i].b) / 2) };
        lit[i] = (PlatformColor){ (uint8_t)(palette[i].g), (uint8_t)(palette[i].b / 2), (uint8_t)(palette[i].r / 3) };   /* gauge_light's, mask 3 */
    }
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 256; i++)   /* gauge_light 5's: the palette of mask 4 + k */
            colour[k][i] = (PlatformColor){ (uint8_t)(palette[i].b + 40 * k), (uint8_t)(palette[i].r / 4 + k), (uint8_t)(palette[i].g + 9) };
    platform_set_lit_palette(lit);
    platform_set_lit_colours((const PlatformColor (*)[256])colour, 2);   /* two slots: masks 4 and 5 */
    platform_set_present_threads(threads);
    for (size_t i = 0; i < count; i++) {
        px[i] = (uint8_t)((i * 2654435761u) >> 23);
        mask[i] = (uint8_t)(((i * 40503u) >> 7) % 8);   /* 0..3 as before, 4 and 5 the colours, 6 and 7 slots not set: mask 3's palette */
        const PlatformColor c = mask[i] == 1 ? world[px[i]] : mask[i] == 2 ? half[px[i]] : mask[i] == 3 ? lit[px[i]] : mask[i] == 4 ? colour[0][px[i]]
                              : mask[i] == 5 ? colour[1][px[i]] : mask[i] >= 6 ? lit[px[i]] : palette[px[i]];
        want[i] = (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b;
    }
    for (int lock = 1; lock >= 0; lock--) {
        platform_set_present_lock(lock);
        platform_present_split(px, palette, world, half, mask);
        uint32_t *got = readback();
        CHECK(got != NULL);
        CHECK(got != NULL && memcmp(got, want, count * 4) == 0);
        free(got);
    }
    platform_set_present_lock(1);
    platform_set_lit_palette(NULL);
    platform_set_lit_colours(NULL, 0);
    free(px), free(mask), free(want);
    platform_shutdown();
}

static void invert(const void *ctx, uint32_t *px, int x, int y, int n)
{
    (void)ctx, (void)x, (void)y;
    for (int i = 0; i < n; i++) px[i] ^= 0x00ffffffu;
}

/* the overlay (platform.h): its rectangle's pixels blended after the palette, the others as they were, on the locked texture, the buffer and the split */
static void overlay_case(int width, int height, int threads)
{
    PlatformConfig config = { width, height, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    const size_t count = (size_t)width * (size_t)height;
    uint8_t *px = malloc(count), *mask = calloc(count, 1);
    uint32_t *want = malloc(count * 4);
    PlatformColor palette[256];
    for (int i = 0; i < 256; i++) palette[i] = (PlatformColor){ (uint8_t)i, (uint8_t)(i * 3), (uint8_t)(255 - i) };
    const PlatformOverlay o = { 7, 40, width, 100, invert, NULL, NULL };   /* past the right edge: clipped */
    for (size_t i = 0; i < count; i++) {
        px[i] = (uint8_t)(i * 31);
        const int x = (int)(i % (size_t)width), y = (int)(i / (size_t)width);
        want[i] = (uint32_t)palette[px[i]].r << 16 | (uint32_t)palette[px[i]].g << 8 | palette[px[i]].b;
        if (x >= o.x && y >= o.y && y < o.y + o.h) want[i] ^= 0x00ffffffu;
    }
    platform_set_present_threads(threads);
    platform_set_present_overlay(&o);
    for (int lock = 1; lock >= 0; lock--)
        for (int split = 0; split < 2; split++) {
            platform_set_present_lock(lock);
            if (split) platform_present_split(px, palette, palette, palette, mask);
            else platform_present(px, palette);
            uint32_t *got = readback();
            CHECK(got != NULL && memcmp(got, want, count * 4) == 0);
            free(got);
        }
    platform_set_present_overlay(NULL);
    platform_set_present_lock(1);
    free(px), free(mask), free(want);
    platform_shutdown();
}

/* the front end's fades are paced at 60 a second whatever the refresh rate: 17 steps (PALETTE_FADE_STEPS) last about 283 ms at 30, 60 and 144 Hz alike */
static void test_frontend_pace(void)
{
    const int hz[3] = { 30, 60, 144 };
    for (int k = 0; k < 3; k++) {
        refresh_hz = hz[k];
        CHECK_EQ_INT((int)platform_frontend_period_ns(), 16666666);   /* not the refresh's */
        CHECK_EQ_INT((int)platform_refresh_period_ns(), (int)(1000000000u / (unsigned)hz[k]));
        uint64_t now = 1000, next = 0, wait = 0, start = now;
        for (int step = 0; step < 17; step++) {
            next = pace_step(next, now, platform_frontend_period_ns(), &wait);
            now += wait + 20000;   /* the step's own work: 20 us */
        }
        const uint64_t ms = (now - start) / 1000000u;
        CHECK(ms >= 280 && ms <= 286);
        /* and the race's refresh as it was: 17 steps at its own rate */
        now = 1000, next = 0, start = now;
        for (int step = 0; step < 17; step++) {
            next = pace_step(next, now, platform_refresh_period_ns(), &wait);
            now += wait + 20000;
        }
        const uint64_t refresh_ms = (now - start) / 1000000u;
        CHECK(refresh_ms >= 17000u / (unsigned)hz[k] - 3 && refresh_ms <= 17000u / (unsigned)hz[k] + 3);
    }
    refresh_hz = VBLANK_HZ;
    uint64_t wait = 99;
    CHECK_EQ_INT((int)pace_step(5000, 100000000, 16666666, &wait) > 100000000, 1);   /* far behind: resynced, then one period on */
    CHECK_EQ_INT((int)wait, 16666666);
}

/* a driver that accepts the vsync and does not wait for it (forced off in its control panel): the dummy driver's present returns at once, and the pace is still the game's */
static void test_vsync_that_does_not_wait(void)
{
    enum { FRAMES = 60 };
    PlatformConfig config = { 64, 48, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    static uint8_t px[64 * 48];
    static PlatformColor palette[256];
    vsync_wished = 1, vsync_usable = 1, vsync_display_hz = 60.0, vsync_display_stale = false;
    vsync_wanted = vsync_applied = 1;
    for (int front = 0; front < 2; front++) {
        const uint64_t start = SDL_GetTicksNS();
        for (int i = 0; i < FRAMES; i++) {
            platform_present(px, palette);
            if (front) platform_wait_frontend_frame();
            else platform_wait_vblank();
        }
        CHECK((SDL_GetTicksNS() - start) / SDL_NS_PER_MS >= (FRAMES - 3) * 1000 / 60);   /* never faster than 60; a busy machine is only slower */
        CHECK_EQ_INT(vsync_applied, 1);   /* the case held: the vsync was on all along */
    }
    vsync_wished = vsync_usable = -1, vsync_wanted = vsync_applied = 0, vsync_display_stale = true;
    platform_shutdown();
}

/* auto: the display's own rate, whatever it is; 60 when it tells none */
static void test_auto_rate(void)
{
    PlatformConfig config = { 64, 48, "test", 0, 0, PLATFORM_REFRESH_AUTO };
    CHECK(platform_init(&config));
    const struct { double display; int hz; uint64_t period; } cases[] = { { 0.0, 60, 16666666 }, { 59.94, 60, 16683350 }, { 143.98, 144, 6945409 }, { 75.0, 75, 13333333 } };
    for (int k = 0; k < 4; k++) {
        vsync_display_hz = cases[k].display, vsync_display_stale = false;
        CHECK_EQ_INT(platform_refresh_hz(), cases[k].hz);
        CHECK_EQ_INT((int)platform_refresh_period_ns(), (int)cases[k].period);
    }
    vsync_display_stale = true;
    platform_shutdown();
}

/* a race's frames ask the vsync for their own rate, not the one the menus left, and a present that does not wait is held to that rate */
static void test_race_frames(void)
{
    PlatformConfig config = { 64, 48, "test", 0, 0, 120 };
    CHECK(platform_init(&config));
    static uint8_t px[64 * 48];
    static PlatformColor palette[256];
    CHECK_EQ_INT(platform_race_frame_due(), -1);   /* no vsync here (the dummy driver): the caller's own timer */
    vsync_wished = 1, vsync_usable = 1, vsync_display_hz = 120.0, vsync_display_stale = false;
    platform_wait_frontend_frame();                /* the menus: every second vblank for their 60 */
    CHECK_EQ_INT(vsync_wanted, 2);
    (void)platform_race_frame_due();
    CHECK_EQ_INT(vsync_wanted, 1);                 /* the race's 120: every one */
    vsync_applied = 1;                             /* on, and the dummy driver's present does not wait */
    int shown = 0;
    const uint64_t start = SDL_GetTicksNS();
    while (SDL_GetTicksNS() - start < SDL_NS_PER_SECOND / 2) {
        if (platform_race_frame_due() == 1) platform_present(px, palette), shown++;
        else platform_sleep_ms(1);
    }
    CHECK(shown >= 10 && shown <= 64);             /* 60 in half a second at 120; a busy machine shows fewer */
    vsync_wished = vsync_usable = -1, vsync_wanted = vsync_applied = 0, vsync_display_stale = true;
    platform_shutdown();
}

/* the line for each press and release of a watched key is a developer's detail: it would fill a player's log */
static void test_key_lines_are_detail(void)
{
    const int was = port_log_verbose();
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.key.scancode = SDL_SCANCODE_UP;
    for (int verbose = 0; verbose <= 1; verbose++) {
        port_log_set_verbose(verbose);
        port_log_watch("platform: key Up down");
        event.type = SDL_EVENT_KEY_DOWN;
        input_script_watch_key_event(&event);
        CHECK_EQ_INT(port_log_watch_hit(), verbose);
        event.type = SDL_EVENT_KEY_UP;
        input_script_watch_key_event(&event);
    }
    port_log_watch("");
    port_log_set_verbose(was);
}

/* a movie's pictures are scaled to the window smoothly (linear), the menus' and the race's stay nearest; a movie that ends gives the texture back */
static void test_movie_is_scaled_linear(void)
{
    PlatformConfig config = { 64, 48, "test", 0, 0, PLATFORM_REFRESH_AUTO };
    CHECK(platform_init(&config));
    SDL_ScaleMode mode = SDL_SCALEMODE_INVALID;
    CHECK(SDL_GetTextureScaleMode(sdl3_texture, &mode) && mode == SDL_SCALEMODE_NEAREST);
    platform_movie_pacing(1);
    CHECK(SDL_GetTextureScaleMode(sdl3_texture, &mode) && mode == SDL_SCALEMODE_LINEAR);
    platform_movie_pacing(0);
    CHECK(SDL_GetTextureScaleMode(sdl3_texture, &mode) && mode == SDL_SCALEMODE_NEAREST);
    platform_shutdown();
}

static int uneven_work, uneven_rest;
static void count_uneven(const char *line)
{
    const char *at = strstr(line, "uneven frame: gap ");
    double gap, work, convert, block, rest;
    if (at == NULL || sscanf(at, "uneven frame: gap %lf ms (work %lf, convert %lf, present %lf, rest %lf)", &gap, &work, &convert, &block, &rest) != 5) return;
    uneven_work += work >= 80.0;
    uneven_rest += rest >= 80.0;
}

/* TNFS_FRAME_STATS=1: a race frame held up is logged on its own, and the line tells the game's work from a stall outside it */
static void test_uneven_frames_are_logged(void)
{
    PlatformConfig config = { 320, 200, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    uint8_t *px = calloc(320 * 200, 1);
    PlatformColor palette[256] = { { 0 } };
    port_log_tap(count_uneven);
    for (int frame = 0; frame < 8; frame++) {
        (void)platform_race_frame_due();
        if (frame == 5) SDL_Delay(100);   /* held up before its work began */
        platform_frame_begin();
        platform_frame_pose(frame * 500, 500);
        if (frame == 3) SDL_Delay(100);   /* its own work took long */
        platform_present(px, palette);
    }
    port_log_tap(NULL);
    CHECK_EQ_INT(uneven_work, 1);
    CHECK_EQ_INT(uneven_rest, 1);
    free(px);
    platform_shutdown();
}

static int notes;
static void count_note(const char *line) { notes += strstr(line, "pose note") != NULL; }

/* TNFS_FRAME_STATS=1: the race's lines about a pose it did not blend (issue 417) are capped as the uneven frames' are */
static void test_frame_notes_are_capped(void)
{
    PlatformConfig config = { 320, 200, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    port_log_tap(count_note);
    for (int i = 0; i < 100; i++) platform_frame_note("pose note");
    port_log_tap(NULL);
    CHECK(notes > 0 && notes <= 40);
    platform_shutdown();
}

int main(void)
{
    SDL_setenv_unsafe("TNFS_FRAME_STATS", "1", 1);   /* read once, at the first frame */
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    unsetenv("TNFS_CAPTURE_DIR");
    /* render scale 1 and 2 of the 21:9 and 4:3 frames, odd sizes too; bands 0 and 4 */
    const int sizes[][2] = { { 640, 480 }, { 1120, 480 }, { 2240, 960 }, { 203, 97 } };
    for (int k = 0; k < 4; k++)
        for (int threads = 0; threads <= 4; threads += 4) present_case(sizes[k][0], sizes[k][1], threads, (unsigned)k);
    for (int k = 0; k < 4; k++)
        for (int threads = 0; threads <= 4; threads += 4) split_case(sizes[k][0], sizes[k][1], threads, (unsigned)k);
    overlay_case(640, 480, 0);
    overlay_case(1280, 960, 4);
    test_frontend_pace();
    test_vsync_that_does_not_wait();
    test_auto_rate();
    test_race_frames();
    test_key_lines_are_detail();
    test_movie_is_scaled_linear();
    test_uneven_frames_are_logged();
    test_frame_notes_are_capped();
    return TEST_REPORT();
}
