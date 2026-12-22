/* port: see tournament_cup.h. */
#include "game/frontend/tournament_cup.h"

#include "formats/stock_content.h"

#include <string.h>

/* the game state's shorts: the standings (8), the wins by track (9) and the races run by track (9), as tournament_new clears them */
enum { STANDINGS_AT = 0x570, WINS_AT = 0x580, RACES_AT = 0x592, TRACKS = 9 };

static void p16(uint8_t *p, int v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

void tournament_cup_enter(uint8_t state[GAME_STATE_SIZE], uint8_t kept[GAME_STATE_SIZE], const TournamentProgress *p)
{
    memcpy(kept, state, GAME_STATE_SIZE);
    for (int i = 0; i < TOURNAMENT_RACERS; i++) p16(state + STANDINGS_AT + 2 * i, p->points[i]);
    memset(state + WINS_AT, 0, 2 * TRACKS);
    memset(state + RACES_AT, 0, 2 * TRACKS);
    for (int i = 0; i < p->done; i++) {
        const int track = stock_track_of_id(p->track[i]);
        if (track >= 0 && track < TRACKS) p16(state + RACES_AT + 2 * track, 1);
    }
}

void tournament_cup_leave(uint8_t state[GAME_STATE_SIZE], const uint8_t kept[GAME_STATE_SIZE]) { memcpy(state, kept, GAME_STATE_SIZE); }

void tournament_cup_next_round(TournamentProgress *p, const TournamentIni *t)
{
    if (p->done >= t->races) tournament_progress_restart(p);
}
