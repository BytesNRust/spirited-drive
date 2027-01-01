/* --drive's loop, shared by drive_run.c (the window, the loop's steps) and drive_run_shot.c (the headless screenshots): the steps the two of them use. */
#ifndef TNFS_DRIVE_RUN_PRIVATE_H
#define TNFS_DRIVE_RUN_PRIVATE_H

#include "game/race/race_sound.h"
#include "viewer/drive_session.h"
#include "viewer/track_viewer.h"
#include "viewer/light_edit.h"
#include "game/viewer/wrong_way_draw.h"

#include <stdint.h>

enum { KEY_F1 = 0x3b, KEY_F2 = 0x3c, KEY_F3 = 0x3d, KEY_F9 = 0x43 };

extern RaceSoundBanks drive_banks;
extern int present_dry;   /* port (dev, TNFS_FRAME_TIMES): present_drive without the platform */

void take_detail(int32_t *pending);
void drive_tick(uint32_t input);
void run_music_volume(void *user, int16_t volume);
void police_keep(RaceState *race);
void start_at_node(RaceState *race);
int f3_env_press(int32_t frame);
int env_press(int32_t frame);
void env_buttons(int32_t frame);
/* the race loop's sound, music and force calls (drive_run_sound.c; RaceRunOps) */
int32_t run_music_rand(void *ctx, int32_t n);
void run_music_play(void *ctx, int32_t track);
void run_music_fill(void *ctx);
void run_sound_setup(void *ctx);
void run_sound_end(void *ctx);
void run_sound_banks(void *ctx);
void run_audio_reopened(void *ctx);
void run_followed_sound_words(void);
void run_start_voices(void *ctx);
void run_engines_start(void *ctx);
void run_forces_on(void *ctx);
void run_forces_clear(void *ctx);
void run_forces_off(void *ctx);
/* the frame as it is shown, overlays and light's mask with it (ViewerImage, track_load.h): good until the next call */
void drive_compose_image(const uint8_t *shown, int width, const uint8_t *palette, ViewerImage *out);
/* port (dev, env only): TNFS_START_NODE's placing of a car at a node of the road */
void place_car(Car *car, RaceState *race, double where);
int write_drive_ppm(const char *path, const uint8_t *shown, int width, const uint8_t *palette);
void present_drive(const Track *t, uint8_t *pixels);
void drive_vhs_sound(void);   /* port (replay_vhs): tells the mix whether a taped replay is on */
uint32_t screenshot_input(uint32_t i, uint32_t ticks);

/* the picture (drive_run_image.c) */
extern int drive_pedals_on;        /* port (pedals_hud, Restomod): the pedals and wheel readout, as the race started; -1 not read (a headless screenshot) */
extern int drive_light_editor_started;         /* a headless run's screenshot starts the editor itself (write_drive_ppm) */
extern LightEdit drive_light_editor;          /* port (light_edit): the live light editor (light_edit.h) */
extern WrongWay drive_wrong_way;            /* port (wrong_way): the player's wrong-way warning (wrong_way.h) */
void drive_light_dash_node(void);
int drive_lit_colour_palettes(const uint8_t *palette, uint8_t out[PLATFORM_LIT_SLOTS][768]);
const uint8_t *drive_pedals_readout(const uint8_t *shown, int width, int height, const uint8_t *palette, int below);
void drive_vhs_read(void);
const PlatformOverlay *drive_frame_overlay(const uint8_t *shown, int width, int height);

#endif
