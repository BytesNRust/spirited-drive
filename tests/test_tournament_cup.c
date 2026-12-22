/* A tournament of the port's own on the menus' game state (game/frontend/tournament_cup.h): the state takes its progress and goes back. */
#include "game/frontend/tournament_cup.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

static int16_t at(const uint8_t *s, int off) { return (int16_t)(s[off] | s[off + 1] << 8); }

int main(void)
{
    static uint8_t state[GAME_STATE_SIZE], kept[GAME_STATE_SIZE], before[GAME_STATE_SIZE];
    for (int i = 0; i < GAME_STATE_SIZE; i++) state[i] = (uint8_t)(i * 7 + 1);
    memcpy(before, state, sizeof state);

    TournamentProgress p = { .done = 2, .car = 4, .points = { 35, 15, 0, 12, 0, 0, 0, 260 } };
    snprintf(p.track[0], sizeof p.track[0], "rusty");
    snprintf(p.track[1], sizeof p.track[1], "coastal");

    tournament_cup_enter(state, kept, &p);
    for (int i = 0; i < 8; i++) CHECK_EQ_INT(at(state, 0x570 + 2 * i), p.points[i]);
    static const int run[9] = { 0, 1, 0, 1, 0, 0, 0, 0, 0 };   /* by the menus' track: coastal 1, rusty 3 */
    for (int t = 0; t < 9; t++) CHECK_EQ_INT(at(state, 0x592 + 2 * t), run[t]);
    for (int i = 0; i < 9; i++) CHECK_EQ_INT(at(state, 0x580 + 2 * i), 0);
    memset(state, 0, sizeof state);
    tournament_cup_leave(state, kept);
    CHECK(memcmp(state, before, sizeof state) == 0);

    TournamentIni t = { .races = 3 };
    p.best = 2;
    tournament_cup_next_round(&p, &t);
    CHECK_EQ_INT(p.done, 2);   /* still under way */
    p.done = 3;
    tournament_cup_next_round(&p, &t);
    CHECK_EQ_INT(p.done, 0);
    CHECK_EQ_INT(p.points[0], 0);
    CHECK_EQ_INT(p.car, -1);
    CHECK_EQ_INT(p.best, 2);
    return TEST_REPORT();
}
