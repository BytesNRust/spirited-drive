// Is this a handheld game device, where the Manager runs full screen instead of as a floating window.
#ifndef TNFS_LAUNCHER_HANDHELD_H
#define TNFS_LAUNCHER_HANDHELD_H

#ifdef __cplusplus
extern "C" {
#endif

// What the program can read about the machine; a NULL text or a 0 size is "not known".
typedef struct HandheldFacts {
    const char *forced;                 // TNFS_HANDHELD: "1" or "0" decides
    const char *mode;                   // RECOMPLAUNCHER_MODE: "bigpicture" is a launcher on a TV or a Deck, which wants full screen
    const char *steam_deck;             // SteamDeck, set by Steam on a Deck
    const char *vendor, *product;       // the board, from the firmware (Linux DMI)
    const char *video_driver;           // SDL's
    int screen_w, screen_h;             // the display's usable size
} HandheldFacts;

int handheld_screen(const HandheldFacts *f);
// the scale at which the Manager's 960x640 design is whole on a screen of this size; 1 when the size is not known
float handheld_fit(int screen_w, int screen_h);

#ifdef __cplusplus
}
#endif
#endif
