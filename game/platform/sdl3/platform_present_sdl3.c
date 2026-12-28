/* The SDL3 platform's present: the palettes to the texture, the capture and the pacing (platform_sdl3.c split by responsibility; the shared names are in platform_sdl3_private.h). */
#include "platform/platform.h"

#include "formats/modpath.h"
#include "formats/validate.h"
#include "game/sys/key_latch.h"
#include "game/sys/data_path.h"
#include "game/sys/file_url.h"
#include "game/sys/port_log.h"
#include "tnfs_version.h"
#include "platform/sdl3/input_script.h"
#include "platform/sdl3/input_shared.h"
#include "platform/sdl3/pad_keys.h"
#include "game/platform/frame_stats.h"
#include "game/platform/vsync_plan.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <unistd.h>   /* fsync */
#include <limits.h>   /* realpath: symbolic links out of the mods directory are refused */
#define TNFS_HAVE_REALPATH 1
#endif
#include "platform/sdl3/platform_sdl3_private.h"

static uint64_t next_frontend_ns;

bool sdl3_write_frame(const char *path)
{
    if (sdl3_rgb_buffer == NULL) return false;
    FILE *f = fopen(path, "wb");
    if (f == NULL) return false;
    bool ok = fprintf(f, "P6\n%d %d\n255\n", sdl3_fb_width, sdl3_fb_height) > 0;
    for (int i = 0; ok && i < sdl3_fb_width * sdl3_fb_height; i++) {
        const uint8_t px[3] = { (uint8_t)(sdl3_rgb_buffer[i] >> 16), (uint8_t)(sdl3_rgb_buffer[i] >> 8), (uint8_t)sdl3_rgb_buffer[i] };
        ok = fwrite(px, 1, 3, f) == 3;
    }
    return fclose(f) == 0 && ok;
}

/* port (test harness): the first frame written after a mark is logged, once it is on disk ("capture: frame_N.ppm"). A screen's mark is often logged in the draw
 * whose frame follows at once: tools/menu_walk.sh, which reads the log once a second, had that frame already when it saw the mark and took it for one from before. */
static void capture_frame(void)
{
    static unsigned marks_seen;
    if (sdl3_capture_dir == NULL || sdl3_presented_frames++ % (unsigned)sdl3_capture_every != 0 || sdl3_presented_frames <= sdl3_capture_from) return;
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s/frame_%05u.ppm", sdl3_capture_dir, sdl3_presented_frames - 1);
    const unsigned marks = port_log_marks();
    if (sdl3_write_frame(path) && marks != marks_seen) {
        marks_seen = marks;
        port_log("capture: frame_%05u.ppm\n", sdl3_presented_frames - 1);
    }
}

/* One step of the pacing: the time of the next boundary (`next`, 0 at the first), after one `period`; resynced when more than a period behind. *wait_ns is how long to sleep from `now`. */
static uint64_t pace_step(uint64_t next, uint64_t now, uint64_t period, uint64_t *wait_ns)
{
    if (next == 0 || now > next + period) next = now;  /* resync after stalls */
    next += period;
    *wait_ns = next > now ? next - now : 0;
    return next;
}

/* port: the renderer's vsync as the pace. Where it can run (Windows by default; TNFS_VSYNC=1 asks for it elsewhere, 0 never) the present blocks until the display's next
 * vblank, so the software sleep that followed it would only beat against the display's clock (a frame now and then shown twice, the next one dropped). The swap interval
 * is the one that makes the display's refresh show the game's rate (vsync_plan_interval); when none does (144 Hz at 60), when the renderer refuses, or on the software
 * renderer / dummy driver (no vblank to wait for) the sleep paces as before. The software clock runs on beside the vsync all the same and holds the loop when it gets
 * ahead of it (vsync_cap_wait): a present may return at once with the vsync on. */
static int vsync_applied;            /* the interval the renderer has now (0: off) */
static int vsync_wanted;             /* the interval the wait that ran last asks for */
static unsigned vsync_refused_mask;   /* bit n: the renderer refused interval n (an interval that is refused is not asked again; the others still are) */
static bool vsync_display_stale = true, presented_since_wait;
static bool race_pacing, race_held;   /* the last wait asked for was a race frame's; and the platform's clock held one back */
static uint64_t race_next_ns;
static double vsync_display_hz;

/* TNFS_FRAME_STATS=1: every FRAME_STATS_EVERY presents one log line of how evenly they came (frame_stats.h); the yardstick is the period of the wait that ran last,
 * and a change of it (the race's rate, the front end's 60) starts the count again */
