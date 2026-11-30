/* port (net_setup.h): a link game's SETUP panel from Control Central's car card, with the link served while it is up. The session's mode is
 * the one in force: a guest plays in its host's. */
#include "game/frontend/central_glue_private.h"

#include "game/frontend/net_setup.h"
#include "game/race/lobby_rules.h"

/* once a frame while the panel is up: Control Central's own service of the link, a redraw it had asked for kept for it */
static int serve_link(void *ctx)
{
    (void)ctx;
    const int16_t asked = menu_words.redraw;
    cg_net_service(NULL);
    if (menu_words.redraw == 0) menu_words.redraw = asked;
    const int host = menu_words.mode_menu != 0;
    const int leave = net_setup_must_close(menu_words.link_lost != 0 || menu_words.link_game == 0, host, !host && link_start_waiting());
    if (leave) port_log("mark:net_setup=taken\n");
    return leave;
}

int32_t cg_net_setup(void *ctx, int car, const uint8_t palette[768])
{
    (void)ctx;
    if (!net_setup_offered(menu_words.link_game != 0, link_view_only() != 0, port_settings_profile() == PROFILE_RESTOMOD, car)) return 0;
    const SessionRules *host_rules = menu_words.mode_menu == 0 ? lobby_rules_get() : NULL;
    const SetupPanelLink link = { serve_link, NULL, host_rules != NULL && !host_rules->liveries };
    port_log("mark:net_setup=open\n");
    glue_setup_panel(car, palette, &link);
    return 1;
}
