/* A sound device that is missing at the start and appears later: drive_audio opens it then, once for each device that appears, starting the mixer as at the start and calling the owner's hook
 * (a screen's or a race's: volumes, banks). The platform is a fake here: platform_audio_open fails until `device_present`, platform_audio_device_added reports the events a test makes. */
#include "viewer/drive_audio.h"
#include "platform/platform.h"
#include "test.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static bool device_present;
static int open_calls, close_calls;
static int added_events;

bool platform_audio_open(int rate, PlatformAudioFill fill, void *user)
{
    (void)rate, (void)fill, (void)user;
    open_calls++;
    return device_present;
}
void platform_audio_close(void) { close_calls++; }
void platform_audio_lock(void) {}
void platform_audio_unlock(void) {}
bool platform_audio_device_added(void)
{
    if (added_events == 0) return false;
    added_events--;
    return true;
}
static int music_reads;          /* the track files asked for */
static char music_read[256];     /* the last one */
uint8_t *platform_read_file(const char *path, size_t *size)
{
    if (strstr(path, "/FRONTEND/MUSIC/") != NULL) music_reads++, snprintf(music_read, sizeof music_read, "%s", path);
    *size = 0;
    return NULL;
}
void platform_free_file(uint8_t *data) { (void)data; }
void platform_sleep_ms(uint32_t ms) { (void)ms; }
static uint32_t now_ms;
uint32_t platform_ticks_ms(void) { return now_ms; }

static int hook_calls;
static void hook(void *user) { (*(int *)user)++, hook_calls++; }

/* the track asked for while there was no device starts when one comes; one stopped meanwhile does not */
static void late_music(void)
{
    device_present = false, added_events = 0, music_reads = 0;
    CHECK_EQ_INT(drive_audio_device_open("data"), 0);
    drive_audio_music_set(1, 100, 0);
    drive_audio_music_play("rock1.as4");
    CHECK_EQ_INT(music_reads, 0);
    device_present = true, added_events = 1;
    CHECK_EQ_INT(drive_audio_retry(), 1);
    CHECK_EQ_INT(music_reads, 1);
    CHECK(strstr(music_read, "ROCK1.AS4") != NULL);
    drive_audio_close();

    for (int how = 0; how < 3; how++) {
        device_present = false, added_events = 0, music_reads = 0;
        CHECK_EQ_INT(drive_audio_device_open("data"), 0);
        drive_audio_music_set(1, 100, 0);
        drive_audio_music_play("rock1.as4");
        if (how == 0) drive_audio_music_stop();
        else if (how == 1) drive_audio_music_cut();
        else drive_audio_music_fade();
        device_present = true, added_events = 1;
        CHECK_EQ_INT(drive_audio_retry(), 1);
        CHECK_EQ_INT(music_reads, 0);
        drive_audio_close();
    }

    /* music off in the settings: nothing starts; and a close forgets what was asked */
    device_present = false, added_events = 0, music_reads = 0;
    CHECK_EQ_INT(drive_audio_device_open("data"), 0);
    drive_audio_music_set(0, 100, 0);
    drive_audio_music_play("rock1.as4");
    device_present = true, added_events = 1;
    CHECK_EQ_INT(drive_audio_retry(), 1);
    CHECK_EQ_INT(music_reads, 0);
    drive_audio_close();
    device_present = false;
    CHECK_EQ_INT(drive_audio_device_open("data"), 0);
    drive_audio_music_set(1, 100, 0);
    drive_audio_music_play("rock1.as4");
    drive_audio_close();
    CHECK_EQ_INT(drive_audio_device_open("data"), 0);
    drive_audio_music_set(1, 100, 0);
    device_present = true, added_events = 1;
    CHECK_EQ_INT(drive_audio_retry(), 1);
    CHECK_EQ_INT(music_reads, 0);
    drive_audio_close();
}

int main(void)
{
    int hook_user = 0;

    /* the start with no device: not open, and nothing happens until a device appears */
    device_present = false;
    CHECK_EQ_INT(drive_audio_device_open("data"), 0);
    drive_audio_on_reopen(hook, &hook_user);
    CHECK_EQ_INT(open_calls, 1);
    drive_audio_pump();
    drive_audio_pump();
    CHECK_EQ_INT(open_calls, 1);   /* no event, no try */
    CHECK_EQ_INT(hook_calls, 0);

    /* a device appears but cannot be opened: one try, no loop, the hook not called */
    added_events = 1;
    CHECK_EQ_INT(drive_audio_retry(), 0);
    CHECK_EQ_INT(open_calls, 2);
    drive_audio_pump();
    drive_audio_pump();
    CHECK_EQ_INT(open_calls, 2);   /* the event was taken: no second try until the next */
    CHECK_EQ_INT(hook_calls, 0);

    /* the retries: a headset whose event comes before it is the default opens ~1 s later, at most 3 retries */
    open_calls = 0;
    now_ms = 10000;
    added_events = 1;
    CHECK_EQ_INT(drive_audio_retry(), 0);   /* the event's try fails */
    CHECK_EQ_INT(open_calls, 1);
    now_ms += 500;
    drive_audio_pump();
    CHECK_EQ_INT(open_calls, 1);   /* not yet */
    for (int k = 0; k < 3; k++) now_ms += 1000, drive_audio_pump();
    CHECK_EQ_INT(open_calls, 4);   /* 3 retries, no more */
    now_ms += 5000;
    drive_audio_pump();
    CHECK_EQ_INT(open_calls, 4);
    added_events = 1;
    CHECK_EQ_INT(drive_audio_retry(), 0);   /* a new event starts over */
    now_ms += 1000;
    device_present = true;   /* the device is the default by now */
    CHECK_EQ_INT(drive_audio_retry(), 1);
    CHECK_EQ_INT(hook_calls, 1);
    CHECK_EQ_INT(drive_audio_retry(), 0);
    drive_audio_close();
    hook_calls = 0, hook_user = 0, device_present = false, open_calls = 0;
    CHECK_EQ_INT(drive_audio_device_open("data"), 0);
    drive_audio_on_reopen(hook, &hook_user);
    added_events = 1;
    CHECK_EQ_INT(drive_audio_retry(), 0);
    CHECK_EQ_INT(open_calls, 2);

    /* another device appears and opens: the mixer starts, the hook runs once */
    device_present = true;
    added_events = 1;
    CHECK_EQ_INT(drive_audio_retry(), 1);
    CHECK_EQ_INT(open_calls, 3);
    CHECK_EQ_INT(hook_calls, 1);
    CHECK_EQ_INT(hook_user, 1);

    /* open now: further events change nothing */
    added_events = 3;
    CHECK_EQ_INT(drive_audio_retry(), 0);
    drive_audio_pump();
    CHECK_EQ_INT(open_calls, 3);
    CHECK_EQ_INT(hook_calls, 1);

    /* closing ends the wait and the hook: a later device does not reopen what nobody asked for */
    const int closed_before = close_calls;
    drive_audio_close();
    CHECK(close_calls > closed_before);
    added_events = 1;
    device_present = true;
    CHECK_EQ_INT(drive_audio_retry(), 0);
    CHECK_EQ_INT(open_calls, 3);

    /* a start with a device never calls the hook for it */
    hook_calls = 0, added_events = 0;
    CHECK_EQ_INT(drive_audio_device_open("data"), 1);
    CHECK_EQ_INT(hook_calls, 0);
    drive_audio_close();
    late_music();
    return TEST_REPORT();
}