static FrameStats frame_stats;
static uint64_t frame_stats_last_ns, frame_stats_period_ns;

static void frame_stats_note(uint64_t period_ns)
{
    static int on = -1;
    if (on < 0) {
        const char *env = SDL_getenv("TNFS_FRAME_STATS");
        on = env != NULL && env[0] == '1';
    }
    if (!on) return;
    frame_stats_period_ns = period_ns;
}

/* the race's frame, for the detail line: when its own work began (platform_frame_begin) and where its pose was (platform_frame_pose), against the frame before */
static uint64_t frame_begin_ns;
static int32_t pose_last_milli = -1;
/* this frame's pose move (-1 none); whether the present before was a race frame's (else the gap is a menu's or a pause's); uneven frames seen in the window */
static int32_t frame_moved_milli = -1, frame_even_milli;
static bool last_present_was_race;
static uint32_t uneven_count, note_count;
/* a frame whose own work took SLOW_FRAME_MS or more is logged with its place in the race (the stutter of issue 417 is place-bound) */
static int32_t place_node = -1, place_lap, place_view, place_tick;

void platform_frame_place(int32_t node, int32_t lap, int32_t view, int32_t tick)
{
    if (frame_stats_period_ns == 0) return;
    place_node = node, place_lap = lap, place_view = view, place_tick = tick;
}

void platform_frame_begin(void)
{
    if (frame_stats_period_ns != 0) frame_begin_ns = SDL_GetTicksNS();
}

void platform_frame_pose(int32_t pose_milli, int32_t even_milli)
{
    if (frame_stats_period_ns == 0) return;
    const int32_t moved = pose_milli - pose_last_milli;
    if (pose_last_milli >= 0 && moved >= 0 && moved <= 3000) {   /* a jump of the whole race (a restart, a seek) is no frame's */
        frame_stats_pose(&frame_stats, moved, even_milli);
        frame_moved_milli = moved, frame_even_milli = even_milli;
    }
    pose_last_milli = pose_milli;
}

void platform_frame_note(const char *line)
{
    if (frame_stats_period_ns != 0 && note_count++ < FRAME_UNEVEN_MAX) port_log("platform: %s\n", line);
}

static void frame_stats_present(uint64_t entry_ns, uint64_t swap_ns)
{
    if (frame_stats_period_ns == 0) return;
    const uint64_t now = SDL_GetTicksNS();
    if (frame_stats.period_ns == frame_stats_period_ns && frame_begin_ns != 0 && frame_begin_ns <= entry_ns)
        frame_stats_work(&frame_stats, entry_ns - frame_begin_ns, swap_ns - entry_ns, now - swap_ns);
    char slow[120], built[220];
    FrameTables tables;
    frame_stats_tables_take(&tables);   /* every frame: a slow one names its own builds only */
    if (frame_begin_ns != 0 && frame_begin_ns <= entry_ns
        && frame_stats_format_slow_at(frame_stats_slow_limit_ms(), entry_ns - frame_begin_ns, place_node, place_lap, place_view, place_tick, slow, sizeof slow) > 0) {
        if (frame_stats_format_tables(&tables, built, sizeof built) > 0) port_log("platform: %s; %s\n", slow, built);
        else port_log("platform: %s\n", slow);
    }
    const bool race_frame = frame_begin_ns != 0 && frame_begin_ns <= entry_ns;
    if (race_frame && last_present_was_race && frame_stats.period_ns == frame_stats_period_ns && frame_stats_last_ns != 0) {
        const FrameUneven u = { .period_ns = frame_stats_period_ns, .interval_ns = now - frame_stats_last_ns, .work_ns = entry_ns - frame_begin_ns,
                                .convert_ns = swap_ns - entry_ns, .block_ns = now - swap_ns, .moved_milli = frame_moved_milli, .even_milli = frame_even_milli,
                                .node = place_node, .lap = place_lap, .view = place_view, .tick = place_tick };
        char uneven[240];
        if (frame_stats_format_uneven(&u, uneven, sizeof uneven) > 0 && uneven_count++ < FRAME_UNEVEN_MAX) port_log("platform: %s\n", uneven);
    }
    last_present_was_race = race_frame;
    frame_begin_ns = 0;
    frame_moved_milli = -1;
    if (frame_stats.period_ns != frame_stats_period_ns) frame_stats_reset(&frame_stats, frame_stats_period_ns), uneven_count = note_count = 0;
    else if (frame_stats_last_ns != 0) frame_stats_add(&frame_stats, now - frame_stats_last_ns);
    frame_stats_last_ns = now;
    if (frame_stats.count >= FRAME_STATS_EVERY) {
        char line[420];
        frame_stats_format(&frame_stats, vsync_applied, line, sizeof line);
        port_log("platform: %s\n", line);
        frame_stats_format_detail(&frame_stats, line, sizeof line);
        port_log("platform: detail: %s\n", line);
        if (uneven_count > FRAME_UNEVEN_MAX) port_log("platform: %u more uneven frames were not written\n", uneven_count - FRAME_UNEVEN_MAX);
        uneven_count = note_count = 0;
        frame_stats_reset(&frame_stats, frame_stats_period_ns);
    }
}

