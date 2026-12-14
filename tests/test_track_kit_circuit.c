/* A track kit of one of the CD's circuits (M9 PR6): the card's lap set is the game's for that circuit, and a zip to share counts the kit's files
 * against the circuit's own on the CD (TR<n>, one stage, no stage number after it) */
#include "formats/track_kit_paths.h"
#include "game/race/race_sim.h"
#include "game/sys/track_registry.h"
#include "provenance.h"
#include "test.h"

#include <string.h>

static void test_the_lap_sets_are_the_games(void)
{
    static const char *const CIRCUITS[] = { "TR1", "TR2", "TR3", "TR4", "TR5", "TR6", "TR7" };
    for (size_t i = 0; i < sizeof CIRCUITS / sizeof CIRCUITS[0]; i++) {
        CHECK(track_kit_is_circuit(CIRCUITS[i]));
        CHECK_EQ_INT(track_kit_circuit_short(CIRCUITS[i]), track_laps_short(race_sim_track_index(CIRCUITS[i])));
    }
    static const char *const OTHERS[] = { "AL", "CL", "CY", "TR", "TR0", "TR8", "TR11" };
    for (size_t i = 0; i < sizeof OTHERS / sizeof OTHERS[0]; i++) CHECK(!track_kit_is_circuit(OTHERS[i]));
}

static void test_a_circuits_bases(void)
{
    ProvenanceBase base[PROVENANCE_TRACK_BASES_MAX];
    const int n = provenance_track_bases("MYROAD", "TR3", 3, base);
    CHECK(n > 0 && n <= TRACK_KIT_PART_COUNT);
    for (int i = 0; i < n; i++) {
        CHECK(strstr(base[i].path, "MYROAD1") != NULL);
        CHECK(strstr(base[i].cd_path, "TR3") != NULL && strstr(base[i].cd_path, "TR31") == NULL);
    }
    CHECK(strcmp(base[0].cd_path, "SIMDATA/MISC/TR3.TRI") == 0);
}

/* TR1's rally road is TR5: a clone's stage 2 is patched over TR5's files */
static void test_the_rally_roads_bases(void)
{
    ProvenanceBase base[PROVENANCE_TRACK_BASES_MAX];
    const int n = provenance_track_bases("MYROAD", "TR1", 1, base);
    int rally = 0;
    for (int i = 0; i < n; i++) {
        if (strstr(base[i].path, "MYROAD2") == NULL) continue;
        rally++;
        CHECK(strstr(base[i].cd_path, "TR5") != NULL);
    }
    CHECK(rally > 0 && rally == n - rally);
}

int main(void)
{
    test_the_rally_roads_bases();
    test_the_lap_sets_are_the_games();
    test_a_circuits_bases();
    return TEST_REPORT();
}
