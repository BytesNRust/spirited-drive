/* dep59 step 5 (T7d): an added track's page, its state and keys (track_page.h): the rows that apply, the values the keys change, the
 * bottom row (DONE, Road/track's arrows, Best times) and what a click hits. */
#include "game/frontend/track_page.h"
#include "game/frontend/track_page_layout.h"
#include "game/frontend/track_page_row.h"
#include "formats/track_piece.h"
#include "game/race/weather.h"
#include "game/sys/port_settings.h"
#include "test.h"

#include <string.h>

enum { UP = TRACK_PAGE_KEY_UP, DOWN = TRACK_PAGE_KEY_DOWN, LEFT = TRACK_PAGE_KEY_LEFT, RIGHT = TRACK_PAGE_KEY_RIGHT, ENTER = TRACK_PAGE_KEY_ENTER,
       ESC = TRACK_PAGE_KEY_ESCAPE };

static TrackPage page(int times, int rally, int light, int weather_row)
{
    const TrackPageOffer offer = { times, rally, light, weather_row, 0, { 0 }, 0, 0, 0, 0 };
    TrackPage p;
    track_page_open(&p, &offer, &(TrackPageValues){ 0, 0, LIGHT_TIME_DAY, WEATHER_CLEAR, 0, 0, 0 });
    return p;
}

static void test_the_rows_that_apply(void)
{
    TrackPage p = page(TRACK_TIME_DAY, 0, 1, 1);   /* one time of day: no row; no _R01 art: no Rally */
    CHECK(track_page_shown(&p, TP_MIRROR) && !track_page_shown(&p, TP_RALLY) && !track_page_shown(&p, TP_TIME) && track_page_shown(&p, TP_WEATHER));
    CHECK(track_page_shown(&p, TP_DONE) && track_page_shown(&p, TP_PREVIOUS) && track_page_shown(&p, TP_NEXT) && track_page_shown(&p, TP_BEST));
    p = page(TRACK_TIME_DAY | TRACK_TIME_NIGHT, 1, 1, 1);
    CHECK(track_page_shown(&p, TP_RALLY) && track_page_shown(&p, TP_TIME));
    p = page(TRACK_TIME_DAY | TRACK_TIME_NIGHT, 1, 0, 1);   /* no light effects: no time of day */
    CHECK(!track_page_shown(&p, TP_TIME));
    p = page(TRACK_TIME_DAY, 1, 1, 0);   /* no weather row */
    CHECK(!track_page_shown(&p, TP_WEATHER));
    CHECK_EQ_INT(p.item, TP_MIRROR);   /* it opens on the first row */
}

static void test_the_values_the_keys_change(void)
{
    TrackPage p = page(TRACK_TIME_DAWN | TRACK_TIME_DAY | TRACK_TIME_NIGHT, 1, 1, 1);
    CHECK_EQ_INT(track_page_input(&p, RIGHT), TRACK_PAGE_STAY);   /* Mirror on */
    CHECK_EQ_INT(p.v.mirror, 1);
    track_page_input(&p, LEFT);
    CHECK_EQ_INT(p.v.mirror, 0);
    track_page_input(&p, ENTER);   /* Enter turns it the same way */
    CHECK_EQ_INT(p.v.mirror, 1);
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_RALLY);
    track_page_input(&p, ENTER);
    CHECK_EQ_INT(p.v.rally, 1);
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_TIME);
    track_page_input(&p, RIGHT);   /* day -> the next of the track's times in the toggle's order: day, dawn, dusk, night */
    CHECK_EQ_INT(p.v.light_time, LIGHT_TIME_DAWN);
    track_page_input(&p, RIGHT);   /* dusk is not one of its times */
    CHECK_EQ_INT(p.v.light_time, LIGHT_TIME_NIGHT);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.v.light_time, LIGHT_TIME_DAY);   /* round */
    track_page_input(&p, LEFT);
    CHECK_EQ_INT(p.v.light_time, LIGHT_TIME_NIGHT);
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_WEATHER);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.v.weather, WEATHER_FOG);
    track_page_input(&p, LEFT);
    track_page_input(&p, LEFT);
    CHECK_EQ_INT(p.v.weather, WEATHER_STORM);   /* clear, to the left: round to the storm */
}

