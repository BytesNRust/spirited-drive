/* The one wizard that starts a new project (M2 PR3, Clone in M6): New (an empty track; an empty car comes later) or Clone (a copy that appears beside what it was made from: of one of the
 * game's originals, or of one of your own projects), a car or a track, and its name and id. The choices are pure C (test_editor_wizard); the window is wizard_popup.cpp. Retouch is the
 * same window's other mode and needs none of this: it is Edit tweak's list (App.tweak_list). */
#ifndef TNFS_EDITOR_WIZARD_H
#define TNFS_EDITOR_WIZARD_H

enum { WIZARD_CAR = 0, WIZARD_TRACK = 1, WIZARD_TYPES = 2 };
enum { WIZARD_NEW = 0, WIZARD_CLONE = 1 };
enum { WIZARD_ORIGINALS = 0, WIZARD_MINE = 1 };   /* what Clone copies */

typedef struct {
    int open;                 /* the window is asked for */
    int mode;                 /* WIZARD_NEW or WIZARD_CLONE */
    int tab;                  /* Clone: WIZARD_ORIGINALS or WIZARD_MINE */
    int type;                 /* WIZARD_CAR or WIZARD_TRACK */
    int whole;                /* Clone of an original track: 1 copies the whole track, 0 its road only */
    int track;                /* the whole track copied: 0 Alpine, 1 City, 2 Coastal, 3..9 the circuits (wizard_whole_from, wizard_whole_name) */
    int base[WIZARD_TYPES];   /* which original each type copies, kept while the type is switched: a car 0..7 (the eight you drive); a track 0..15 (the road of that original) */
    char mine[WIZARD_TYPES][64];   /* the id of the project of yours each type copies; "" none chosen */
    char name[64];            /* what is typed, the id it makes, and whether the id was typed over */
    char id[40];
    int id_typed;
    int circuit;      /* WIZARD_NEW_TRACK: a closed road, a circuit; else a stage */
} Wizard;

typedef enum { WIZARD_NOTHING = 0, WIZARD_NEW_CAR, WIZARD_NEW_TRACK, WIZARD_TRACK_FROM_ORIGINAL, WIZARD_CLONE_MINE, WIZARD_NEW_EMPTY_CAR, WIZARD_TRACK_WHOLE } WizardAct;

typedef struct {
    WizardAct act;
    int index;        /* WIZARD_NEW_CAR: the game car; WIZARD_TRACK_FROM_ORIGINAL: the original's index (original_track_stem); WIZARD_TRACK_WHOLE: wizard_whole_from's */
    const char *id;   /* WIZARD_CLONE_MINE: the project's id, in the Wizard given */
} WizardCreate;

/* the stem the whole track `index` is copied from (AL, CY, CL, TR1..TR7) and its name in the game's menu; NULL past the ten */
const char *wizard_whole_from(int index);
const char *wizard_whole_name(int index);
const char *wizard_whole_name_of(const char *from);   /* the name of the whole track `from` (wizard_whole_from's), NULL for none */
/* how many originals a type has */
int wizard_bases(int type);
/* asks for the window in `mode` on `type` with original `base` chosen (the first when out of range), name, id and project empty */
void wizard_start(Wizard *w, int mode, int type, int base);
/* what Create runs for the choices made */
WizardCreate wizard_create(const Wizard *w);

#endif
