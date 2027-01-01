/* The fake ops of the controls screen's tests (controls_plus_fake.h). */
#include "controls_plus_fake.h"

/* port_controls.c reaches the platform's files; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }
/* The CD's files are not read by this test (the tables start as the built-in defaults). */
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

static int32_t f_key(void *ctx)
{
    Fake *f = ctx;
    if (f->click_at != 0 && f->buttons != NULL) {
        *f->buttons = f->key_next == f->click_at ? 1 : 0;
        if (f->key_next == f->click_at) f->px = f->click_x;
    }
    if (f->key_next >= f->key_count && f->finish) {
        f->quit = 1;
        return 0;
    }
    if (f->move_at != 0 && f->key_next >= f->move_at) f->px = f->px_then;
    const int k = f->key_next < f->key_count ? f->keys[f->key_next++] : ESCAPE;
    if (k > 0xffff) {
        f->held = k == RELEASE ? 0 : k >> 16;
        return 0;
    }
    return k;
}
static int32_t f_key_down(void *ctx, int32_t scancode) { return ((Fake *)ctx)->held == scancode; }
static int32_t f_key_name(void *ctx, int32_t scancode, char *out, size_t size)
{
    (void)ctx;
    snprintf(out, size, "K%02x", scancode);
    return 1;
}