static void test_a_time_the_track_does_not_take_is_stepped_to_one_it_does(void)
{
    TrackPage p = page(TRACK_TIME_DAY | TRACK_TIME_DUSK, 0, 1, 1);
    p.v.light_time = LIGHT_TIME_NIGHT;   /* a pick kept from another track */
    p.item = TP_TIME;
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.v.light_time, LIGHT_TIME_DAY);
    p.v.light_time = LIGHT_TIME_NIGHT;
    track_page_input(&p, LEFT);
    CHECK_EQ_INT(p.v.light_time, LIGHT_TIME_DUSK);
    CHECK_EQ_INT(track_page_time_shown(&p.offer, LIGHT_TIME_NIGHT), LIGHT_TIME_DAY);   /* what the page shows of a time it does not take */
    CHECK_EQ_INT(track_page_time_shown(&p.offer, LIGHT_TIME_DUSK), LIGHT_TIME_DUSK);
}

static void test_the_rows_and_the_bottom_row(void)
{
    TrackPage p = page(TRACK_TIME_DAY, 0, 1, 1);   /* Mirror, Weather */
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_WEATHER);   /* Rally and Time are passed over */
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_DONE);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.item, TP_PREVIOUS);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.item, TP_NEXT);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.item, TP_BEST);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.item, TP_DONE);   /* round */
    track_page_input(&p, LEFT);
    CHECK_EQ_INT(p.item, TP_BEST);
    track_page_input(&p, UP);
    CHECK_EQ_INT(p.item, TP_WEATHER);   /* up from the bottom row: the last row */
    track_page_input(&p, UP);
    track_page_input(&p, UP);
    CHECK_EQ_INT(p.item, TP_DONE);   /* up from the first row: round to DONE */
    CHECK_EQ_INT(track_page_input(&p, ENTER), TRACK_PAGE_LEAVE);
    CHECK_EQ_INT(track_page_input(&p, ESC), TRACK_PAGE_CANCEL);   /* Escape drops what was changed, as the track screen's does */
    p.item = TP_PREVIOUS;
    CHECK_EQ_INT(track_page_input(&p, ENTER), TRACK_PAGE_GO_PREVIOUS);
    p.item = TP_NEXT;
    CHECK_EQ_INT(track_page_input(&p, ENTER), TRACK_PAGE_GO_NEXT);
    p.item = TP_BEST;
    CHECK_EQ_INT(track_page_input(&p, ENTER), TRACK_PAGE_BEST);
    CHECK_EQ_INT(track_page_input(&p, 'x'), TRACK_PAGE_STAY);   /* any other key does nothing */
    CHECK_EQ_INT(p.item, TP_BEST);
}

/* no light effects: the weather row is there, and neither the keys nor a click reach it */
static void test_a_held_weather(void)
{
    const TrackPageOffer offer = { TRACK_TIME_DAY, 0, 0, 1, 0, { 0 }, 0, 0, 1, 0 };
    TrackPage p;
    track_page_open(&p, &offer, &(TrackPageValues){ 0, 0, LIGHT_TIME_DAY, WEATHER_CLEAR, 0, 0, 0 });
    CHECK_EQ_INT(track_page_shown(&p, TP_WEATHER), 1);
    CHECK_EQ_INT(p.item, TP_MIRROR);
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_DONE);
    track_page_input(&p, UP);
    CHECK_EQ_INT(p.item, TP_MIRROR);
    CHECK_EQ_INT(track_page_hit(&p, 100, 424), -1);
}

/* a track with no daytime is made for its own: the race's time is one of its times */
/* weathers= of a track: the row steps through them alone, and one leaves no row */
static void test_the_tracks_weathers(void)
{
    TrackPageOffer offer = { TRACK_TIME_DAY, 0, 1, 1, 1, { 0 }, 0, 0, 0, 0 };
    offer.weathers = TRACK_WEATHER_CLEAR | TRACK_WEATHER_RAIN;
    TrackPage p;
    track_page_open(&p, &offer, &(TrackPageValues){ 0, 0, LIGHT_TIME_DAY, WEATHER_CLEAR, 0, 0, 0 });
    CHECK_EQ_INT(p.item, TP_WEATHER);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.v.weather, WEATHER_RAIN);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.v.weather, WEATHER_CLEAR);
    /* clear saved, the row reads Rain: a step goes on from what it reads */
    offer.weathers = TRACK_WEATHER_RAIN | TRACK_WEATHER_STORM;
    track_page_open(&p, &offer, &(TrackPageValues){ 0, 0, LIGHT_TIME_DAY, WEATHER_CLEAR, 0, 0, 0 });
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.v.weather, WEATHER_STORM);
    offer.weathers = TRACK_WEATHER_RAIN;
    track_page_open(&p, &offer, &(TrackPageValues){ 0, 0, LIGHT_TIME_DAY, WEATHER_CLEAR, 0, 0, 0 });
    CHECK(!track_page_shown(&p, TP_WEATHER));
}

