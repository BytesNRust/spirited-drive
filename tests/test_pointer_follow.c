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
    return TEST_REPORT();
}