static int32_t f_ticks(void *ctx) { (void)ctx; return 100; }
static int32_t f_zero(void *ctx) { (void)ctx; return 0; }
static void f_void(void *ctx) { (void)ctx; }
static void f_move(void *ctx, int32_t x, int32_t y)
{
    Fake *f = ctx;
    if (f->track_pointer && !f->fixed_pointer) f->px = x, f->py = y;
}
static int32_t f_in_rect(void *ctx, int32_t a, int32_t b, int32_t c, int32_t d)
{
    const Fake *f = ctx;
    if (f->fixed_pointer && f->key_next < f->rest_from) return 0;   /* the mouse comes to rest only after the script has walked there */
    if (f->fixed_pointer && !f->in_page) return 0;   /* a mouse that rests on a page's row is not on the hub's */
    return f->track_pointer && f->px >= a && f->px <= b && f->py >= c && f->py <= d;   /* inclusive, as pointer_state_in_rect */
}
static const uint8_t *f_shape(void *ctx, int32_t bank, const char *tag)
{
    static uint8_t shape[16];
    Fake *f = ctx;
    (void)bank;
    if (strcmp(tag, "bgnd") == 0) f->legacy_bgnd++;
    if (strcmp(tag, "Donl") == 0 || strcmp(tag, "Dond") == 0) f->done_lit = strcmp(tag, "Donl") == 0;
    return shape;
}
static void f_select(void *ctx, int32_t picture) { (void)ctx, (void)picture; }
static void f_blit(void *ctx, const uint8_t *shape) { (void)ctx, (void)shape; }
static int32_t f_picture(void *ctx, int32_t picture) { (void)ctx; return picture; }
static void f_one(void *ctx, int32_t v) { (void)ctx, (void)v; }
static void f_deadline_set(void *ctx, int32_t ticks)
{
    Fake *f = ctx;
    f->expired = f->capture_times_out && ticks == 500;   /* CAPTURE_WAIT */
}
static int32_t f_deadline(void *ctx)
{
    Fake *f = ctx;
    if (f->quit) return 1;   /* the script ended with finish: whatever waits stops waiting */
    if (f->forcing) f->expired = 1;   /* a test push lasts no time here */
    if (f->expired) return 1;
    return f->deadline_calls != 0 && ++f->deadline_next >= f->deadline_calls;
}
static int f_style_now;
static int32_t f_x_now;
static void f_record(Fake *f, int kind, const char *text, int32_t y)
{
    if (f->drawn_count >= 512) return;
    Text *t = &f->drawn[f->drawn_count++];
    snprintf(t->text, sizeof t->text, "%s", text);
    t->kind = kind, t->x = f_x_now, t->y = y, t->style = f_style_now;
    f_x_now = 0;
}
static void f_text(void *ctx, int32_t style, const char *text, int32_t x, int32_t y)
{
    f_x_now = x;
    f_style_now = style;
    if (strcmp(text, "Defaults") == 0) ((Fake *)ctx)->defaults_lit = style == 1;
    f_record(ctx, PLAIN, text, y);
}
static void f_smooth(void *ctx, int32_t style, const char *text, int32_t x, int32_t y)
{
    f_x_now = x;
    f_style_now = style;
    if (strcmp(text, "Defaults") == 0) ((Fake *)ctx)->defaults_lit = style == 1;
    f_record(ctx, SMOOTH, text, y);
}
static void f_note(void *ctx, const char *text, int32_t x, int32_t y)
{
    f_x_now = x;
    f_record(ctx, NOTE, text, y);
}
static void f_title(void *ctx, const char *text, int32_t x, int32_t y)
{
    (void)x;
    f_record(ctx, TITLE, text, y);
}
static void f_header(void *ctx, const char *text, int32_t x, int32_t y, int32_t width)
{
    (void)x, (void)width;
    if (strcmp(text, "Controller") == 0) ((Fake *)ctx)->in_page = 0;
    f_record(ctx, HEADER, text, y);
}
static void f_subtitle(void *ctx, const char *text, int32_t x, int32_t y)
{
    f_x_now = x;
    ((Fake *)ctx)->in_page = 1;
    f_record(ctx, SUBTITLE, text, y);
}
int char_width = 10;   /* what a letter takes: a test makes the font wide */
static int32_t f_arrow_size(void *ctx, int32_t right, int32_t *w, int32_t *h)
{
    (void)ctx, (void)right;
    *w = 12, *h = 16;
    return 1;
}
static void f_arrow(void *ctx, int32_t right, int32_t lit, int32_t x, int32_t y)
{
    Fake *f = ctx;
    (void)x;
    f->arrow_lit[right != 0] = lit;
    if (f->arrows < 16) f->arrow_y[f->arrows] = y, f->arrow_h[f->arrows++] = 16;
}
int32_t f_text_width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * char_width; }
static void f_panel(void *ctx, const uint8_t *rgb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t framed)
{
    Fake *f = ctx;
    (void)rgb;
    if (f->panels < 64) f->panel[f->panels].x0 = x0, f->panel[f->panels].y0 = y0, f->panel[f->panels].x1 = x1, f->panel[f->panels].y1 = y1, f->panel[f->panels].style = framed;
    f->panels++;
}
static int32_t f_bgnd(void *ctx, uint8_t pixels[CONTROLS_BGND_W * CONTROLS_BGND_H], uint8_t palette[768])
{
    Fake *f = ctx;
    (void)pixels, (void)palette;
    f->composed++;
    return 1;
}
static int32_t f_bgnd_shape(void *ctx, const uint8_t pixels[CONTROLS_BGND_W * CONTROLS_BGND_H],
                            const uint8_t palette[768])
{
    Fake *f = ctx;
    (void)pixels, (void)palette;
    f->put++;
    if (f->last_frame) f->panels = 0, f->drawn_count = 0;   /* a new frame: the panels and words kept are the last one's (drawn[] is short for a long script) */
    return 1;
}
static void f_fade_in(void *ctx, int32_t first, int32_t count, const uint8_t *rgb) { (void)first, (void)count, (void)rgb; ((Fake *)ctx)->fades_in++; }
static void f_fade_out(void *ctx, int32_t first, int32_t count) { (void)first, (void)count; ((Fake *)ctx)->fades_out++; }
static int32_t f_load(void *ctx, const char *name) { (void)ctx, (void)name; return 7; }
static int32_t f_pad(void *ctx, RawPad *out)
{
    Fake *f = ctx;
    if (f->pads == NULL) return 0;
    if (!f->in_page && !f->hub_pads) {   /* the hub's polling: the pad at rest, so the script stays what the page's capture reads */
        *out = f->pads[0];
        return 1;
    }
    if (f->pad_next == 0 && f->in_page) f->pad_next = 1;   /* the first read of the script was the screen's opening */
    *out = f->pads[f->pad_next < f->pad_count ? f->pad_next++ : f->pad_count - 1];
    return 1;
}
static int32_t f_devices(void *ctx, ControlsDevice *out, int32_t max)
{
    Fake *f = ctx;
    int n = 0;
    for (; n < f->ndevs && n < max; n++) out[n] = f->devs[n];
    return n;
}
static int32_t f_device_raw(void *ctx, int32_t index, RawPad *out)
{
    Fake *f = ctx;
    if (index >= f->ndevs) return 0;
    f->dev_reads++;
    memset(out, 0, sizeof *out);
    out->gamepad = 1, out->buttons = 15, out->axes = 6;
    if (f->dev_moves && index == f->dev_which && f->dev_reads > f->dev_after) *out = f->dev_moved;
    return 1;
}
static void f_choose(void *ctx, const char *guid)
{
    Fake *f = ctx;
    snprintf(f->chose_last, sizeof f->chose_last, "%s", guid);
    f->chose_calls++;
}
/* each device's own controls: told apart by the dead zone, 11 for AA's and 12 for BB's */
static void f_bank(void *ctx, PortControls *io)
{
    const Fake *f = ctx;
    io->deadzone = f->chose_last[0] == 'A' ? 11 : f->chose_last[0] == 'B' ? 12 : 0;
}
static int32_t f_forces(void *ctx, const PortControls *c, int32_t step)
{
    Fake *f = ctx;
    if (f->nforces < 8) f->forces[f->nforces++] = step;
    f->forces_ffb = c->ffb_strength, f->forces_rumble = c->rumble_strength;
    f->forcing = step != 2 && !f->forces_none;
    return !f->forces_none;
}
static void f_save(void *ctx, const PortControls *c) { (void)ctx, (void)c; }
PortControls f_applied;
int f_applies, f_folders;
static void f_folder(void *ctx) { (void)ctx; f_folders++; }
static void f_apply(void *ctx, const PortControls *c) { (void)ctx; f_applied = *c, f_applies++; }