static void test_a_track_made_for_a_time(void)
{
    CHECK_EQ_INT(track_page_made_for(TRACK_TIME_DAY | TRACK_TIME_NIGHT, LIGHT_TIME_DAY), -1);
    CHECK_EQ_INT(track_page_made_for(TRACK_TIME_NIGHT, LIGHT_TIME_DAY), LIGHT_TIME_NIGHT);
    CHECK_EQ_INT(track_page_made_for(TRACK_TIME_DUSK | TRACK_TIME_NIGHT, LIGHT_TIME_NIGHT), LIGHT_TIME_NIGHT);
}

static void test_what_a_click_hits(void)
{
    const TrackPage p = page(TRACK_TIME_DAY | TRACK_TIME_NIGHT, 1, 1, 1);
    CHECK_EQ_INT(track_page_hit(&p, 30, 455), TP_DONE);
    CHECK_EQ_INT(track_page_hit(&p, 230, 455), TP_PREVIOUS);
    CHECK_EQ_INT(track_page_hit(&p, 390, 455), TP_NEXT);
    CHECK_EQ_INT(track_page_hit(&p, 560, 455), TP_BEST);
    CHECK_EQ_INT(track_page_hit(&p, 100, 304), TP_MIRROR);
    CHECK_EQ_INT(track_page_hit(&p, 100, 328), TP_RALLY);
    CHECK_EQ_INT(track_page_hit(&p, 100, 400), TP_TIME);
    CHECK_EQ_INT(track_page_hit(&p, 100, 424), TP_WEATHER);
    CHECK_EQ_INT(track_page_hit(&p, 450, 200), -1);   /* the panel */
    CHECK_EQ_INT(track_page_hit(&p, 100, 250), -1);   /* nothing there */
    const TrackPage q = page(TRACK_TIME_DAY, 0, 1, 1);   /* no Rally, no Time: the Mirror row sits where the last shown one stood (the rows stack up) */
    CHECK_EQ_INT(track_page_hit(&q, 100, 328), TP_MIRROR);
    CHECK_EQ_INT(track_page_hit(&q, 100, 400), -1);
    CHECK_EQ_INT(track_page_hit(&q, 100, 424), TP_WEATHER);
}

/* M9: an added circuit's page has the Laps row over the switches: its card's three counts, in Restomod any other with Left and Right */
static TrackPage circuit_page(int custom, int rally)
{
    const TrackPageOffer offer = { TRACK_TIME_DAY, rally, 1, 1, 0, { 2, 6, 12 }, custom, 0, 0, 0 };
    TrackPage p;
    track_page_open(&p, &offer, &(TrackPageValues){ .light_time = LIGHT_TIME_DAY, .weather = WEATHER_CLEAR, .laps_choice = 1 });
    return p;
}

static void test_the_laps_row(void)
{
    TrackPage p = page(TRACK_TIME_DAY, 1, 1, 1);
    CHECK(!track_page_shown(&p, TP_LAPS));   /* a stage */
    p = circuit_page(0, 1);
    CHECK_EQ_INT(p.item, TP_LAPS);   /* the first row */
    CHECK_EQ_INT(track_page_laps_shown(&p), 6);
    CHECK_EQ_INT(track_page_input(&p, ENTER), TRACK_PAGE_STAY);
    CHECK_EQ_INT(track_page_laps_shown(&p), 12);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(track_page_laps_shown(&p), 2);
    track_page_input(&p, LEFT);
    CHECK_EQ_INT(track_page_laps_shown(&p), 12);
    CHECK_EQ_INT(p.v.laps, 0);
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_MIRROR);
    track_page_input(&p, UP);
    CHECK_EQ_INT(p.item, TP_LAPS);
    CHECK_EQ_INT(track_page_row_y(&p, TP_LAPS), 268);
    CHECK_EQ_INT(track_page_hit(&p, 100, 270), TP_LAPS);
    p = circuit_page(0, 0);
    CHECK_EQ_INT(track_page_row_y(&p, TP_LAPS), 292);   /* no Rally row: it comes down */
    p = circuit_page(1, 0);
    track_page_input(&p, RIGHT);   /* Restomod: a count of its own, from the menu's */
    CHECK_EQ_INT(p.v.laps, 1);
    CHECK_EQ_INT(track_page_laps_shown(&p), 1);
    track_page_input(&p, LEFT);
    CHECK_EQ_INT(p.v.laps, 0);
    CHECK_EQ_INT(track_page_laps_shown(&p), 6);
    track_page_input(&p, LEFT);
    CHECK_EQ_INT(p.v.laps, 99);
    track_page_input(&p, ENTER);   /* Enter: the card's next count, the own one dropped */
    CHECK_EQ_INT(p.v.laps, 0);
    CHECK_EQ_INT(track_page_laps_shown(&p), 12);
}

