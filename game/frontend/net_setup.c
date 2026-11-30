#include "game/frontend/net_setup.h"

#include "game/frontend/showcase.h"

int net_setup_offered(int link, int watching, int restomod, int car)
{
    return link != 0 && watching == 0 && restomod != 0 && car >= 0 && car < SHOWCASE_CARS;
}

int net_setup_must_close(int link_lost, int host, int start_waiting) { return link_lost != 0 || (host == 0 && start_waiting != 0); }