int shown(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i].text, text) == 0) return 1;
    return 0;
}

/* a word drawn in the given way (PLAIN, SMOOTH, HEADER, TITLE) */
int shown_as(const Fake *f, const char *text, int kind)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (f->drawn[i].kind == kind && strcmp(f->drawn[i].text, text) == 0) return 1;
    return 0;
}

int y_of_word(const Fake *f, const char *text, int kind)
{
    for (int i = f->drawn_count - 1; i >= 0; i--)
        if (f->drawn[i].kind == kind && strcmp(f->drawn[i].text, text) == 0) return f->drawn[i].y;
    return -1000;
}

ControlsMenuOps make_ops(Fake *f)
{
    ControlsMenuOps o = {
        .pointer_move_to = f_move, .pointer_in_rect = f_in_rect, .select = f_select, .blit_own = f_blit,
        .shape = f_shape, .picture_shape = f_picture, .select_default = f_void, .flip = f_void,
        .pointer_show = f_void, .deadline_set = f_deadline_set, .sound = f_one, .ticks = f_ticks, .pointer_buttons = f_zero,
        .pointer_activate_if_moved = f_void, .key = f_key, .pointer_click = f_void, .deadline_passed = f_deadline,
        .music = f_void, .pointer_off = f_void, .net_sync = f_void, .fade_in = f_fade_in, .fade_out = f_fade_out,
        .text_styles = f_void, .load_art = f_load, .free = f_one, .ctx = f, .plus_text = f_text,
        .plus_text_width = f_text_width, .plus_panel = f_panel, .plus_save = f_save, .pad_raw = f_pad,
        .plus_bgnd = f_bgnd, .plus_bgnd_shape = f_bgnd_shape, .plus_text_smooth = f_smooth, .plus_title = f_title,
        .plus_header = f_header, .plus_key_down = f_key_down, .plus_key_name = f_key_name,
        .plus_subtitle = f_subtitle, .plus_note = f_note, .plus_devices = f_devices, .plus_choose = f_choose, .plus_device_raw = f_device_raw,
        .plus_arrow_size = f_arrow_size, .plus_arrow = f_arrow, .plus_forces = f_forces, .plus_apply = f_apply, .plus_bank = f_bank, .plus_open_folder = f_folder };
    return o;
}

