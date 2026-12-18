#include "game/race/single_rival.h"

int single_rival_car(int from_menus, int menu_pick)
{
    /* port: the Warrior (11) too, when the menus offer it (the Warrior Rival Car switch): every computer car races it */
    return from_menus && ((menu_pick >= 0 && menu_pick <= SINGLE_RIVAL_FIELD) || menu_pick == 11) ? menu_pick : SINGLE_RIVAL_FIELD;
}
