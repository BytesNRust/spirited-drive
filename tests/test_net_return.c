/* Why a guest is back from a link game (game/frontend/net_return.c): its own quit from the pause menu, the host's goodbye, or the link
 * gone without one. Told once, and only for a game it had joined. */
#include "game/frontend/net_return.h"
#include "game/net/net_server.h"
#include "test.h"

#include <string.h>

static void test_each_reason(void)
{
    net_return_guest();
    net_return_quit();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_LEFT);

    net_return_guest();
    CHECK_EQ_INT(net_return_decide(NET_BYE), NET_RETURN_HOST_CLOSED);

    net_return_guest();
    net_return_lost();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_HOST_LOST);

    net_return_guest();   /* the goodbye came and then the link went: the host said it */
    net_return_lost();
    CHECK_EQ_INT(net_return_decide(NET_BYE), NET_RETURN_HOST_CLOSED);

    net_return_guest();   /* kicked from the lobby: one level up, to Multiplayer, with nothing said (it was Game Mode) */
    net_return_lost();
    CHECK_EQ_INT(net_return_decide(NET_KILL), NET_RETURN_KICKED);
}

/* leaving a link game on purpose from Control Central (Esc and Yes), as the host or as a guest: Multiplayer, nothing said */
static void test_left_from_central(void)
{
    net_return_forget();   /* a host */
    net_return_left();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_EXIT);
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_NONE);   /* once */

    net_return_guest();
    net_return_left();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_EXIT);

    net_return_guest();   /* one's own leaving is not the host's closing: the links it closes say nothing */
    net_return_left();
    net_return_leaving(1);
    net_return_lost();
    net_return_leaving(0);
    CHECK_EQ_INT(net_return_decide(NET_BYE), NET_RETURN_EXIT);

    net_return_forget();   /* a new game forgets it */
    net_return_left();
    net_return_forget();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_NONE);

    CHECK(net_return_silent(NET_RETURN_EXIT) && net_return_silent(NET_RETURN_KICKED));
    CHECK(!net_return_silent(NET_RETURN_LEFT) && !net_return_silent(NET_RETURN_HOST_CLOSED) && !net_return_silent(NET_RETURN_HOST_LOST));
}

static void test_told_once(void)
{
    net_return_forget();
    net_return_quit();
    net_return_lost();
    CHECK_EQ_INT(net_return_decide(NET_BYE), NET_RETURN_NONE);   /* not a guest: the host, or racing alone */

    net_return_guest();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_NONE);   /* nothing happened yet */
    net_return_lost();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_HOST_LOST);
    CHECK_EQ_INT(net_return_decide(NET_BYE), NET_RETURN_NONE);
    CHECK_EQ_INT(net_return_notice(), NET_RETURN_HOST_LOST);
    CHECK_EQ_INT(net_return_notice(), NET_RETURN_NONE);
}

/* a second game after a notice: its own way back is told too (the screen that said the first one took the join) */
static void test_second_game(void)
{
    net_return_guest();
    net_return_lost();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_HOST_LOST);
    net_return_guest();   /* joined again from the screen that said it */
    net_return_drop_pending();   /* what the front end does when that screen returns */
    net_return_quit();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_LEFT);
    net_return_guest();   /* the screen did not come up: nothing said later */
    net_return_lost();
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_HOST_LOST);
    net_return_drop_pending();
    CHECK_EQ_INT(net_return_notice(), NET_RETURN_NONE);
}

/* the links closed by one's own leaving are not the host's doing */
static void test_own_closing(void)
{
    net_return_guest();
    net_return_leaving(1);
    net_return_lost();
    net_return_leaving(0);
    CHECK_EQ_INT(net_return_decide(0), NET_RETURN_NONE);
}

static void test_words(void)
{
    CHECK(strcmp(net_text_of(net_return_text(NET_RETURN_LEFT), 0), "You left the race.") == 0);
    CHECK(strcmp(net_text_of(net_return_text(NET_RETURN_HOST_CLOSED), 0), "The host closed the game.") == 0);
    CHECK(strcmp(net_text_of(net_return_text(NET_RETURN_HOST_LOST), 0), "Connection to the host lost.") == 0);
    CHECK(strcmp(net_text_of(net_return_text(NET_RETURN_LEFT), 1), "Du hast das Rennen verlassen.") == 0);
    CHECK(strcmp(net_text_of(net_return_text(NET_RETURN_HOST_CLOSED), 1), "Der Gastgeber hat das Spiel beendet.") == 0);
    CHECK(strcmp(net_text_of(net_return_text(NET_RETURN_HOST_LOST), 1), "Verbindung zum Gastgeber verloren.") == 0);
}

int main(void)
{
    test_each_reason();
    test_left_from_central();
    test_told_once();
    test_second_game();
    test_own_closing();
    test_words();
    return TEST_REPORT();
}
