/* The Customize Game screen's usage data rows (page 3): the switch, off until turned on and applied on Done; the ID the player can be asked for;
 * "New usage ID" on a second Return; and the warnings that what was sent can then no longer be asked for. */
#include "game/sys/usage_counts.h"
#include "extras_rig.h"

#include <stdio.h>
#include <string.h>

#define ID "00010f10abcdefff0102030405060708"
#define ID_LINE "Usage ID: " ID
#define NO_ID "Usage ID: none yet"
/* two lines each: one line runs off the screen's right edge */
#define WARN_OFF "After Done, data sent under this ID"
#define WARN_OFF_2 "cannot be asked for"
#define WARN_NEW "Data sent under this ID cannot"
#define WARN_NEW_2 "be asked for after this"
enum { LINE_CHARS = 40 };   /* what the font fits between the labels' edge and the screen's */

static int has_id, new_ids;
static int f_usage_id(void *ctx, char out[33])
{
    (void)ctx;
    snprintf(out, 33, "%s", has_id ? ID : "");
    return has_id;
}
static void f_usage_new_id(void *ctx) { (void)ctx, new_ids++, has_id = 0; }

/* 1 when `word` was drawn on the same line as the label `label` */
static int beside(const Fake *f, const char *label, const char *word)
{
    const int32_t y = y_in(f, label);
    for (int i = 0; i < f->drawn_count; i++)
        if (f->y_of[i] == y && strcmp(f->drawn[i], word) == 0) return 1;
    return 0;
}

static void run_usage(Rig *r, const int *keys, int count)
{
    r->fake.keys = keys;
    r->fake.key_count = count;
    const ExtrasMenuOps ops = {
        .pointer_move_to = f_move, .load_art = f_art, .shape = f_shape, .palette_set = f_palette, .pointer_in_rect = f_in_rect, .select = f_select,
        .blit_own = f_blit, .picture_shape = f_picture, .select_default = f_void, .pointer_hide = f_void, .flip = f_flip, .pointer_show = f_void,
        .pointer_buttons = f_buttons, .text_styles = f_styles, .fade_in = f_fade_in, .deadline_set = f_one, .fade_out = f_fade_out,
        .deadline_passed = f_zero, .sound = f_one, .ticks = f_ticks, .pointer_activate_if_moved = f_void, .key = f_key, .pointer_click = f_click,
        .pointer_off = f_void, .music = f_void, .plus_text = f_text, .plus_text_width = f_text_width, .plus_panel = f_panel, .plus_bgnd = f_bgnd,
        .plus_bgnd_shape = f_bgnd_shape, .plus_text_smooth = f_text_smooth, .plus_title = f_title, .plus_header = f_header, .extras_save = f_save,
        .ctx = &r->fake, .profile = r->profile, .usage_id = f_usage_id, .usage_new_id = f_usage_new_id };
    (void)extras_menu_run(&r->e, &r->unlock, 1, &ops);
}

static void test_off_until_turned_on(void)
{
    has_id = 0;
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_USAGE);
    keys[n++] = ESCAPE;
    setup(&r);
    CHECK_EQ_INT(r.e.usage_data, 0);
    run_usage(&r, keys, n);
    CHECK(shown(&r.fake, "Share usage data"));
    CHECK(shown(&r.fake, "New usage ID"));
    CHECK(shown(&r.fake, NO_ID));
    CHECK(!shown(&r.fake, WARN_OFF));

    n = keys_to_row(keys, ROW_USAGE);
    keys[n++] = RIGHT;
    n = downs(keys, n, downs_to_done(ROW_USAGE));
    keys[n++] = ENTER;
    setup(&r);
    run_usage(&r, keys, n);
    CHECK_EQ_INT(r.fake.saves, 1);
    CHECK_EQ_INT(r.fake.saved.usage_data, 1);
    /* a mode that holds most rows leaves this one free */
    setup(&r);
    r.profile = PROFILE_STOCK;
    run_usage(&r, keys, n);
    CHECK_EQ_INT(r.fake.saved.usage_data, 1);
}

static void test_the_id_shows_and_turning_off_warns(void)
{
    has_id = 1, new_ids = 0;
    usage_counts_reset();
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_USAGE);
    keys[n++] = IDLE;
    keys[n++] = RIGHT;   /* On to Off */
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.usage_data = 1;
    run_usage(&r, keys, n);
    CHECK(shown(&r.fake, ID_LINE));
    CHECK(shown(&r.fake, WARN_OFF));
    /* the pages looked at are counted for the session's end */
    CHECK(usage_counts().screens & (1u << USAGE_SCREEN_CUSTOMIZE));
    CHECK(usage_counts().screens & (1u << USAGE_SCREEN_CUSTOMIZE_3));
    CHECK((usage_counts().screens & (1u << USAGE_SCREEN_AUDIO)) == 0);
    CHECK_EQ_INT(r.e.usage_data, 1);   /* Escape: as it was */
    CHECK_EQ_INT(new_ids, 0);
}

static void test_a_new_id_takes_two_returns(void)
{
    has_id = 1, new_ids = 0;
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_USAGE_ID);
    keys[n++] = RIGHT, keys[n++] = LEFT;   /* an action: the arrows do nothing */
    keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.usage_data = 1;
    run_usage(&r, keys, n);
    CHECK_EQ_INT(new_ids, 0);
    CHECK(beside(&r.fake, "New usage ID", "Return again"));
    CHECK(!beside(&r.fake, "Restore profile defaults", "Return again"));   /* only the row that asked */
    CHECK(shown(&r.fake, WARN_NEW));
    CHECK(shown(&r.fake, WARN_NEW_2));
    CHECK(shown(&r.fake, ID_LINE));

    has_id = 1, new_ids = 0;
    n = keys_to_row(keys, ROW_USAGE_ID);
    keys[n++] = ENTER, keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.usage_data = 1;
    run_usage(&r, keys, n);
    CHECK_EQ_INT(new_ids, 1);
    CHECK(shown(&r.fake, NO_ID));
    CHECK(!shown(&r.fake, WARN_NEW));
    /* with no ID there is nothing to renew, and nothing to confirm */
    new_ids = 0;
    setup(&r);
    run_usage(&r, keys, n);
    CHECK_EQ_INT(new_ids, 0);
    CHECK(!shown(&r.fake, "Return again"));
}

/* the page still fits above Done and Cancel with the ID and a warning on it */
static void test_the_lines_fit(void)
{
    has_id = 1;
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_USAGE);
    keys[n++] = RIGHT;
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.usage_data = 1;
    run_usage(&r, keys, n);
    CHECK(y_in(&r.fake, ID_LINE) > y_in(&r.fake, "Restore profile defaults"));
    CHECK(y_in(&r.fake, WARN_OFF) > y_in(&r.fake, ID_LINE));
    CHECK(y_in(&r.fake, WARN_OFF_2) > y_in(&r.fake, WARN_OFF));
    CHECK(y_in(&r.fake, WARN_OFF_2) + LINE <= EXTRAS_NAV_Y0);
    CHECK(strlen(WARN_OFF) <= LINE_CHARS && strlen(WARN_OFF_2) <= LINE_CHARS && strlen(WARN_NEW) <= LINE_CHARS && strlen(WARN_NEW_2) <= LINE_CHARS);
}

int main(void)
{
    test_off_until_turned_on();
    test_the_id_shows_and_turning_off_warns();
    test_a_new_id_takes_two_returns();
    test_the_lines_fit();
    return TEST_REPORT();
}