/* M9: a circuit's page has the Reverse row between Mirror and Rally when the way round is offered */
static void test_the_reverse_row(void)
{
    TrackPage p = circuit_page(0, 1);
    CHECK(!track_page_shown(&p, TP_REVERSE));
    const TrackPageOffer offer = { TRACK_TIME_DAY, 1, 1, 1, 0, { 2, 6, 12 }, 0, 1, 0, 0 };
    track_page_open(&p, &offer, &(TrackPageValues){ .light_time = LIGHT_TIME_DAY, .weather = WEATHER_CLEAR });
    CHECK(track_page_shown(&p, TP_REVERSE));
    track_page_input(&p, DOWN);
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_REVERSE);
    track_page_input(&p, RIGHT);
    CHECK_EQ_INT(p.v.reverse, 1);
    track_page_input(&p, ENTER);
    CHECK_EQ_INT(p.v.reverse, 0);
    track_page_input(&p, DOWN);
    CHECK_EQ_INT(p.item, TP_RALLY);
    CHECK_EQ_INT(track_page_row_y(&p, TP_RALLY), 316);
    CHECK_EQ_INT(track_page_row_y(&p, TP_REVERSE), 292);
    CHECK_EQ_INT(track_page_row_y(&p, TP_MIRROR), 268);
    CHECK_EQ_INT(track_page_row_y(&p, TP_LAPS), 244);
    CHECK_EQ_INT(track_page_hit(&p, 100, 294), TP_REVERSE);
}

/* the bottom row cut from the CD's art: the letters' own pixels in five looks, a shape's masked texels left as they were, drawn over a shadow */
static void test_the_row(void)
{
    static TrackRow row;
    static uint8_t pal[768], screen[640 * 480];
    static const uint8_t CREAM[3] = { 236, 212, 188 }, YELLOW[3] = { 252, 204, 0 }, RED[3] = { 150, 0, 0 };
    memcpy(pal + 3, CREAM, 3), memcpy(pal + 6, RED, 3), memcpy(pal + 9, YELLOW, 3);
    track_row_clear(&row);
    static const uint8_t SHAPE[2 * 4] = { 1, 2, 3, 0xff, 2, 1, 1, 0xff };   /* 4 x 2 at (600, 440): the right column masked */
    track_row_put(&row, TR_BEST, SHAPE, 4, 2, 600, 440, pal);
    const uint8_t *f = row.face[TR_BEST];
    const int at = (440 - TR_Y) * TR_W + 600;
    CHECK(f[at] != 0 && f[at + 1] == 0 && f[at + 2] != 0 && f[at + 3] == 0);   /* cream, red never, yellow, masked */
    CHECK(f[at + TR_W] == 0 && f[at + TR_W + 1] != 0);
    CHECK_EQ_INT(row.colours, 2);
    track_row_put(&row, TR_BEST, SHAPE, 4, 2, 638, 440, pal);   /* past the screen's width: only what is on it */
    track_row_put(&row, TR_BEST, SHAPE, 4, 2, 100, TR_Y + TR_H, pal);   /* below the row: nothing */
    track_row_put(&row, TR_LOOKS, SHAPE, 4, 2, 100, 440, pal);   /* no such look */
    int faces = 0;
    for (int i = 0; i < TR_H * TR_W; i++) faces += f[i] != 0;
    CHECK_EQ_INT(faces, 6);   /* four at 600, and the two of the second shape that are on the screen (638 and 639) */
    uint8_t map[TR_COLOURS];
    for (int k = 0; k < TR_COLOURS; k++) map[k] = (uint8_t)(50 + k);
    track_row_draw(&row, TR_BEST, screen, 640, 480, map, 9);
    CHECK_EQ_INT(screen[440 * 640 + 600], 50 + f[at] - 1);
    CHECK_EQ_INT(screen[442 * 640 + 602], 9);   /* the shadow, 2 px down and right of the face at (600, 440) */
    CHECK_EQ_INT(screen[441 * 640 + 601], 50 + f[at + TR_W + 1] - 1);
    CHECK_EQ_INT(track_row_look(TP_DONE), TR_DONE);
    CHECK_EQ_INT(track_row_look(TP_PREVIOUS), TR_PREVIOUS);
    CHECK_EQ_INT(track_row_look(TP_NEXT), TR_NEXT);
    CHECK_EQ_INT(track_row_look(TP_BEST), TR_BEST);
    CHECK_EQ_INT(track_row_look(TP_WEATHER), TR_PLAIN);
}