static int vsync_wished = -1, vsync_usable = -1;   /* the switch (read once); the driver and the renderer (once there is a renderer) */

static bool vsync_allowed(void)
{
    if (vsync_wished < 0) {
        const char *env = SDL_getenv("TNFS_VSYNC");
#ifdef _WIN32
        vsync_wished = env == NULL || env[0] != '0' ? 1 : 0;
#else
        vsync_wished = env == NULL ? 2 : env[0] == '1';   /* 2: only with the display's own rate (auto), which is drawn with the vsync everywhere */
#endif
    }
    if (vsync_wished == 0 || (vsync_wished == 2 && !sdl3_refresh_is_auto()) || sdl3_renderer == NULL) return false;
    if (vsync_usable < 0) {
        const char *driver = SDL_GetCurrentVideoDriver(), *renderer = SDL_GetRendererName(sdl3_renderer);
        vsync_usable = driver != NULL && SDL_strcmp(driver, "dummy") != 0 && renderer != NULL && SDL_strcmp(renderer, "software") != 0;
    }
    return vsync_usable > 0;
}

/* the display's refresh changed (the window moved to another screen, full screen on or off): read it again at the next present */
void sdl3_vsync_display_changed(void) { vsync_display_stale = true; }

void sdl3_vsync_reset(void)
{
    vsync_applied = vsync_wanted = 0, vsync_refused_mask = 0, vsync_usable = -1, vsync_display_stale = true;
    race_pacing = race_held = false, race_next_ns = 0;
}

double sdl3_display_hz(void)
{
    if (vsync_display_stale && sdl3_window != NULL) {
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(sdl3_window));
        vsync_display_hz = mode != NULL ? (double)mode->refresh_rate : 0.0;
        vsync_display_stale = false;
    }
    return vsync_display_hz;
}

static void vsync_ask(int target_hz)
{
    if (!vsync_allowed()) {
        vsync_wanted = 0;
        return;
    }
    vsync_wanted = vsync_plan_interval(sdl3_display_hz(), target_hz);
    if (vsync_wanted > 0 && (vsync_refused_mask >> vsync_wanted & 1u) != 0) vsync_wanted = 0;
}

static void vsync_apply(void)
{
    if (vsync_wanted == vsync_applied) return;
    if (!SDL_SetRenderVSync(sdl3_renderer, vsync_wanted > 0 ? vsync_wanted : SDL_RENDERER_VSYNC_DISABLED) && vsync_wanted > 0) {
        port_log("platform: vsync %d refused (%s): the software pace stays\n", vsync_wanted, SDL_GetError());
        vsync_refused_mask |= 1u << vsync_wanted, vsync_wanted = 0;
    } else {
        port_log("platform: vsync %s (display %.2f Hz)\n", vsync_wanted > 0 ? "on, every vblank counted" : "off", vsync_display_hz);
    }
    vsync_applied = vsync_wanted;
}

/* The pace after a present with the vsync on: the software clock steps as without it, and the loop sleeps only for what it is ahead of that clock by more than half a
 * period. A present that waits for the vblank never is; one that returns at once (vsync forced off in the driver's panel, a window minimised or hidden) is held to the
 * game's rate by it. A second of held frames is logged, once: the vsync is not what paces then. */
static void vsync_note_held(bool held)
{
    enum { HELD_TO_LOG = 60 };
    static int held_in_a_row;
    static bool said;
    held_in_a_row = held ? held_in_a_row + 1 : 0;
    if (held_in_a_row >= HELD_TO_LOG && !said) said = true, port_log("platform: the vsync does not wait for the display: the timer holds the pace\n");
}

