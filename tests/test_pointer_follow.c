/* The pointer during a wait that holds its screen's loop (the network games box asking for games): drawn where the mouse is, only while
 * it is on the screen. SDL's dummy video driver: the events are pushed as the window system would send them. */
#include "game/sys/input.h"
#include "game/sys/pointer.h"
#include "platform/platform.h"
#include "test.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

/* what input.c and pointer.c call and this test does not need */
#include "game/sys/timer.h"
#include "game/sys/video.h"
void timer_set_deadline(int ticks) { (void)ticks; }
int timer_deadline_passed(void) { return 1; }
void video_shutdown(void) {}
unsigned platform_joy_shoulders(int device) { return (void)device, 0; }

static int drawn, at_x, at_y, shown;
void video_set_overlay(const FshEntry *shape, int x, int y) { (void)shape, drawn++, at_x = x, at_y = y; }
int video_overlay_shown(void) { return shown; }

static void move(float x, float y)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = x, event.motion.y = y;
    CHECK(SDL_PushEvent(&event));
    input_pump();
}

int main(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    pointer_start();
    shown = 1;
    move(100, 100);
    pointer_follow();
    CHECK_EQ_INT(drawn, 1);
    const int x = at_x, y = at_y;
    pointer_follow();
    CHECK_EQ_INT(drawn, 1);   /* still where it was: nothing to present */
    move(200, 150);
    pointer_follow();
    CHECK_EQ_INT(drawn, 2);
    CHECK(at_x != x && at_y != y);
    shown = 0;                /* hidden (the keys took over, or another screen): it stays hidden */
    move(300, 200);
    pointer_follow();
    CHECK_EQ_INT(drawn, 2);
    platform_shutdown();

    /* port: 854 wide, the 640 picture from column 107: the sides do nothing, until a screen sets a range that reaches them */
    PlatformConfig wide = { 854, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&wide));
    int px, py;
    move(207, 100);
    pointer_position(&px, &py);
    CHECK_EQ_INT(px, 100);
    move(50, 120);
    pointer_position(&px, &py);
    CHECK_EQ_INT(px, 100);
    CHECK_EQ_INT(py, 100);
    pointer_range(-107, 0, 747, 480);
    move(50, 130);
    pointer_position(&px, &py);
    CHECK_EQ_INT(px, -57);
    CHECK_EQ_INT(py, 130);
    move(853, 140);
    pointer_position(&px, &py);
    CHECK_EQ_INT(px, 746);
    pointer_range(0, 0, 640, 480);   /* back to the picture: clamped at once, the sides dead again */
    pointer_position(&px, &py);
    CHECK_EQ_INT(px, 640);
    move(50, 150);
    pointer_position(&px, &py);
    CHECK_EQ_INT(px, 640);
    platform_shutdown();
    return TEST_REPORT();
}
