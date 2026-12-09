/* Control Central in a link game plays its opening animation (about 1.5 s) before it reads a key. The animation reads no key, and the net
 * service pumps the events it waits on, so a key tapped and let go during it was lost (an original bug, fixed in every mode). Now the
 * animation keeps the first key it sees down, and the screen's first turn takes it if no key is down by then. */
#include "game/frontend/central_run.h"
#include "test.h"

#include <stdbool.h>
#include <string.h>

/* the library's settings read files through the platform; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }
bool platform_user_file_exists(const char *name) { (void)name; return false; }
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path, (void)size; return NULL; }
uint8_t *platform_user_read_file_at(const char *rel, size_t *size) { (void)rel, (void)size; return NULL; }

enum { ESCAPE = 0x1b, ENTER = 0xd, RIGHT = 0x4d00 };

typedef struct {
    const int32_t *keys;   /* what each read of the key returns, in turn; 0 past the end */
    int count, at;
} Keys;

static int32_t key(void *ctx)
{
    Keys *const k = ctx;
    return k->at < k->count ? k->keys[k->at++] : 0;
}

static CentralRun run_with(const ControlCentralOps *o)
{
    CentralRun r;
    memset(&r, 0, sizeof r);
    r.ops = o;
    return r;
}

/* a tap that is down for a read or two of the animation, then up again: the screen's first read gets it */
static void test_a_tap_in_the_animation_is_kept(void)
{
    const int32_t seen[] = { 0, 0, ESCAPE, ESCAPE, 0, 0 };
    Keys k = { seen, 6, 0 };
    const ControlCentralOps o = { .key = key, .ctx = &k };
    CentralRun r = run_with(&o);
    for (int i = 0; i < 6; i++) central_intro_key(&r);
    CHECK_EQ_INT(central_first_key(&r, 0), ESCAPE);
    CHECK_EQ_INT(central_first_key(&r, 0), 0);   /* taken once */
}

/* the first key of the animation is the one kept, as one press would be read */
static void test_the_first_key_is_kept(void)
{
    const int32_t seen[] = { RIGHT, 0, ENTER };
    Keys k = { seen, 3, 0 };
    const ControlCentralOps o = { .key = key, .ctx = &k };
    CentralRun r = run_with(&o);
    for (int i = 0; i < 3; i++) central_intro_key(&r);
    CHECK_EQ_INT(central_first_key(&r, 0), RIGHT);
}

/* a key down when the screen reads is that key, and the kept one goes: a press is read once */
static void test_a_key_down_now_wins(void)
{
    const int32_t seen[] = { ESCAPE };
    Keys k = { seen, 1, 0 };
    const ControlCentralOps o = { .key = key, .ctx = &k };
    CentralRun r = run_with(&o);
    central_intro_key(&r);
    CHECK_EQ_INT(central_first_key(&r, ESCAPE), ESCAPE);
    CHECK_EQ_INT(central_first_key(&r, 0), 0);
}

/* no key in the animation: nothing is made up */
static void test_no_tap_no_key(void)
{
    Keys k = { NULL, 0, 0 };
    const ControlCentralOps o = { .key = key, .ctx = &k };
    CentralRun r = run_with(&o);
    for (int i = 0; i < 4; i++) central_intro_key(&r);
    CHECK_EQ_INT(central_first_key(&r, 0), 0);
    CHECK_EQ_INT(central_first_key(&r, RIGHT), RIGHT);
}

int main(void)
{
    test_a_tap_in_the_animation_is_kept();
    test_the_first_key_is_kept();
    test_a_key_down_now_wins();
    test_no_tap_no_key();
    return TEST_REPORT();
}
