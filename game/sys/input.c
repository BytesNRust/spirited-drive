#include "game/sys/input.h"

#include "game/sys/hot_key.h"
#include "game/sys/key_latch.h"
#include "game/sys/page_keys.h"
#include "game/sys/port_settings.h"
#include "game/sys/pointer.h"
#include "game/sys/video.h"
#include "platform/platform.h"

#include <stdint.h>
#include <stdlib.h>

enum { KEYS_READ = 0x80 };  /* 004c693c's flags, one a scancode */

/* 00464bd0's hooks: F5's 00464a68, the short 004f9e8c, the joystick (0043d4c0's) */
static void (*on_mute)(void);
static const int16_t *function_keys;
static void (*joystick)(JoyState **j, int32_t *present, int32_t *device, const JoyOps **ops);

static void mute(void *ctx)
{
    (void)ctx;
    if (on_mute != NULL) on_mute();
}

static void no_shot(void *ctx, const char *name) { (void)ctx, (void)name; }

static int32_t no_joy_read(void *ctx, int32_t device, uint32_t *buttons, int32_t axis[JOY_AXES])
{
    (void)ctx, (void)device, (void)buttons, (void)axis;
    return 0;
}

void input_on_keys(void (*mute_hook)(void),
                   void (*joystick_hook)(JoyState **j, int32_t *present, int32_t *device, const JoyOps **ops))
{
    on_mute = mute_hook, joystick = joystick_hook;
}

void input_function_keys(const int16_t *flag) { function_keys = flag; }

static int16_t *link_game, *link_lost;
static int page_keys_on;

void input_page_keys(int on) { page_keys_on = on; }

void input_link_words(int16_t *game, int16_t *lost) { link_game = game, link_lost = lost; }

static void (*on_close)(void);

void input_on_close(void (*hook)(void)) { on_close = hook; }

/* port: the hook runs once: its own waits may see the close again */
void input_run_close_hook(void)
{
    static int ran;
    if (ran) return;
    ran = 1;
    if (on_close != NULL) on_close();
}

static int (*close_ask)(void);
void input_on_close_ask(int (*ask)(void))
{
    close_ask = ask;
    platform_close_asks(ask != NULL);
}

static int asking;    /* port: the question's own waits pump too: one question at a time */

static int silent;
void input_close_silent(int on) { silent = on != 0; }

int input_close_ask_now(void)
{
    if (close_ask == NULL || asking) return 0;
    if (silent) {
        platform_close_drop();
        platform_close_confirmed();
        return 1;
    }
    asking = 1;
    const int yes = close_ask();
    asking = 0;
    platform_close_drop();
    if (yes) platform_close_confirmed();
    return yes;
}

void input_pump(void)
{
    static int closing;   /* port: the hook's own waits (a link game left) pump again: it runs once */
    int alive = platform_poll_events();
    if (alive && close_ask != NULL && !asking && platform_close_asked() && input_close_ask_now()) alive = 0;
    if (!alive && !closing) {
        /* The original only quits through its menus; closing the window here
         * ends the process the way a fatal error (00477a40) would, after
         * input_on_close's hook. */
        closing = 1;
        input_run_close_hook();
        video_shutdown();
        platform_shutdown();
        exit(EXIT_SUCCESS);
    }
    pointer_sync_from_os();
    /* The game's wait loops spin on this call; yield so the OS (and the
     * browser, under ASYNCIFY) keeps running. */
    platform_sleep_ms(1);
}

static int read_key(void)
{
    input_pump();
    uint8_t flags[KEY_FLAGS];
    for (int sc = 0; sc < KEYS_READ; sc++) flags[sc] = platform_key_down(sc) ? 1 : 0;
    static JoyState none;
    static const JoyOps NO_JOY = { NULL, no_joy_read, NULL };
    JoyState *j = &none;
    int32_t present = 0, device = 0;
    const JoyOps *joy_ops = &NO_JOY;
    if (joystick != NULL) joystick(&j, &present, &device, &joy_ops);
    j->button_key = 0;   /* port (menu_pad_cancel): set below only if the joystick is what gave the key */
    HotKeyState s = { 0 };
    if (link_game != NULL) s.playback = *link_game, s.dropped = *link_lost;
    const int32_t key = menu_hot_key(&s, flags, function_keys != NULL ? *function_keys : 0, j, present, device,
                                     &(const HotKeyOps){ NULL, no_shot, mute }, joy_ops);
    if (link_lost != NULL) *link_lost = s.dropped;
    if (key != 0 && j->button_key == key) return joy_menu_key(key, port_menu_pad_cancel());   /* port (menu_pad_cancel): the pad's second button is Escape */
    if (key == 0 && page_keys_on) return page_key(flags);
    return key;
}

static int last_key;       /* what the last input_get_key gave */
static int swallowed_key;  /* a key a screen ended on: read as nothing until it has been seen up or another one read */

int input_get_key(void)
{
    const int key = read_key();
    if (key != 0) key_latch_read();   /* port: a tap is one key to a menu, however slow its frames */
    if (swallowed_key != 0) {
        if (key == swallowed_key) return 0;
        swallowed_key = 0;
    }
    last_key = key;
    return key;
}

void input_swallow_held(void) { swallowed_key = last_key; }

int32_t input_menu_button(void)
{
    static JoyState none;
    static const JoyOps NO_JOY = { NULL, no_joy_read, NULL };
    JoyState *j = &none;
    int32_t present = 0, device = 0;
    const JoyOps *joy_ops = &NO_JOY;
    if (joystick != NULL) joystick(&j, &present, &device, &joy_ops);
    return joy_keys(j, present, device, joy_ops) != 0 ? joy_menu_key(j->button_key, port_menu_pad_cancel()) : 0;
}

/* German characters the name field accepts (004626d0), Unicode -> CP437. */
static int to_cp437(uint32_t cp)
{
    static const struct { uint32_t unicode; int cp437; } MAP[] = {
        { 0xFC, 0x81 }, { 0xE4, 0x84 }, { 0xF6, 0x94 }, { 0xDF, 0xE1 }, { 0xB5, 0xE6 },
        { 0xC4, 0x8E }, { 0xDC, 0x9A }, { 0xD6, 0x99 }, { 0xB0, 0xF8 }, { 0xA7, 0x15 },
    };
    if (cp >= 0x20 && cp < 0x7F) return (int)cp;
    for (size_t i = 0; i < sizeof MAP / sizeof MAP[0]; i++) {
        if (MAP[i].unicode == cp) return MAP[i].cp437;
    }
    return 0;
}

int input_next_char(void)
{
    input_pump();
    for (uint32_t cp; (cp = platform_next_text()) != 0;) {
        switch (cp) {
        case PLATFORM_TEXT_BACKSPACE:
        case PLATFORM_TEXT_ENTER:
        case PLATFORM_TEXT_ESCAPE:
            return (int)cp;
        case PLATFORM_TEXT_DELETE:
            return KEY_DELETE;
        default: {
            const int c = to_cp437(cp);
            if (c != 0) return c;
        }
        }
    }
    return 0;
}
