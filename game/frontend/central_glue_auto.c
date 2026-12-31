/* port (BYTES-728): Restomod's '96 Tournament kept by itself, hidden until its mode is shown (TNFS_SERIES). A copy of the game state, as a saved game is,
 * in a file the saved games' list does not offer: written after each of its races and on leaving Control Central, removed once it is quit or all run, read
 * whenever Control Central comes up with none under way (the original starts a new one there). Only the race setup of the copy comes back: the gearbox, anti-lock, speech and controls stay as the player has them now. */
#include "game/frontend/central_glue_private.h"

#include "game/frontend/save_files.h"
#include "game/frontend/tournament_variants.h"

#include <stdlib.h>
#include <string.h>

#define AUTO_FILE "tournament96.aut"

/* the game state's setup block, and where it goes in config.dat's image (as game_list.c's load puts it) */
enum { SETUP_AT = 0x4a8, SETUP_IN_CONFIG = 9, SETUP_BYTES = 0xac, LOST_VEGAS_AT = 0x56e, WON_AT = 0x592, WON_EXTRA_AT = 0x5a2, WON = 8 };

static int offered(void)
{
    return getenv("TNFS_SERIES") != NULL && port_settings_profile() == PROFILE_RESTOMOD && menu_words.link_game == 0;
}

/* every race of it run (load_save2.c's all_run): nothing left to come back to */
static int all_run(void)
{
    int16_t won[WON], extra;
    memcpy(won, cg_game_state + WON_AT, sizeof won), memcpy(&extra, cg_game_state + WON_EXTRA_AT, sizeof extra);
    int sum = 0;
    for (int i = 0; i < WON; i++) sum += won[i];
    return cg_g.lost_vegas ? sum + extra == WON + 1 : sum == WON;
}

void cg_auto_drop(void)
{
    if (!offered() || !save_files_exists(AUTO_FILE)) return;
    save_files_remove(AUTO_FILE);
    tournament_variants_remove(AUTO_FILE);
    port_log("mark:tournament96=removed\n");
}

void cg_auto_sync(void)
{
    if (!offered() || !cg_g.tournament || cg_g.race_type != RACE_TOURNAMENT) return;
    if (all_run()) {
        cg_auto_drop();
        return;
    }
    if (!game_file_save(AUTO_FILE, cg_game_state, &save_files_ops)) {
        port_log("tournament: its copy was not saved\n");
        return;
    }
    if (variant_switches_on()) tournament_variants_save(AUTO_FILE);
    else tournament_variants_remove(AUTO_FILE);
    port_log("mark:tournament96=saved\n");
}

void cg_auto_restore(void)
{
    if (!offered() || cg_g.tournament || !save_files_exists(AUTO_FILE)) return;
    game_file_load(AUTO_FILE, cg_game_state, &save_files_ops);
    tournament_variants_load(AUTO_FILE);
    static ConfigDat kept;
    kept = *config_current();
    memcpy(kept.image + SETUP_IN_CONFIG, cg_game_state + SETUP_AT, SETUP_BYTES);
    RaceSettings s;
    if (config_dat_get_race(&kept, &s)) {
        s.race_type = RACE_TOURNAMENT;
        config_dat_set_race(config_current(), &s);
    }
    cg_g.lost_vegas = (int16_t)(cg_game_state[LOST_VEGAS_AT] | cg_game_state[LOST_VEGAS_AT + 1] << 8);
    cg_g.tournament = 1;
    cg_races_from_state();
    /* a tournament under way keeps Control Central on its own stop: the other one is reached by quitting it */
    PortSettings saved = port_settings_load();
    if (saved.series_mode != 0) {
        saved.series_mode = 0;
        if (!port_settings_save(&saved)) port_log("tournament: port.cfg could not be saved\n");
    }
    port_log("mark:tournament96=restored\n");
}
