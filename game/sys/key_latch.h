/* port: a key tapped between two polls of the keyboard is still seen by the sim. SDL's keyboard state is the keys as of the last pump of the
 * events: a press and release that both arrive in one pump (a long frame under load) leave it up, and the press is lost. The latch keeps a
 * pressed key down for KEY_LATCH_STEPS sim steps (or KEY_LATCH_PUMPS pumps) from its press, whatever the state says; a key still held reads down by the state. */
#ifndef TNFS_KEY_LATCH_H
#define TNFS_KEY_LATCH_H

#include <stdbool.h>
#include <stdint.h>

enum { KEY_LATCH_KEYS = 512, KEY_LATCH_STEPS = 2, KEY_LATCH_PUMPS = 3, KEY_LATCH_TAKE_MS = 500 };   /* SDL's scancodes are under 512; the exe polls the keys on every second step */

/* a key went down (its event): it reads down for the next KEY_LATCH_STEPS steps */
void key_latch_press(int key);
/* the events were pumped again: a latch older than KEY_LATCH_PUMPS pumps lets go whatever the steps (a screen that reads no sim steps) */
void key_latch_pump(uint32_t now_ms);
/* the key is latched down now */
bool key_latch_down(int key);
/* a sim step has read the keys: every latch has one step less */
void key_latch_step(void);
/* a menu has read a key: the taps latched now let go at the next pump, and from there a key is down only while it is held (a menu repeats a key still down after a slow
 * frame, and one tap was up to KEY_LATCH_PUMPS keys to it). Until that pump they stay down for a second reader of the same poll (the typed cheats). The take below stays */
void key_latch_read(void);
/* a reader that looks only when its frame is drawn (the HUD) asks whether the key was pressed since it last asked: the latch above is spent by the sim's steps, a slow
 * frame runs several before the draw, and a tap shorter than that is up again by the time it looks. The press waits for its reader for KEY_LATCH_TAKE_MS (by the
 * time of the pumps, not their count: the race loop pumps about every millisecond while idle); asking takes it. The expiry only bounds how late a press is found. What keeps a
 * menu's press out of the race that starts later is key_latch_clear: video_fade_out calls it at every screen change, the take state included. */
bool key_latch_take(int key);
/* every latch cleared (a window that lost focus sees no key) */
void key_latch_clear(void);

#endif