static bool vsync_paced(uint64_t *next_ns, uint64_t period_ns)
{
    if (vsync_applied <= 0 || !presented_since_wait) return false;
    presented_since_wait = false;
    uint64_t wait_ns;
    *next_ns = pace_step(*next_ns, SDL_GetTicksNS(), vsync_clock_period(period_ns), &wait_ns);
    const uint64_t held_ns = vsync_cap_wait(wait_ns, period_ns);
    vsync_note_held(held_ns > 0);
    if (held_ns >= SDL_NS_PER_MS) platform_sleep_ms((uint32_t)(held_ns / SDL_NS_PER_MS));
    return true;
}

int platform_race_frame_due(void)
{
    vsync_ask(platform_refresh_hz());
    frame_stats_note(platform_refresh_period_ns());
    race_pacing = true;
    if (vsync_applied <= 0) return -1;
    const int due = vsync_frame_due(race_next_ns, SDL_GetTicksNS(), platform_refresh_period_ns());
    if (!due) race_held = true;
    return due;
}

/* after a race frame's present: the platform's clock steps, and whether it had to hold the frame back is counted */
static void race_presented(void)
{
    if (!race_pacing) return;
    race_next_ns = vsync_frame_clock(race_next_ns, SDL_GetTicksNS(), platform_refresh_period_ns());
    vsync_note_held(race_held);
    race_held = false;
}

void platform_wait_vblank(void)
{
    uint64_t wait_ns;
    race_pacing = false;
    vsync_ask(platform_refresh_hz());
    frame_stats_note(platform_refresh_period_ns());
    if (vsync_paced(&sdl3_next_vblank_ns, platform_refresh_period_ns())) return;
    sdl3_next_vblank_ns = pace_step(sdl3_next_vblank_ns, SDL_GetTicksNS(), platform_refresh_period_ns(), &wait_ns);
    if (wait_ns >= SDL_NS_PER_MS) platform_sleep_ms((uint32_t)(wait_ns / SDL_NS_PER_MS));
}

void platform_movie_pacing(int on)
{
    if (sdl3_texture != NULL) SDL_SetTextureScaleMode(sdl3_texture, on ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);   /* a movie is smoothed to the window (it is video, not pixel art); the menus and the races stay nearest */
    if (!on) return;
    const double hz = sdl3_display_hz();
    vsync_ask(hz >= 1.0 ? (int)(hz + 0.5) : PLATFORM_FRONTEND_HZ);   /* the display's own rate: interval 1 */
    race_pacing = false;
}

uint64_t platform_frontend_period_ns(void)
{
    return SDL_NS_PER_SECOND / PLATFORM_FRONTEND_HZ;
}

void platform_wait_frontend_frame(void)
{
    uint64_t wait_ns;
    race_pacing = false;
    vsync_ask(PLATFORM_FRONTEND_HZ);
    frame_stats_note(platform_frontend_period_ns());
    if (vsync_paced(&next_frontend_ns, platform_frontend_period_ns())) return;
    next_frontend_ns = pace_step(next_frontend_ns, SDL_GetTicksNS(), platform_frontend_period_ns(), &wait_ns);
    if (wait_ns >= SDL_NS_PER_MS) platform_sleep_ms((uint32_t)(wait_ns / SDL_NS_PER_MS));
}

typedef struct {
    const uint8_t *pixels;
    const uint32_t *lut;     /* 256 entries; with a mask 4 x 256, the mask's value picking the table */
    const uint8_t *mask;     /* NULL: one table */
    uint32_t *out;
    int width, height, count;
    size_t stride;   /* out's row, in pixels (the texture's pitch may be wider than width) */
} LutJob;

/* the masks a pixel can have: 0 plain, 1 world, 2 half, 3 lit, then one per colour slot (PLATFORM_LIT_SLOTS) */
enum { MASK_KINDS = PLATFORM_MASK_LIT_FIRST + PLATFORM_LIT_SLOTS };

static const PlatformOverlay *present_overlay;

void platform_set_present_overlay(const PlatformOverlay *overlay) { present_overlay = overlay; }

/* row `y`'s pixels under the overlay, written again blended. Made from the tables, never read from `row`: a locked texture's memory is write-only. */
/* row `y`'s pixels from column `x` as the tables make them */
static void table_span(const LutJob *j, int y, int x, int n, uint32_t *out)
{
    const uint8_t *in = j->pixels + (size_t)y * (size_t)j->width;
    const uint8_t *m = j->mask != NULL ? j->mask + (size_t)y * (size_t)j->width : NULL;
    for (int i = 0; i < n; i++) out[i] = j->lut[(m == NULL || m[x + i] >= MASK_KINDS ? 0 : m[x + i]) * 256 + in[x + i]];
}

