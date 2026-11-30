/* What game/frontend/link_rules.c takes from the executable, for a test that links it alone: no menus' race, a blank config.dat, no edition's files. */
#include "game/frontend/config.h"
#include "game/platform/platform.h"
#include "game/viewer/drive_session.h"

TrackViewerMenus drive_menus;
int drive_menus_on;

ConfigDat *config_current(void)
{
    static ConfigDat blank;
    return &blank;
}

uint8_t *platform_user_read_file_at(const char *rel, size_t *size) { return (void)rel, (void)size, NULL; }
