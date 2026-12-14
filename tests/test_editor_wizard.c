/* The one wizard's choices (editor/wizard.h): the mode (New or Clone), the type, the tab and the base picked give the creator that runs; the name makes the id until the id is typed over. */
#include <stdio.h>
#include <string.h>

#include "formats/stock_content.h"
#include "wizard.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

int main(void)
{
    Wizard w;
    memset(&w, 0x55, sizeof w);

    /* Clone, Originals: a car is one of the eight you drive, 0..7 */
    wizard_start(&w, WIZARD_CLONE, WIZARD_CAR, 0);
    CHECK(w.open == 1 && w.mode == WIZARD_CLONE && w.type == WIZARD_CAR && w.tab == WIZARD_ORIGINALS && w.name[0] == '\0' && w.id[0] == '\0' && !w.id_typed, "a fresh wizard is empty");
    CHECK(wizard_bases(WIZARD_CAR) == 8, "eight game cars, got %d", wizard_bases(WIZARD_CAR));
    w.base[WIZARD_CAR] = 3;
    WizardCreate c = wizard_create(&w);
    CHECK(c.act == WIZARD_NEW_CAR && c.index == 3, "car base 3: act %d index %d", c.act, c.index);

    /* a track: the road of one of the sixteen originals */
    wizard_start(&w, WIZARD_CLONE, WIZARD_TRACK, 0);
    CHECK(wizard_bases(WIZARD_TRACK) == 16, "sixteen originals, got %d", wizard_bases(WIZARD_TRACK));
    w.base[WIZARD_TRACK] = 9;
    c = wizard_create(&w);
    CHECK(c.act == WIZARD_TRACK_FROM_ORIGINAL && c.index == 9, "the road of original 9: act %d index %d", c.act, c.index);

    /* a whole track: one of the three point-to-point tracks, all its stages */
    wizard_start(&w, WIZARD_CLONE, WIZARD_TRACK, 9);
    CHECK(!w.whole, "Trace only is offered first");
    w.whole = 1;
    w.track = 2;
    c = wizard_create(&w);
    CHECK(c.act == WIZARD_TRACK_WHOLE && c.index == 2, "the whole third track: act %d index %d", c.act, c.index);
    CHECK(strcmp(wizard_whole_from(0), "AL") == 0 && strcmp(wizard_whole_from(1), "CY") == 0 && strcmp(wizard_whole_from(2), "CL") == 0, "Alpine, City, Coastal");
    /* the circuits after them, in the order and by the names of the game's menu; TR5 is Rusty Springs' rally, a file of its own */
    static const struct { const char *from; int track; } WHOLE[] = { { "AL", 2 }, { "CY", 0 }, { "CL", 1 }, { "TR1", 3 }, { "TR2", 4 }, { "TR6", 5 },
                                                                     { "TR3", 6 }, { "TR7", 7 }, { "TR4", 8 } };
    for (int i = 0; i < 9; i++)
        CHECK(strcmp(wizard_whole_from(i), WHOLE[i].from) == 0 && strcmp(wizard_whole_name(i), stock_track_name(WHOLE[i].track)) == 0,
              "%d: %s %s", i, wizard_whole_from(i), wizard_whole_name(i));
    CHECK(strcmp(wizard_whole_from(9), "TR5") == 0 && strcmp(wizard_whole_name(9), "Rusty Springs rally") == 0, "the tenth");
    CHECK(wizard_whole_name(10) == NULL, "no eleventh name");
    /* the card's "Made from" of a clone: the name of the CD's track its studio/origin.ini keeps, circuits too */
    CHECK(strcmp(wizard_whole_name_of("TR1"), "Rusty Springs") == 0 && strcmp(wizard_whole_name_of("TR2"), "Autumn Valley") == 0 && strcmp(wizard_whole_name_of("CY"), "City") == 0, "a name by the base");
    CHECK(wizard_whole_name_of("TR9") == NULL && wizard_whole_name_of("") == NULL && wizard_whole_name_of(NULL) == NULL, "none for no base");
    CHECK(wizard_whole_from(10) == NULL && wizard_whole_from(-1) == NULL, "no eleventh");
    w.track = 10;
    CHECK(wizard_create(&w).act == WIZARD_NOTHING, "a whole track out of range is none");
    w.type = WIZARD_CAR;
    CHECK(wizard_create(&w).act == WIZARD_NEW_CAR, "a car has no whole track");

    /* New: an empty track or the empty car, whatever is chosen in the other mode */
    wizard_start(&w, WIZARD_NEW, WIZARD_TRACK, 0);
    CHECK(wizard_create(&w).act == WIZARD_NEW_TRACK, "New, track: an empty one");
    w.type = WIZARD_CAR;
    CHECK(wizard_create(&w).act == WIZARD_NEW_EMPTY_CAR, "New, car: the empty one");

    /* Clone, My projects: the project chosen, by its id; nothing chosen is no creator */
    for (int type = 0; type < WIZARD_TYPES; ++type) {
        wizard_start(&w, WIZARD_CLONE, type, 0);
        w.tab = WIZARD_MINE;
        CHECK(wizard_create(&w).act == WIZARD_NOTHING, "type %d: no project chosen", type);
        snprintf(w.mine[type], sizeof w.mine[type], "%s", "coast-road");
        c = wizard_create(&w);
        CHECK(c.act == WIZARD_CLONE_MINE && c.id != NULL && strcmp(c.id, "coast-road") == 0, "type %d: act %d", type, c.act);
    }

    /* each type keeps its own base and project when the type or the tab is switched, and the name stays */
    wizard_start(&w, WIZARD_CLONE, WIZARD_CAR, 5);
    snprintf(w.name, sizeof w.name, "%s", "My Car");
    w.type = WIZARD_TRACK;
    CHECK(wizard_create(&w).act == WIZARD_TRACK_FROM_ORIGINAL && wizard_create(&w).index == 0, "switched to a track: the first original");
    w.tab = WIZARD_MINE;
    w.type = WIZARD_CAR;
    CHECK(wizard_create(&w).act == WIZARD_NOTHING, "My projects, none chosen");
    w.tab = WIZARD_ORIGINALS;
    c = wizard_create(&w);
    CHECK(c.act == WIZARD_NEW_CAR && c.index == 5 && strcmp(w.name, "My Car") == 0, "back to the car: base and name kept");

    /* a base out of range is no creator */
    wizard_start(&w, WIZARD_CLONE, WIZARD_CAR, 0);
    w.base[WIZARD_CAR] = 8;
    CHECK(wizard_create(&w).act == WIZARD_NOTHING, "car base 8 is none");
    w.type = WIZARD_TRACK;
    w.base[WIZARD_TRACK] = -1;
    CHECK(wizard_create(&w).act == WIZARD_NOTHING, "track base -1 is none");
    wizard_start(&w, WIZARD_CLONE, WIZARD_TRACK, 99);
    CHECK(w.base[WIZARD_TRACK] == 0, "a start with a base out of range takes the first, got %d", w.base[WIZARD_TRACK]);

    if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
    puts("ok");
    return 0;
}