/* an overlay that filters along whole rows: the row and the one above it */
static void overlay_whole_row(const LutJob *j, int y, uint32_t *row)
{
    if (j->width > PLATFORM_OVERLAY_ROW) return;
    uint32_t line[PLATFORM_OVERLAY_ROW], above[PLATFORM_OVERLAY_ROW];
    table_span(j, y, 0, j->width, line);
    table_span(j, y > 0 ? y - 1 : 0, 0, j->width, above);
    present_overlay->row(present_overlay->ctx, line, above, y, j->width);
    memcpy(row, line, (size_t)j->width * sizeof *line);
}

static void overlay_row(const LutJob *j, int y, uint32_t *row)
{
    const PlatformOverlay *o = present_overlay;
    if (y < o->y || y >= o->y + o->h) return;
    if (o->row != NULL) {
        overlay_whole_row(j, y, row);
        return;
    }
    const int from = o->x > 0 ? o->x : 0, to = o->x + o->w < j->width ? o->x + o->w : j->width;
    for (int x = from; x < to;) {
        uint32_t span[256];
        const int n = to - x < 256 ? to - x : 256;
        table_span(j, y, x, n, span);
        o->blend(o->ctx, span, x, y, n);
        memcpy(row + x, span, (size_t)n * sizeof *span);
        x += n;
    }
}

static void lut_band(void *ctx, int index)
{
    const LutJob *j = ctx;
    const int from = (int)((int64_t)j->height * index / j->count), to = (int)((int64_t)j->height * (index + 1) / j->count);
    for (int y = from; y < to; y++) {
        const uint8_t *in = j->pixels + (size_t)y * (size_t)j->width;
        uint32_t *row = j->out + (size_t)y * j->stride;
        if (j->mask == NULL) {
            for (int x = 0; x < j->width; x++) row[x] = j->lut[in[x]];
        } else {
            const uint8_t *m = j->mask + (size_t)y * (size_t)j->width;
            for (int x = 0; x < j->width; x++) row[x] = j->lut[(m[x] >= MASK_KINDS ? 0 : m[x]) * 256 + in[x]];
        }
        if (present_overlay != NULL) overlay_row(j, y, row);
    }
}

void platform_palette_to_xrgb_pitch(const uint8_t *pixels, const PlatformColor palette[256], void *out, int pitch, int width,
                                    int height, int threads)
{
    uint32_t lut[256];
    for (int i = 0; i < 256; i++) {
        lut[i] = ((uint32_t)palette[i].r << 16) | ((uint32_t)palette[i].g << 8) | palette[i].b;
    }
    enum { MIN_ROWS = 32 };   /* a band of fewer rows costs more to hand out than to convert */
    int count = threads > 1 ? threads * 2 : 1;
    if (count > height / MIN_ROWS) count = height / MIN_ROWS;
    if (count < 1) count = 1;
    const LutJob job = { pixels, lut, NULL, out, width, height, count, (size_t)pitch / sizeof(uint32_t) };
    platform_parallel_for(count, lut_band, (void *)&job, threads);
}

static const PlatformColor *lit_palette;

void platform_set_lit_palette(const PlatformColor lit[256]) { lit_palette = lit; }

static const PlatformColor (*lit_colours)[256];
static int lit_colour_count;

void platform_set_lit_colours(const PlatformColor (*lit)[256], int count)
{
    lit_colours = lit;
    lit_colour_count = lit != NULL && count > 0 ? (count > PLATFORM_LIT_SLOTS ? PLATFORM_LIT_SLOTS : count) : 0;
}