static void test_the_description_scrolls(void)
{
    CHECK_EQ_INT(track_page_scroll_line(0, 5, 9), 0);   /* it all fits: never */
    CHECK_EQ_INT(track_page_scroll_line(100000, 9, 9), 0);
    const int f = TRACK_PAGE_SCROLL_FRAMES;
    CHECK_EQ_INT(track_page_scroll_line(0, 12, 9), 0);          /* a step's pause at the start */
    CHECK_EQ_INT(track_page_scroll_line(f - 1, 12, 9), 0);
    CHECK_EQ_INT(track_page_scroll_line(f, 12, 9), 0);          /* then up one line each step */
    CHECK_EQ_INT(track_page_scroll_line(2 * f, 12, 9), 1);
    CHECK_EQ_INT(track_page_scroll_line(4 * f, 12, 9), 3);      /* the last line shown */
    CHECK_EQ_INT(track_page_scroll_line(5 * f, 12, 9), 3);      /* held at the end */
    CHECK_EQ_INT(track_page_scroll_line(6 * f, 12, 9), 0);      /* and round to the first: period 3 moves + 3 steps */
    CHECK_EQ_INT(track_page_scroll_line(-5, 12, 9), 0);
    CHECK_EQ_INT(track_page_scroll_line(10, 12, 0), 0);
}

static void test_no_mirror_row_before_it_is_unlocked(void)
{
    const TrackPageOffer offer = { TRACK_TIME_DAY, 0, 1, 1, 1, { 0 }, 0, 0, 0, 0 };
    TrackPage p;
    track_page_open(&p, &offer, &(TrackPageValues){ 0, 0, LIGHT_TIME_DAY, WEATHER_CLEAR, 0, 0, 0 });
    CHECK(!track_page_shown(&p, TP_MIRROR));
    CHECK_EQ_INT(p.item, TP_WEATHER);   /* the first row that is shown */
}

static const uint8_t *px(const uint8_t *img, int x, int y) { return img + 3 * (y * TPL_W + x); }

/* the page in RGB: the band covered by its own texture mirrored, the box dark with its edge, the card pasted, the tint turning the background */
static void test_the_layout(void)
{
    static uint8_t bgnd[TPL_W * TPL_H * 3], out[TPL_W * TPL_H * 3], tinted[TPL_W * TPL_H * 3], card[TPL_CARD_W * TPL_CARD_H * 3];
    for (int y = 0; y < TPL_H; y++)
        for (int x = 0; x < TPL_W; x++) {
            uint8_t *p = bgnd + 3 * (y * TPL_W + x);
            p[0] = (uint8_t)(100 + x % 100), p[1] = (uint8_t)(80 + y % 100), p[2] = 60;
        }
    memset(card, 201, sizeof card);
    track_page_compose(bgnd, card, NULL, out);
    CHECK_MEM(px(out, 5, 100), px(bgnd, 5, 100), 3);               /* outside the band and the box: as it is */
    CHECK_MEM(px(out, 0, 0), px(bgnd, TPL_BAND_FROM_X + TPL_BAND_W - 1, 0), 3);   /* the band's patch: its texture mirrored */
    CHECK_MEM(px(out, TPL_BAND_W - 1, 10), px(bgnd, TPL_BAND_FROM_X, 10), 3);
    CHECK_MEM(px(out, TPL_CARD_X, TPL_CARD_Y), card, 3);           /* the card, pixel for pixel */
    CHECK_MEM(px(out, TPL_CARD_X + TPL_CARD_W - 1, TPL_CARD_Y + TPL_CARD_H - 1), card, 3);
    CHECK(px(out, TPL_BOX_X0 + 40, 300)[0] < px(bgnd, TPL_BOX_X0 + 40, 300)[0] / 2);   /* the box: dark over the background */
    CHECK(px(out, TPL_BOX_X0, 100)[0] == 0x7a && px(out, TPL_BOX_X0 + 1, 100)[2] == 0x4a);   /* its edge */
    CHECK(px(out, TPL_BOX_X1 + 3, TPL_BOX_Y1 + 3)[0] < px(bgnd, TPL_BOX_X1 + 3, TPL_BOX_Y1 + 3)[0]);   /* its shadow, down and right */
    CHECK_MEM(px(out, TPL_BOX_X1 + TPL_SHADOW + 2, 100), px(bgnd, TPL_BOX_X1 + TPL_SHADOW + 2, 100), 3);   /* and no further */
    static const uint8_t BLUE[3] = { 0x20, 0x40, 0xc0 };
    track_page_compose(bgnd, card, BLUE, tinted);
    CHECK(px(tinted, 5, 100)[2] > px(tinted, 5, 100)[0]);   /* a blue tint: the background's blue over its red */
    CHECK_MEM(px(tinted, TPL_CARD_X, TPL_CARD_Y), card, 3);   /* the card keeps its own colours */
}

