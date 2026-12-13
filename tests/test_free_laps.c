/* Free laps (free_laps.h): the exe's lap counts, the setting from the environment, the running race's count. No game data. */
#include "game/sys/free_laps.h"
#include "game/sys/track_registry.h"
#include "test.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* port.cfg is not there: the platform's user files are empty (the setting's own parse is test_port_settings's) */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name; (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size) { (void)name, (void)data, (void)size; return false; }
void platform_free_file(uint8_t *data) { free(data); }

static void test_exe_counts(void)
{
    const int exe[] = { 2, 4, 6, 8, 12, 16 };
    for (size_t i = 0; i < sizeof exe / sizeof *exe; i++) CHECK(free_laps_is_exe(exe[i]));
    CHECK(!free_laps_is_exe(0));
    CHECK(!free_laps_is_exe(1));
    CHECK(!free_laps_is_exe(3));
    CHECK(!free_laps_is_exe(17));
    CHECK(!free_laps_is_exe(99));
}

/* the laps choice (0..2) a race of `laps` is in a track's table of totals: the track's own counts, else none */
static void test_choice(void)
{
    CHECK_EQ_INT(free_laps_choice(3, 4), 0);
    CHECK_EQ_INT(free_laps_choice(3, 8), 1);
    CHECK_EQ_INT(free_laps_choice(3, 16), 2);
    CHECK_EQ_INT(free_laps_choice(3, 7), -1);
    CHECK_EQ_INT(free_laps_choice(3, 12), -1);   /* the short tracks' count, not this one's */
    CHECK_EQ_INT(free_laps_choice(4, 2), 0);
    CHECK_EQ_INT(free_laps_choice(4, 6), 1);
    CHECK_EQ_INT(free_laps_choice(7, 12), 2);
    CHECK_EQ_INT(free_laps_choice(4, 16), -1);
    CHECK_EQ_INT(free_laps_choice(8, 16), 2);
    CHECK_EQ_INT(free_laps_choice(1, 4), -1);    /* a stage has no laps */
    CHECK_EQ_INT(free_laps_choice(3, 0), -1);
}

/* an added circuit has the set its card says (laps=, TrackPieceSpec); an added stage has none */
static void test_added_circuit(void)
{
    static const struct { const char *id, *stem; TrackKind kind; TrackLaps laps; int counts[3]; } ADDED[] = {
        { "ring", "RING", TRACK_KIND_CIRCUIT, TRACK_LAPS_SHORT, { 2, 6, 12 } },
        { "oval", "OVAL", TRACK_KIND_CIRCUIT, TRACK_LAPS_LONG, { 4, 8, 16 } },
        { "road", "ROAD", TRACK_KIND_STAGE, TRACK_LAPS_LONG, { 0, 0, 0 } } };
    track_registry_clear();
    for (size_t i = 0; i < sizeof ADDED / sizeof *ADDED; i++) {
        static TrackPiece piece;
        piece = (TrackPiece){ .spec = { .kind = ADDED[i].kind, .segments = 1, .laps = ADDED[i].laps }, .fingerprint = 1 };
        snprintf(piece.id, sizeof piece.id, "%s", ADDED[i].id);
        snprintf(piece.name, sizeof piece.name, "%s", ADDED[i].id);
        snprintf(piece.stem, sizeof piece.stem, "%s", ADDED[i].stem);
        char why[160];
        const int track = track_registry_add(&piece, why, sizeof why);
        CHECK(track >= TRACK_ADDED_FIRST);
        for (int choice = 0; choice < 3; choice++) {
            CHECK_EQ_INT(free_laps_exe_laps(track, choice), ADDED[i].counts[choice]);
            if (ADDED[i].counts[choice] != 0) CHECK_EQ_INT(free_laps_choice(track, ADDED[i].counts[choice]), choice);
        }
        CHECK_EQ_INT(free_laps_exe_laps(track, 3), 0);
    }
    track_registry_clear();
    CHECK_EQ_INT(free_laps_exe_laps(TRACK_ADDED_FIRST, 0), 0);   /* none registered */
}

static void test_environment(void)
{
    setenv("TNFS_LAPS", "17", 1);
    CHECK_EQ_INT(port_laps(), 17);
    setenv("TNFS_LAPS", "99", 1);
    CHECK_EQ_INT(port_laps(), 99);
    setenv("TNFS_LAPS", "0", 1);
    CHECK_EQ_INT(port_laps(), 0);
    const char *refused[] = { "100", "-3", "x", "5x", "" };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; i++) {
        setenv("TNFS_LAPS", refused[i], 1);
        CHECK(port_laps() >= 0 && port_laps() <= FREE_LAPS_MAX);   /* not the env's: port.cfg's (none here) */
        CHECK(port_laps() != 100);
    }
    unsetenv("TNFS_LAPS");
}

static void test_running_race(void)
{
    CHECK_EQ_INT(free_laps_count(), 0);
    CHECK_EQ_INT(free_laps_or(8), 8);
    free_laps_set(25);
    CHECK_EQ_INT(free_laps_count(), 25);
    CHECK_EQ_INT(free_laps_or(8), 25);
    free_laps_set(100);   /* out of range: none */
    CHECK_EQ_INT(free_laps_count(), 0);
    free_laps_set(0);
    CHECK_EQ_INT(free_laps_or(4), 4);
}

/* a circuit's distance after the race (menu_race.c keep_times): the laps run times the lap's, the free count when the race was a
 * free one (a laps=1 race on a choice of 8 laps is one lap long, not eight: its average speed was eight times too high) */
static void test_circuit_distance(void)
{
    free_laps_set(0);
    CHECK_EQ_INT(free_laps_distance(8, 1000), 8000);   /* the exe's laps */
    free_laps_set(1);
    CHECK_EQ_INT(free_laps_distance(8, 1000), 1000);
    free_laps_set(2);
    CHECK_EQ_INT(free_laps_distance(8, 1000), 2000);
    CHECK_EQ_INT(free_laps_distance(8, 0), 0);          /* no lap: none */
    free_laps_set(0);
}

int main(void)
{
    test_exe_counts();
    test_choice();
    test_added_circuit();
    test_environment();
    test_running_race();
    test_circuit_distance();
    return TEST_REPORT();
}
