/* The layout of a track kit (tnfs-studio track kit and track build, studio/track_kit.h): the one place that spells its paths.
 *
 *   mod.ini              the card of the track piece the kit builds
 *   studio/origin.ini    what the kit was made from (Studio's own file, never in the zip)
 *   stage<n>/<part>      stage n's sources, the parts below
 *   base/<n>/<file>      the files the tables and pictures of stage n are laid over: never edited
 *   build/               the build's: build/piece/ and build/<id>.zip
 *
 * A part with a base file is exchanged (formats/resource_exchange.h): its folder holds tables and PNGs, and the build lays them over the
 * base, so an unedited part gives the base's bytes. The others are copied as they are.
 *
 * A circuit of the CD (TR1..TR7) is one ring: the kit has a stage1 alone, and the CD's files are TR<n> with no stage number after it. */
#ifndef TNFS_TRACK_KIT_PATHS_H
#define TNFS_TRACK_KIT_PATHS_H

#include <stdio.h>
#include <string.h>

/* 1 for a circuit of the CD, "TR1".."TR7" */
static inline int track_kit_is_circuit(const char *from)
{
    return from[0] == 'T' && from[1] == 'R' && from[2] >= '1' && from[2] <= '7' && from[3] == '\0';
}

/* the CD's lap set of that circuit (the game's track_laps_short): 1 the short one */
static inline int track_kit_circuit_short(const char *from)
{
    return track_kit_is_circuit(from) && strchr("2367", from[2]) != NULL;
}

/* the CD's circuit a kit of `from` takes its rally road from, NULL for none: Rusty Springs' rally races TR5, not TR1's road */
static inline const char *track_kit_rally_road(const char *from)
{
    return strcmp(from, "TR1") == 0 ? "TR5" : NULL;
}

/* the root of the CD's files of stage `stage` of the track `from` */
static inline void track_kit_cd_root(const char *from, int stage, char *out, size_t cap)
{
    if (track_kit_is_circuit(from)) snprintf(out, cap, "%.3s", from);
    else snprintf(out, cap, "%.7s%d", from, stage);
}

typedef struct {
    const char *kit;     /* below stage<n>/: a folder (exchanged, or a tree of copies) or a file */
    const char *piece;   /* below the piece's root and below the CD's or the port data's, "%s" the root (stem and stage) */
    const char *base;    /* below base/<n>/, for an exchanged part; NULL for a copied one */
    int needed;          /* 1: every stage has it */
    int port;            /* 1: it comes from the port's data, not the CD */
    int tree;            /* 1: a folder of files copied as they are */
} TrackKitPart;

static const TrackKitPart TRACK_KIT_PARTS[] = {
    { "road", "SIMDATA/MISC/%s.TRI", "road.tri", 1, 0, 0 },
    { "info.txt", "SIMDATA/MISC/%sINFO", 0, 1, 0, 0 },
    { "art/day-english", "SIMDATA/ETRACKFM/%s_001.FAM", "day-english.fam", 1, 0, 0 },
    { "art/day-german", "SIMDATA/GTRACKFM/%s_001.FAM", "day-german.fam", 1, 0, 0 },
    { "art/dusk", "SIMDATA/NTRACKFM/%s_T01.FAM", "dusk.fam", 0, 0, 0 },   /* dawn and dusk */
    { "art/mirror", "SIMDATA/NTRACKFM/%s_M01.FAM", "mirror.fam", 0, 0, 0 },
    { "art/rally", "SIMDATA/NTRACKFM/%s_R01.FAM", "rally.fam", 0, 0, 0 },
    { "light.txt", "track_light/%s.txt", 0, 0, 1, 0 },
    { "places.txt", "track/%s.txt", 0, 0, 1, 0 },
    { "masks", "track_masks/%s", 0, 0, 1, 1 },
    { "light.engine2.txt", "track_light/%s.engine2.txt", 0, 0, 1, 0 },   /* the second light engine's own file, when the port has one */
};

enum { TRACK_KIT_PART_COUNT = sizeof TRACK_KIT_PARTS / sizeof TRACK_KIT_PARTS[0], TRACK_KIT_DUSK = 4 };

#define TRACK_KIT_MOD_INI "mod.ini"
#define TRACK_KIT_README "README.txt"
#define TRACK_KIT_BUILD "build"
#define TRACK_KIT_BUILD_PIECE "build/piece"
#define TRACK_KIT_MASKS "masks"           /* below stage<n>/: the PNGs the build takes (the "masks" part) */
#define TRACK_KIT_MASKS_PSD "art-source/textures"   /* below stage<n>/: a PSD a texture, its "mask" layer the PNG's source; no part, never built */
#define TRACK_KIT_MASKS_PSD_OLD "masks-psd"         /* where the mask PSDs were: carried into the texture PSDs, never deleted */

#endif