/* the bank's own words: faces inside the rectangle only, a layer's rows capped, drawn over their shadow, the time of day's layers */
static void test_the_banks_words(void)
{
    static TrackWords w;
    static uint8_t pal[768], screen[640 * 480];
    static const uint8_t YELLOW[3] = { 252, 204, 0 }, RED[3] = { 150, 0, 0 };
    memcpy(pal + 3, YELLOW, 3), memcpy(pal + 6, RED, 3);
    track_words_clear(&w);
    static const uint8_t SHAPE[4] = { 1, 2, 1, 0xff };   /* 4 x 1: yellow, red, yellow, masked */
    track_words_put(&w, TW_TIME_LIT, SHAPE, 4, 1, 10, TW_Y + 3, pal, TW_Y + TW_H - 1);
    const uint8_t *f = w.face[TW_TIME_LIT];
    const int at = 3 * TW_W + 10;
    CHECK(f[at] != 0 && f[at + 1] == 0 && f[at + 2] != 0 && f[at + 3] == 0);
    track_words_put(&w, TW_LENGTH, SHAPE, 4, 1, 10, TW_LENGTH_Y1 + 1, pal, TW_LENGTH_Y1);   /* past the layer's last row: nothing */
    int faces = 0;
    for (int i = 0; i < TW_H * TW_W; i++) faces += w.face[TW_LENGTH][i] != 0;
    CHECK_EQ_INT(faces, 0);
    track_words_put(&w, TW_LAYERS, SHAPE, 4, 1, 10, TW_Y, pal, TW_Y + TW_H - 1);   /* no such layer */
    uint8_t map[TR_COLOURS];
    for (int k = 0; k < TR_COLOURS; k++) map[k] = (uint8_t)(70 + k);
    track_words_draw(&w, TW_TIME_LIT, screen, 640, 480, map, 9);
    CHECK_EQ_INT(screen[(TW_Y + 3) * 640 + 10], 70);   /* the face */
    CHECK_EQ_INT(screen[(TW_Y + 5) * 640 + 12], 9);    /* its shadow, 2 px down and right of the face at x 10 */
    CHECK_EQ_INT(track_words_time_layer(LIGHT_TIME_DAWN, 1), TW_MORNING_LIT);
    CHECK_EQ_INT(track_words_time_layer(LIGHT_TIME_DAY, 0), TW_MIDDAY_DIM);
    CHECK_EQ_INT(track_words_time_layer(LIGHT_TIME_DUSK, 1), TW_EVENING_LIT);
    CHECK_EQ_INT(track_words_time_layer(LIGHT_TIME_NIGHT, 1), -1);   /* the night is the game's text */
}

int main(void)
{
    test_the_rows_that_apply();
    test_the_laps_row();
    test_the_reverse_row();
    test_the_values_the_keys_change();
    test_a_time_the_track_does_not_take_is_stepped_to_one_it_does();
    test_the_rows_and_the_bottom_row();
    test_a_held_weather();
    test_the_tracks_weathers();
    test_a_track_made_for_a_time();
    test_what_a_click_hits();
    test_the_row();
    test_the_layout();
    test_the_banks_words();
    test_the_description_scrolls();
    test_no_mirror_row_before_it_is_unlocked();
    return TEST_REPORT();
}