void platform_palette_to_xrgb_split_pitch(const uint8_t *pixels, const PlatformColor palette[256], const PlatformColor world_palette[256],
                                          const PlatformColor half_palette[256], const uint8_t *mask, void *out, int pitch, int width,
                                          int height, int threads)
{
    uint32_t lut[MASK_KINDS * 256];
    const PlatformColor *by_mask[MASK_KINDS] = { palette, world_palette, half_palette, lit_palette != NULL ? lit_palette : palette };
    for (int m = PLATFORM_MASK_LIT_FIRST; m < MASK_KINDS; m++)
        by_mask[m] = m - PLATFORM_MASK_LIT_FIRST < lit_colour_count ? lit_colours[m - PLATFORM_MASK_LIT_FIRST] : by_mask[3];
    for (int m = 0; m < MASK_KINDS; m++)
        for (int i = 0; i < 256; i++)
            lut[m * 256 + i] = ((uint32_t)by_mask[m][i].r << 16) | ((uint32_t)by_mask[m][i].g << 8) | by_mask[m][i].b;
    enum { MIN_ROWS = 32 };
    int count = threads > 1 ? threads * 2 : 1;
    if (count > height / MIN_ROWS) count = height / MIN_ROWS;
    if (count < 1) count = 1;
    const LutJob job = { pixels, lut, mask, out, width, height, count, (size_t)pitch / sizeof(uint32_t) };
    platform_parallel_for(count, lut_band, (void *)&job, threads);
}

void platform_palette_to_xrgb(const uint8_t *pixels, const PlatformColor palette[256], uint32_t *out, int width, int height,
                              int threads)
{
    platform_palette_to_xrgb_pitch(pixels, palette, out, width * (int)sizeof *out, width, height, threads);
}

static int present_threads;

void platform_set_present_threads(int threads) { present_threads = threads; }

static int present_lock = 1;

void platform_set_present_lock(int on) { present_lock = on; }

/* the frame through one palette, or through three by the mask (the baked light's time of day); the texture's memory locked or the buffer */
static void present_frame(const uint8_t *pixels, const PlatformColor palette[256], const PlatformColor world_palette[256],
                          const PlatformColor half_palette[256], const uint8_t *mask)
{
    input_script_note_present();
    const uint64_t entry_ns = frame_stats_period_ns != 0 ? SDL_GetTicksNS() : 0;
    void *locked = NULL;
    int pitch = 0;
    /* the frame goes straight into the texture's memory, no second copy; a capture needs rgb_buffer, the web build keeps
     * the upload, and a failed lock falls back to it; a script's SHOT needs it too (the frame on screen, kept) */
#ifndef __EMSCRIPTEN__
    if (sdl3_capture_dir == NULL && !input_script_shots() && present_lock && SDL_LockTexture(sdl3_texture, NULL, &locked, &pitch)) {
        if (mask != NULL)
            platform_palette_to_xrgb_split_pitch(pixels, palette, world_palette, half_palette, mask, locked, pitch, sdl3_fb_width, sdl3_fb_height,
                                                 present_threads);
        else platform_palette_to_xrgb_pitch(pixels, palette, locked, pitch, sdl3_fb_width, sdl3_fb_height, present_threads);
        SDL_UnlockTexture(sdl3_texture);
    } else
#endif
    {
        if (mask != NULL)
            platform_palette_to_xrgb_split_pitch(pixels, palette, world_palette, half_palette, mask, sdl3_rgb_buffer,
                                                 sdl3_fb_width * (int)sizeof *sdl3_rgb_buffer, sdl3_fb_width, sdl3_fb_height, present_threads);
        else platform_palette_to_xrgb(pixels, palette, sdl3_rgb_buffer, sdl3_fb_width, sdl3_fb_height, present_threads);
        capture_frame();
        SDL_UpdateTexture(sdl3_texture, NULL, sdl3_rgb_buffer, sdl3_fb_width * (int)sizeof *sdl3_rgb_buffer);
    }
    SDL_SetRenderDrawColor(sdl3_renderer, 0, 0, 0, 255);   /* the bars beside the frame: opaque black. SDL's own is black with alpha 0, and a Wayland compositor showed the desktop through (GNOME Shell) */
    SDL_RenderClear(sdl3_renderer);
    SDL_RenderTexture(sdl3_renderer, sdl3_texture, NULL, NULL);
    vsync_apply();
    const uint64_t swap_ns = entry_ns != 0 ? SDL_GetTicksNS() : 0;
    SDL_RenderPresent(sdl3_renderer);
    presented_since_wait = true;
    race_presented();
    frame_stats_present(entry_ns, swap_ns);
}

void platform_present(const uint8_t *pixels, const PlatformColor palette[256])
{
    present_frame(pixels, palette, NULL, NULL, NULL);
}

void platform_present_split(const uint8_t *pixels, const PlatformColor palette[256], const PlatformColor world_palette[256],
                            const PlatformColor half_palette[256], const uint8_t *mask)
{
    present_frame(pixels, palette, world_palette, half_palette, mask);
}