/* a gamepad at rest, and one with a button, a trigger or the stick pressed */
RawPad idle(void)
{
    RawPad p;
    memset(&p, 0, sizeof p);
    p.gamepad = 1, p.buttons = 15, p.axes = 6, p.hats = 0;
    return p;
}
RawPad with_button(int b)
{
    RawPad p = idle();
    p.button[b] = 1;
    return p;
}
RawPad with_axis(int a, int v)
{
    RawPad p = idle();
    p.axis[a] = (int16_t)v;
    return p;
}


void run(Run *r, const int *keys, int key_count, const RawPad *pads, int pad_count)
{
    f_style_now = 0, f_x_now = 0;   /* the non-text kinds keep the last text's style: start each run from none */
    int16_t buttons = 0;
    const int16_t pointer_active = 0, net_off = 1;
    const int32_t screen = 1;
    ControlsPlus plus = { &r->port, r->three, r->hide_look_back, r->restomod };
    int16_t controls[13] = { 0, 0, 0, /* config.dat's keys: Left, Right, Up, Down, A, Z, Space (handbrake), C (camera), H */
                             0x4b00, 0x4d00, 0x4800, 0x5000, 'A', 'Z', ' ', 'C', 'H' };
    const int16_t german = 0;
    const ControlsMenuState st = { .controls = controls, .german = &german, .buttons = &buttons,
                                   .pointer_active = &pointer_active, .net_off = &net_off, .quit = &r->fake.quit,
                                   .screen = &screen, .plus = &plus };
    r->fake.keys = keys, r->fake.key_count = key_count, r->fake.finish = r->finish, r->fake.quit = 0;
    r->fake.pads = pads, r->fake.pad_count = pad_count;
    r->fake.buttons = &buttons;
    const ControlsMenuOps o = make_ops(&r->fake);
    r->result = controls_plus_run(&st, &o, 1);
}

/* ---- the two levels (layout A): the hub, and today's three pages below it ---- */
int count_shown(const Fake *f, const char *text)
{
    int n = 0;
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i].text, text) == 0) n++;
    return n;
}

/* the hub in two groups: the keyboard's two rows, the controller's five (the pages apart from Test), Restore all defaults; no Calibrate row */
const Text *row_between(const Fake *f, const char *text, int above, int below)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (f->drawn[i].kind != HEADER && f->drawn[i].y > above && f->drawn[i].y < below && strcmp(f->drawn[i].text, text) == 0) return &f->drawn[i];
    return NULL;
}

RawPad idle_wheel(void)
{
    RawPad p = idle();
    p.gamepad = 0, p.wheel = 1, p.buttons = 12, p.axes = 4;
    return p;
}

const Text *drawn_as(const Fake *f, const char *text)
{
    const Text *w = NULL;
    for (int i = 0; i < f->drawn_count; i++)
        if (f->drawn[i].kind != HEADER && f->drawn[i].kind != TITLE && f->drawn[i].kind != SUBTITLE && strcmp(f->drawn[i].text, text) == 0) w = &f->drawn[i];
    return w;
}
