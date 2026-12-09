/* The Customize Game screen's "Updates and statistics" block (page 3): one control with three values (Off, Only updates, Usage data), a small line
 * under it saying what the value sends, the ID the player can be asked for, "New usage ID" on a second Return, and the small warnings, next to what
 * causes them, that what was sent can then no longer be asked for. */
#include "game/sys/usage_counts.h"
#include "extras_rig.h"

#include <stdio.h>
#include <string.h>

#define ID "00010f10abcdefff0102030405060708"
#define ID_LINE "Usage ID: " ID
#define NO_ID "Usage ID: none yet"
#define HEADER "Updates and statistics"
#define ROW "Statistics"
#define SAYS_OFF "Nothing is sent"
#define SAYS_UPDATES "Checks for new versions, anonymous counts"
#define SAYS_USAGE "Also sessions and races, with a random ID"
#define WARN_OFF "After Done, data sent under this ID cannot be asked for"   /* gone: no test may see it */
#define WARN_NEW "Data sent under this ID cannot be asked for after this"
enum { LINE_CHARS = 56 };   /* what the small letters fit between the labels' edge and the screen's */

static int has_id, new_ids;
static int f_usage_id(void *ctx, char out[33])
{
    (void)ctx;
    snprintf(out, 33, "%s", has_id ? ID : "");
    return has_id;
}
static void f_usage_new_id(void *ctx) { (void)ctx, new_ids++, has_id = 0; }

static char small[64][80];
static int smalls;
static void f_small(void *ctx, int32_t style, const char *word, int32_t x, int32_t y)
{
    if (smalls == 64) smalls--;   /* the last drawn is always kept */
    snprintf(small[smalls++], sizeof small[0], "%s", word);
    f_text(ctx, style, word, x, y);
}
static int shown_small(const char *word)
{
    for (int i = 0; i < smalls; i++)
        if (strcmp(small[i], word) == 0) return 1;
    return 0;
}

/* 1 when `word` was drawn on the same line as the label `label` */
static int beside(const Fake *f, const char *label, const char *word)
{
    const int32_t y = y_in(f, label);
    for (int i = 0; i < f->drawn_count; i++)
        if (f->y_of[i] == y && strcmp(f->drawn[i], word) == 0) return 1;
    return 0;
}

static int pad_last_flag;   /* what the last input was: 1 a pad's button */
static int f_pad_last(void *ctx) { (void)ctx; return pad_last_flag; }

static void run_usage(Rig *r, const int *keys, int count)
{
    smalls = 0;
    r->fake.keys = keys;
    r->fake.key_count = count;
    const ExtrasMenuOps ops = {
        .pointer_move_to = f_move, .load_art = f_art, .shape = f_shape, .palette_set = f_palette, .pointer_in_rect = f_in_rect, .select = f_select,
        .blit_own = f_blit, .picture_shape = f_picture, .select_default = f_void, .pointer_hide = f_void, .flip = f_flip, .pointer_show = f_void,
        .pointer_buttons = f_buttons, .text_styles = f_styles, .fade_in = f_fade_in, .deadline_set = f_one, .fade_out = f_fade_out,
        .deadline_passed = f_zero, .sound = f_one, .ticks = f_ticks, .pointer_activate_if_moved = f_void, .key = f_key, .pointer_click = f_click,
        .pointer_off = f_void, .music = f_void, .plus_text = f_text, .plus_text_width = f_text_width, .plus_panel = f_panel, .plus_bgnd = f_bgnd,
        .plus_bgnd_shape = f_bgnd_shape, .plus_text_smooth = f_text_smooth, .plus_title = f_title, .plus_header = f_header, .extras_save = f_save,
        .ctx = &r->fake, .profile = r->profile, .usage_id = f_usage_id, .usage_new_id = f_usage_new_id, .plus_text_small = f_small, .pad_last = f_pad_last };
    (void)extras_menu_run(&r->e, &r->unlock, 1, &ops);
    rig_held_named = 0;   /* the scenario ends with the run, as the rig's does */
}

/* the control on the value `sharing` (0 Off, 1 Only updates, 2 Usage data), then `presses` times Right (or Left, negative), then Done */
static void step_then_done(Rig *r, int sharing, int presses, int profile)
{
    int keys[64];
    if (profile == PROFILE_STOCK) hold_stock(0, !has_id);   /* the rows the keys go past: the mode's, and New usage ID while there is no ID */
    else if (!has_id) { const int no_id[] = { ROW_LUNAR, ROW_USAGE_ID }; hold_rows(no_id, 2); }
    int n = keys_to_row(keys, ROW_STATISTICS);
    for (int i = 0; i < (presses < 0 ? -presses : presses); i++) keys[n++] = presses < 0 ? LEFT : RIGHT;
    n = downs(keys, n, downs_to_done(ROW_STATISTICS));
    keys[n++] = ENTER;
    setup(r);
    r->e.update_check = sharing > 0, r->e.usage_data = sharing == 2;
    r->profile = profile;
    run_usage(r, keys, n);
}

