/* A passive pause menu of a link race (another machine paused it) ends when a player is stood in while it is open: the
 * quitter's pause menu is gone, and nobody is left to send the stage that closes this one (race_menu.c port_release) */
#include "tests/test.h"

#include "game/race/race_menu.h"

#include <string.h>

static uint8_t *art;   /* what load gives for every bank */
static int loads, blits;

static RaceMenuWorld *W;
static int calls;
/* the menu's loop calls this each pass: a player is stood in on the fifth, and the menu is dropped on the 100000th if nothing ended it */
static void call(void *c, uint32_t a)
{
    (void)c, (void)a;
    if (++calls == 5) W->port_release = 1;
    if (calls == 100000) W->dropped = 1;
}
static void sounds(void *c, RaceMenuSounds w) { (void)c, (void)w; }
static int16_t zero16(void *c) { (void)c; return 0; }
static void fill(void *c, uint32_t a, uint8_t *p) { (void)c, (void)a, (void)p; }
static void fade(void *c, int32_t a, int32_t b) { (void)c, (void)a, (void)b; }
static void set_palette(void *c, uint32_t a, const uint8_t *p) { (void)c, (void)a, (void)p; }
static void mode(void *c, int32_t a, int32_t b, int32_t d) { (void)c, (void)a, (void)b, (void)d; }
static void clip(void *c, int32_t a, int32_t b, int32_t d, int32_t e) { (void)c, (void)a, (void)b, (void)d, (void)e; }
static void surface_free(void *c, uint32_t s) { (void)c, (void)s; }
static uint32_t surface_new(void *c, int32_t w, int32_t h) { (void)c, (void)w, (void)h; return 1; }
static void surface(void *c, uint32_t s) { (void)c, (void)s; }
static void pointer_to(void *c, int16_t x, int16_t y) { (void)c, (void)x, (void)y; }
static void music(void *c, const char *n) { (void)c, (void)n; }
static uint8_t *load(void *c, const char *n) { (void)c, (void)n, loads++; return art; }
static uint32_t load_inventory(void *c, const char *n) { (void)c, (void)n; return 0; }
static void unload(void *c, uint8_t *b) { (void)c, (void)b; }
static void palette(void *c, uint8_t *to, const uint8_t *from, int16_t n) { (void)c, (void)n, memcpy(to, from, 16); }
static void number(void *c, uint32_t a, int32_t v) { (void)c, (void)a, (void)v; }
static int32_t inside(void *c, int16_t a, int16_t b, int16_t d, int16_t e) { (void)c, (void)a, (void)b, (void)d, (void)e; return 0; }
static void blit_own(void *c, const uint8_t *s) { (void)c, blits += s != NULL; }
static void blit_at(void *c, const uint8_t *s, int32_t x, int32_t y) { (void)c, (void)x, (void)y, blits += s != NULL; }
static int32_t ticks(void *c) { (void)c; return 0; }
static uint16_t key(void *c) { (void)c; return 0; }
static int16_t ask(void *c, const char *q) { (void)c, (void)q; return 0; }
static void notice(void *c, const char *t, int32_t n) { (void)c, (void)t, (void)n; }
static void net_send(void *c, int32_t to) { (void)c, (void)to; }
static int32_t net_wait(void *c, int32_t w) { (void)c, (void)w; return 1; }
static void take(void *c, int32_t k) { (void)c, (void)k; }
static void view_screen(void *c, int32_t a, int32_t b) { (void)c, (void)a, (void)b; }

static const RaceMenuOps OPS = { NULL, call, sounds, zero16, fill, fade, set_palette, mode, clip, surface_free, surface_new, surface,
                                 surface, pointer_to, music, load, load_inventory, unload, palette, number, inside, zero16,
                                 blit_own, blit_at, zero16, ticks, key, ask, notice, net_send, net_wait, take, view_screen };

int main(void)
{
    static RaceMenuWorld w;
    static uint8_t bank[64];
    art = bank;
    memset(&w, 0, sizeof w);
    memcpy(w.saved, w.settings, RACE_MENU_SETTINGS);
    w.playback = 1, w.net_game = 1;
    W = &w;
    race_menu(&w, &OPS);
    CHECK(calls < 100000);   /* released, not left for the drop */
    CHECK_EQ_INT(w.dropped, 0);
    return TEST_REPORT();
}
