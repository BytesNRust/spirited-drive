/* The showcase page's background tint (added_gallery_tints.c): an added car's page takes its first paint's muted tone; the Warrior's page takes its own purple, as the CD's cars' showcases
 * take their body's colour (it was the plain sepia). No game data. */
#include "game/frontend/added_gallery_page.h"
#include "test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* the platform is a fake: no file is there */
uint8_t *platform_read_file(const char *path, size_t *size)
{
    (void)path;
    *size = 0;
    return NULL;
}
void platform_free_file(uint8_t *data) { free(data); }
char **platform_list_files(const char *dir, const char *pattern, int *count)
{
    (void)dir, (void)pattern;
    *count = 0;
    return NULL;
}
void platform_free_names(char **names) { free(names); }

/* purple: red and blue over green */
static int is_purple(const uint8_t rgb[3]) { return rgb[0] > rgb[1] + 8 && rgb[2] > rgb[1] + 8; }

static void test_the_warriors_page_is_tinted_purple(void)
{
    static Page p;
    memset(&p, 0, sizeof p);
    p.warrior = 1;
    p.card.info.paint_count = 1;   /* the one colour it has when colours are not on offer: Purple */
    memcpy(p.card.info.paints[0].rgb, (const uint8_t[3]){ 0x58, 0x1c, 0x54 }, 3);
    p.state.fixed = 1;
    added_gallery_tints_make(&p);
    CHECK_EQ_INT(p.has_tint, 1);
    CHECK(is_purple(p.tint));
    CHECK_EQ_INT(p.tint_percent, 82);   /* owner 2026-12-05: a bit darker (the tint keeps the sepia's brightness, so the page is dimmed by this) */
    /* with colours on offer the first of them is not purple (a catalogue colour): the Warrior's own purple tints it, not that one */
    memset(&p, 0, sizeof p);
    p.warrior = 1;
    p.card.info.paint_count = 3;
    memcpy(p.card.info.paints[0].rgb, (const uint8_t[3]){ 0x20, 0xa0, 0x20 }, 3);
    added_gallery_tints_make(&p);
    CHECK_EQ_INT(p.has_tint, 1);
    CHECK(is_purple(p.tint));
}

static void test_an_added_car_keeps_its_first_paint_tint(void)
{
    static Page p;
    memset(&p, 0, sizeof p);
    p.card.info.paint_count = 1;
    memcpy(p.card.info.paints[0].rgb, (const uint8_t[3]){ 0x20, 0xa0, 0x20 }, 3);
    added_gallery_tints_make(&p);
    CHECK_EQ_INT(p.has_tint, 1);
    CHECK(p.tint[1] > p.tint[0] && p.tint[1] > p.tint[2]);   /* green */
    CHECK_EQ_INT(p.tint_percent, 100);   /* an added car's page is not dimmed */
    memset(&p, 0, sizeof p);   /* no paint: no tint */
    added_gallery_tints_make(&p);
    CHECK_EQ_INT(p.has_tint, 0);
}

int main(void)
{
    test_the_warriors_page_is_tinted_purple();
    test_an_added_car_keeps_its_first_paint_tint();
    return test_failures != 0;
}
