/* port (online): link_mode.h in the menus: when the guest's mode follows the host's, the window and the screen follow it, and the notice is shown. */
#include "game/frontend/link_mode_glue.h"

#include "game/frontend/link_mode.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/frontend/menu_glue_private.h"
#include "game/race/lobby_rules.h"
#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/sys/resource.h"

enum {
    NOTICE_TICKS = 400,   /* 4 s of the 100 Hz clock; a key ends it sooner, as the other banners */
    RULES_TICKS = 100     /* the longest Control Central waits to open for a host's rules (an older host sends none) */
};

static int guest(void) { return menu_words.link_game != 0 && menu_words.mode_menu == 0 && menu_words.link_lost == 0; }

/* the window and the screen after the mode in use changed from `was`'s */
static void follow_screen(const PortSettings *was)
{
    menu_glue_window_follows(was);
    menu_words.redraw = 1;
}

void link_mode_tell(void)
{
    char text[96];
    if (!link_mode_notice(resource_german(), text, sizeof text)) return;
    char one[sizeof text];
    message_banner_one_line(text, one, sizeof one);
    port_log("mark:notice=%s\n", one);   /* port: a walk waits on it */
    glue_banner_wait(NULL, text, NOTICE_TICKS);
    menu_words.redraw = 1;
}

static void follow_lobby(void)
{
    if (!guest()) return;   /* a lost game keeps its mode until it is closed: its banner is shown in it */
    const PortSettings was = port_settings_load();
    if (link_mode_follow(1, lobby_rules_get())) follow_screen(&was);
}

void link_mode_lobby(void)
{
    follow_lobby();
    if (guest()) link_mode_tell();
}

void link_mode_entering(void)
{
    if (!guest()) return;
    const int32_t until = link_clock() + RULES_TICKS;   /* they were sent on joining: the first reads of the network bring them */
    while (guest() && lobby_rules_get() == NULL && link_clock() < until) link_service();
    follow_lobby();   /* no notice yet: the screen is faded out here, it is told over Control Central */
}

void link_mode_race_starts(const SessionRules *rules)
{
    if (!guest() || lobby_rules_get() != NULL) return;
    const PortSettings was = port_settings_load();
    if (link_mode_race(rules)) follow_screen(&was);
}

void link_mode_banner_lost(void)
{
    if (guest()) return;   /* "Verbindung abgebrochen" is also an aborted start's: the game goes on, and so does its mode */
    link_mode_left();
    link_mode_tell();
}

void link_mode_left(void)
{
    const PortSettings was = port_settings_load();
    if (link_mode_leave()) follow_screen(&was);
}
