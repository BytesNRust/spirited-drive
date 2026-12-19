// Which machines get the Manager full screen.
#include <stdio.h>
#include "handheld.h"

static int failures;

// the 960x640 design whole on the screen, grown or shrunk
static void fits(int w, int h, float want)
{
    const float got = handheld_fit(w, h);
    if (got < want - 0.001f || got > want + 0.001f) failures++, printf("FAIL fit %dx%d: %.4f, wanted %.4f\n", w, h, got, want);
}

static void expect(const char *what, HandheldFacts f, int want)
{
    const int got = handheld_screen(&f);
    if (got != want) failures++, printf("FAIL %s: %d, wanted %d\n", what, got, want);
}

int main(void)
{
    expect("a desktop PC", (HandheldFacts){ .vendor = "ASUSTeK", .product = "PRIME", .video_driver = "x11", .screen_w = 1920, .screen_h = 1040 }, 0);
    expect("nothing known", (HandheldFacts){ 0 }, 0);
    expect("a 1366x768 laptop", (HandheldFacts){ .video_driver = "windows", .screen_w = 1366, .screen_h = 728 }, 0);
    expect("a Deck in game mode", (HandheldFacts){ .steam_deck = "1", .video_driver = "x11", .screen_w = 1280, .screen_h = 800 }, 1);
    expect("a Deck in desktop mode", (HandheldFacts){ .vendor = "Valve", .product = "Jupiter", .video_driver = "wayland", .screen_w = 1280, .screen_h = 752 }, 1);
    expect("an OLED Deck", (HandheldFacts){ .vendor = "Valve", .product = "Galileo", .video_driver = "x11", .screen_w = 1280, .screen_h = 752 }, 1);
    expect("another Valve board", (HandheldFacts){ .vendor = "Valve", .product = "Index", .video_driver = "x11", .screen_w = 1920, .screen_h = 1040 }, 0);
    expect("a firmware with no window system (R36S, Anbernic)", (HandheldFacts){ .video_driver = "kmsdrm", .screen_w = 1280, .screen_h = 720 }, 1);
    expect("a screen that cannot hold the window", (HandheldFacts){ .video_driver = "wayland", .screen_w = 640, .screen_h = 480 }, 1);
    expect("a screen too short for the window and its title bar", (HandheldFacts){ .video_driver = "windows", .screen_w = 1366, .screen_h = 699 }, 1);
    expect("a screen just tall enough", (HandheldFacts){ .video_driver = "windows", .screen_w = 1366, .screen_h = 700 }, 0);
    expect("forced on", (HandheldFacts){ .forced = "1", .video_driver = "x11", .screen_w = 1920, .screen_h = 1040 }, 1);
    expect("forced off on a Deck", (HandheldFacts){ .forced = "0", .steam_deck = "1" }, 0);
    expect("an empty override decides nothing", (HandheldFacts){ .forced = "", .steam_deck = "1" }, 1);
    expect("RecompLauncher's big picture on a desktop", (HandheldFacts){ .mode = "bigpicture", .video_driver = "x11", .screen_w = 1920, .screen_h = 1040 }, 1);
    expect("another launcher mode decides nothing", (HandheldFacts){ .mode = "windowed", .video_driver = "x11", .screen_w = 1920, .screen_h = 1040 }, 0);
    expect("forced off wins over big picture", (HandheldFacts){ .forced = "0", .mode = "bigpicture" }, 0);
    fits(1280, 800, 1.25f);           // a Deck: 16:10
    fits(640, 480, 640.0f / 960.0f);  // an R36S: 4:3
    fits(1280, 720, 1.125f);          // 16:9
    fits(720, 720, 0.75f);            // a square screen
    fits(0, 0, 1.0f);                 // not known yet
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
