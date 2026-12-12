/* The one wizard's choices (editor/wizard.h): the type and the base picked give the creator that runs; the name makes the id until the id is typed over. */
#include <stdio.h>
#include <string.h>

#include "wizard.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

int main(void)
{
    Wizard w;
    memset(&w, 0x55, sizeof w);

    /* a car starts as a game car: the base is the car, 0..7 */
    wizard_start(&w, WIZARD_CAR, 0);
    CHECK(w.open == 1 && w.type == WIZARD_CAR && w.name[0] == '\0' && w.id[0] == '\0' && !w.id_typed, "a fresh wizard is empty");
    CHECK(wizard_bases(WIZARD_CAR) == 8, "eight game cars, got %d", wizard_bases(WIZARD_CAR));
    w.base[WIZARD_CAR] = 3;
    WizardCreate c = wizard_create(&w);
    CHECK(c.act == WIZARD_NEW_CAR && c.index == 3, "car base 3: act %d index %d", c.act, c.index);

    /* a track: base 0 is an empty one, 1..16 the road of an original */
    wizard_start(&w, WIZARD_TRACK, 0);
    CHECK(wizard_bases(WIZARD_TRACK) == 17, "empty and sixteen originals, got %d", wizard_bases(WIZARD_TRACK));
    c = wizard_create(&w);
    CHECK(c.act == WIZARD_NEW_TRACK, "an empty track: act %d", c.act);
    w.base[WIZARD_TRACK] = 10;
    c = wizard_create(&w);
    CHECK(c.act == WIZARD_TRACK_FROM_ORIGINAL && c.index == 9, "the road of original 9: act %d index %d", c.act, c.index);

    /* each type keeps its own base when the type is switched, and the name stays */
    wizard_start(&w, WIZARD_CAR, 5);
    snprintf(w.name, sizeof w.name, "%s", "My Car");
    w.type = WIZARD_TRACK;
    CHECK(wizard_create(&w).act == WIZARD_NEW_TRACK, "switched to a track: empty");
    w.type = WIZARD_CAR;
    c = wizard_create(&w);
    CHECK(c.act == WIZARD_NEW_CAR && c.index == 5 && strcmp(w.name, "My Car") == 0, "back to the car: base and name kept");

    /* a base out of range is no creator */
    wizard_start(&w, WIZARD_CAR, 0);
    w.base[WIZARD_CAR] = 8;
    CHECK(wizard_create(&w).act == WIZARD_NOTHING, "car base 8 is none");
    w.type = WIZARD_TRACK;
    w.base[WIZARD_TRACK] = -1;
    CHECK(wizard_create(&w).act == WIZARD_NOTHING, "track base -1 is none");
    wizard_start(&w, WIZARD_TRACK, 99);
    CHECK(w.base[WIZARD_TRACK] == 0, "a start with a base out of range takes the first, got %d", w.base[WIZARD_TRACK]);

    if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
    puts("ok");
    return 0;
}
