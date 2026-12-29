/* The screen palette a race gives the Model window's car («In race»): built with the game's own code (game/race/race_palette.c, car_colours.c) from the track's
 * colours, the car's own '!xxx' and the shared car palette. Not in it: the other cars' colours, the HUD's and the dashboard's when it has none. */
#ifndef TNFS_TRACK_EDITOR_RACE_COLOURS_H
#define TNFS_TRACK_EDITOR_RACE_COLOURS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t bgra[256 * 4];   /* the screen palette */
    uint8_t enabled[256];    /* the entries a car's colour may be matched to */
} RaceColours;

/* All colours 6 bits a channel. */
typedef struct {
    const uint8_t *track6;     /* the track's first 96 colours */
    const uint8_t *own6;       /* the car's '!xxx', 23 colours; NULL: none */
    const uint8_t *dash6;      /* the dashboard's 48; NULL: none */
    uint8_t *carpal;           /* CARFAMS/CARPAL.FSH's bytes; NULL: none */
    const uint8_t *bank;       /* the car's high texture bank and its 256 colours, for the fit; NULL: no fit */
    const uint8_t *bank6;
    int race;                  /* 0 time trial, 1 head to head, 2 single race (Drive's) */
    int fitted;                /* the car_colours setting: the car slots fitted to the colours the car shows */
} RaceColoursIn;

/* 0 when there is no track colours or no memory */
int race_colours_make(const RaceColoursIn *in, RaceColours *out);
/* The same, its pieces read from the game's files: the terrain palette of `track` (a stem of the game's tracks, e.g. "TR1"), the shared car palette and the
 * dashboard of the car `stem` (when the disc has one). `cfm`: the car's file as the scene draws it (painted). `race` and `fitted` as above. 0 with `why`
 * when the track or the car cannot be read. */
int race_colours_load(const char *cd, const char *track, const char *stem, const uint8_t *cfm, size_t cfm_size, int race, int fitted, RaceColours *out,
                      char *why, size_t why_cap);
/* each of `pal`'s car entries (0..0xf9, 8 bits a channel) becomes the screen colour a race shows it as */
void race_colours_map(const RaceColours *c, uint8_t pal[768]);

#ifdef __cplusplus
}
#endif

#endif
