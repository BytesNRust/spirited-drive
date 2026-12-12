/* The one wizard that starts a new project (M2 PR3): a car or a track, what it starts as, and its name and id. The choices are pure C (test_editor_wizard); the window is
 * wizard_popup.cpp. Retouch is the same window's other mode and needs none of this: it is Edit tweak's list (App.tweak_list). */
#ifndef TNFS_EDITOR_WIZARD_H
#define TNFS_EDITOR_WIZARD_H

enum { WIZARD_CAR = 0, WIZARD_TRACK = 1, WIZARD_TYPES = 2 };

typedef struct {
    int open;                 /* the window is asked for */
    int type;                 /* WIZARD_CAR or WIZARD_TRACK */
    int base[WIZARD_TYPES];   /* what each type starts as, kept while the type is switched: a car 0..7 (the eight you drive); a track 0 = empty, 1..16 = the road of that original */
    char name[64];            /* what is typed, the id it makes, and whether the id was typed over */
    char id[40];
    int id_typed;
} Wizard;

typedef enum { WIZARD_NOTHING = 0, WIZARD_NEW_CAR, WIZARD_NEW_TRACK, WIZARD_TRACK_FROM_ORIGINAL } WizardAct;

typedef struct {
    WizardAct act;
    int index;   /* WIZARD_NEW_CAR: the game car; WIZARD_TRACK_FROM_ORIGINAL: the original's index (original_track_stem) */
} WizardCreate;

/* how many bases a type has */
int wizard_bases(int type);
/* asks for the window on `type` with base `base` chosen (the first when out of range), name and id empty */
void wizard_start(Wizard *w, int type, int base);
/* what Create runs for the choices made */
WizardCreate wizard_create(const Wizard *w);

#endif