static void test_one_control_with_three_values(void)
{
    has_id = 0;
    Rig r;
    /* Only updates to begin with; Right: Usage data, again: Off, again: Only updates; Left goes the other way */
    static const struct { int from, presses, check, usage; } STEPS[] = { { 1, 1, 1, 1 }, { 1, 2, 0, 0 }, { 1, 3, 1, 0 }, { 1, -1, 0, 0 }, { 0, 1, 1, 0 }, { 2, 1, 0, 0 } };
    for (size_t i = 0; i < sizeof STEPS / sizeof STEPS[0]; i++) {
        step_then_done(&r, STEPS[i].from, STEPS[i].presses, PROFILE_STOCK);   /* a mode that holds most rows leaves this one free */
        CHECK_EQ_INT(r.fake.saves, 1);
        CHECK_EQ_INT(r.fake.saved.update_check, STEPS[i].check);
        CHECK_EQ_INT(r.fake.saved.usage_data, STEPS[i].usage);
    }
}

static void test_the_value_says_what_it_sends(void)
{
    static const char *const VALUE[3] = { "Off", "Only updates", "Usage data" };
    static const char *const SAYS[3] = { SAYS_OFF, SAYS_UPDATES, SAYS_USAGE };
    for (int sharing = 0; sharing < 3; sharing++) {
        has_id = 0;
        Rig r;
        int keys[64];
        int n = keys_to_row(keys, ROW_STATISTICS);
        keys[n++] = ESCAPE;
        setup(&r);
        r.e.update_check = sharing > 0, r.e.usage_data = sharing == 2;
        run_usage(&r, keys, n);
        CHECK(shown(&r.fake, HEADER));
        CHECK(beside(&r.fake, ROW, VALUE[sharing]));
        CHECK(shown_small(SAYS[sharing]));
        CHECK(shown(&r.fake, "New usage ID"));
        CHECK(shown(&r.fake, NO_ID) == (sharing == 2));   /* an ID is only spoken of with usage data */
        CHECK(!shown(&r.fake, "Updates and anonymous stats") && !shown(&r.fake, "Share usage data"));
    }
}

static void test_the_id_shows_and_leaving_usage_data_warns(void)
{
    has_id = 1, new_ids = 0;
    usage_counts_reset();
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_STATISTICS);
    keys[n++] = IDLE;
    keys[n++] = LEFT;   /* Usage data to Only updates */
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.usage_data = 1;
    run_usage(&r, keys, n);
    CHECK(shown(&r.fake, ID_LINE));
    CHECK(!shown_small(WARN_OFF));   /* leaving Usage data shows no notice: the docs and the website say what happens to the data */
    CHECK(shown_small("Also sessions and races, with a random ID") || shown_small("Checks for new versions, anonymous counts"));   /* the control's own line stays */
    CHECK_EQ_INT(r.e.usage_data, 1);   /* Escape: as it was */
    CHECK_EQ_INT(new_ids, 0);
    /* the pages looked at are counted for the session's end */
    CHECK(usage_counts().screens & (1u << USAGE_SCREEN_CUSTOMIZE));
    CHECK(usage_counts().screens & (1u << USAGE_SCREEN_CUSTOMIZE_3));
    CHECK((usage_counts().screens & (1u << USAGE_SCREEN_AUDIO)) == 0);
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
    CHECK(!shown_small(WARN_NEW));   /* no notice: the docs and the website say what a new ID means; the second Return is the confirmation */

    has_id = 1, new_ids = 0;
    n = keys_to_row(keys, ROW_USAGE_ID);
    keys[n++] = ENTER, keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.usage_data = 1;
    run_usage(&r, keys, n);
    CHECK_EQ_INT(new_ids, 1);
    CHECK(shown(&r.fake, NO_ID));
    CHECK(smalls == 0 || strcmp(small[smalls - 1], WARN_NEW) != 0);
    /* with no ID there is nothing to renew, and nothing to confirm */
    new_ids = 0;
    setup(&r);
    run_usage(&r, keys, n);
    CHECK_EQ_INT(new_ids, 0);
    CHECK(!shown(&r.fake, "Return again"));

    /* after a pad's button the hint names the pad's: A, not Return */
    has_id = 1, pad_last_flag = 1;
    n = keys_to_row(keys, ROW_USAGE_ID);
    keys[n++] = ENTER;
    keys[n++] = ESCAPE;
    setup(&r);
    run_usage(&r, keys, n);
    pad_last_flag = 0;
    CHECK(beside(&r.fake, "New usage ID", "A again"));
    CHECK(!shown(&r.fake, "Return again"));
}

/* the page still fits above Done and Cancel, and the small lines in the screen's width */
static void test_the_lines_fit(void)
{
    has_id = 1;
    Rig r;
    int keys[64];
    int n = keys_to_row(keys, ROW_USAGE_ID);
    keys[n++] = ESCAPE;
    setup(&r);
    r.e.usage_data = 1;
    run_usage(&r, keys, n);
    CHECK(y_in(&r.fake, HEADER) > y_in(&r.fake, "Restore profile defaults"));
    CHECK(y_in(&r.fake, ID_LINE) > y_in(&r.fake, "New usage ID"));
    CHECK(y_in(&r.fake, ID_LINE) + LINE <= EXTRAS_NAV_Y0);
}

int main(void)
{
    test_one_control_with_three_values();
    test_the_value_says_what_it_sends();
    test_the_id_shows_and_leaving_usage_data_warns();
    test_a_new_id_takes_two_returns();
    test_the_lines_fit();
    return TEST_REPORT();
}
