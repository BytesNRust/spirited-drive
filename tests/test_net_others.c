/* The notices about the other players of a link race (net_others.h): who left or was lost, told once, each in its words. */
#include "tests/test.h"

#include "game/frontend/net_others.h"

#include <string.h>

static char said[NET_OTHERS_TEXT];

int main(void)
{
    net_others_forget();
    CHECK_EQ_INT(net_others_count(), 0);

    net_others_note("Ann", NET_OTHER_LEFT);
    net_others_note("Bob", NET_OTHER_LOST);
    net_others_note("Ann", NET_OTHER_LEFT);   /* the same machine twice (its seat and its link) */
    CHECK_EQ_INT(net_others_count(), 2);

    net_others_text(0, 0, 0, said, sizeof said);
    CHECK(strcmp(said, "Ann left the race.") == 0);
    net_others_text(1, 0, 0, said, sizeof said);
    CHECK(strcmp(said, "Bob: connection lost.") == 0);
    net_others_text(0, 1, 0, said, sizeof said);
    CHECK(strcmp(said, "Ann hat das Rennen verlassen.") == 0);
    net_others_text(1, 1, 0, said, sizeof said);
    CHECK(strcmp(said, "Bob: Verbindung verloren.") == 0);

    /* the host left alone, its game open again: "Others can join." for one who left, the connection lost for one who did not say goodbye */
    net_others_text(0, 0, 1, said, sizeof said);
    CHECK(strcmp(said, "Ann left. Others can join.") == 0);
    net_others_text(0, 1, 1, said, sizeof said);
    CHECK(strcmp(said, "Ann ist gegangen. Beitritt offen.") == 0);
    net_others_text(1, 0, 1, said, sizeof said);
    CHECK(strcmp(said, "Bob: connection lost.") == 0);

    net_others_text(0, 0, 0, said, 8);   /* cut to the room it has */
    CHECK_EQ_INT((int)strlen(said), 7);

    net_others_drop(0);   /* told: not again */
    CHECK_EQ_INT(net_others_count(), 1);
    net_others_text(0, 0, 0, said, sizeof said);
    CHECK(strcmp(said, "Bob: connection lost.") == 0);

    for (int i = 0; i < 20; i++) {   /* more than it keeps: the first ones stay */
        char name[8];
        name[0] = 'P', name[1] = (char)('a' + i), name[2] = 0;
        net_others_note(name, NET_OTHER_LEFT);
    }
    CHECK(net_others_count() <= NET_OTHERS_MOST);
    net_others_forget();
    CHECK_EQ_INT(net_others_count(), 0);
    net_others_note("", NET_OTHER_LEFT);   /* no name: nothing to say */
    CHECK_EQ_INT(net_others_count(), 0);
    return TEST_REPORT();
}
