/* The Multiplayer screen's words (net_texts.h). */
#include "game/frontend/net_texts.h"

#include "game/net/net_protocol.h"

#include "game/race/race_net_session.h"

#include <stdio.h>
#include <string.h>

/* English, German; the three named ones as printf formats with one %s. The internet race's words (INVITE_PORT on) are
 * English in both columns until the game's translation is taken up as a whole. */
static const char *const TEXTS[NET_TEXT_COUNT][2] = {
    [NET_TEXT_TITLE] = { "Multiplayer", "Mehrspieler" },
    [NET_TEXT_HOST] = { "Host a race", "Rennen er\x94" "ffnen" },
    [NET_TEXT_HOST_SUB] = { "You choose the track", "Du w\x84" "hlst die Strecke" },
    [NET_TEXT_JOIN] = { "Join a race", "Rennen beitreten" },
    [NET_TEXT_JOIN_SUB] = { "Then pick your car", "Dann Wagen w\x84" "hlen" },
    [NET_TEXT_WATCH] = { "Watch a race", "Zuschauen" },
    [NET_TEXT_WATCH_SUB] = { "Without a car", "Ohne eigenen Wagen" },
    [NET_TEXT_SEARCHING] = { "Searching...", "Suche..." },
    [NET_TEXT_NO_RACES] = { "No races", "Keine Rennen" },
    [NET_TEXT_OPEN] = { "Race open. Others can join now.", "Rennen offen. Andere k\x94nnen beitreten." },
    [NET_TEXT_HOST_FAILED] = { "Could not open the race.", "Rennen konnte nicht er\x94" "ffnet werden." },
    [NET_TEXT_NO_NETWORK] = { "Network not available.", "Netzwerk nicht verf\x81gbar." },
    [NET_TEXT_JOINING] = { "Joining %s's race...", "Verbinde mit %ss Rennen..." },
    [NET_TEXT_JOINED] = { "Joined %s's race.", "%ss Rennen beigetreten." },
    [NET_TEXT_NO_ANSWER] = { "%s's race did not answer.", "%ss Rennen antwortet nicht." },
    [NET_TEXT_FULL] = { "Race full. Watch it?", "Rennen voll. Zuschauen?" },
    [NET_TEXT_NO_ROOM] = { "No room to watch this race.", "Kein Platz zum Zuschauen." },
    [NET_TEXT_OTHER_VERSION] = { "Different version", "Andere Version" },
    [NET_TEXT_UPDATE_LATEST] = { "Update to the latest.", "Neueste Version laden." },
    [NET_TEXT_TURNED_AWAY] = { "Other version: not let in.", "Andere Version abgewiesen." },
    [NET_TEXT_YOU_LEFT] = { "You left the race.", "Du hast das Rennen verlassen." },
    [NET_TEXT_HOST_CLOSED] = { "The host closed the game.", "Der Gastgeber hat das Spiel beendet." },
    [NET_TEXT_HOST_LOST] = { "Connection to the host lost.", "Verbindung zum Gastgeber verloren." },
    [NET_TEXT_OTHER_LEFT] = { "%s left the race.", "%s hat das Rennen verlassen." },
    [NET_TEXT_OTHER_LOST] = { "%s: connection lost.", "%s: Verbindung verloren." },
    [NET_TEXT_OTHER_LEFT_OPEN] = { "%s left. Others can join.", "%s ist gegangen. Beitritt offen." },
    [NET_TEXT_ADDRESS] = { "Connect to IP...", "Mit IP verbinden..." },
    [NET_TEXT_LIST_TITLE] = { "Races in your LAN", "Rennen in deinem LAN" },
    [NET_TEXT_ADDRESS_TITLE] = { "Join by address", "Per Adresse beitreten" },
    [NET_TEXT_NOT_ADDRESS] = { "Not an address: use IP or IP:PORT.", "Keine Adresse: IP oder IP:PORT." },
    [NET_TEXT_NO_CLIPBOARD] = { "No clipboard here.", "Keine Zwischenablage." },
    [NET_TEXT_CONNECTION_TYPE] = { "CONNECTION TYPE", NULL },
    [NET_TEXT_LAN] = { "LAN", NULL },
    [NET_TEXT_INTERNET] = { "INTERNET", NULL },
    [NET_TEXT_HOST_IP] = { "HOST IP", NULL },
    [NET_TEXT_PORT] = { "PORT", NULL },
    [NET_TEXT_KEY] = { "KEY", NULL },
    [NET_TEXT_SEARCH_RACES] = { "SEARCH RACES", NULL },
    [NET_TEXT_CONNECT] = { "CONNECT", NULL },
    [NET_TEXT_NOT_IP] = { "Invalid IP. Example: 192.168.1.94", NULL },
    [NET_TEXT_NOT_PORT] = { "Invalid port. Use: 1 to 65535.", NULL },
    [NET_TEXT_NOT_KEY] = { "Not a key: 16 letters and digits.", NULL },
    [NET_TEXT_TYPE_IP] = { "Type the host's IP first.", NULL },
    [NET_TEXT_CONNECTING] = { "Connecting...", NULL },
    [NET_TEXT_NOT_THERE] = { "No race at that address.", NULL },
    [NET_TEXT_NOT_THERE_CHECK] = { "Check the IP, the port, the key.", NULL },
    [NET_TEXT_HOST_RACE] = { "HOST RACE", NULL },
    [NET_TEXT_NOT_HOST_PORT] = { "Invalid port. Use: 1024 to 65535.", NULL },
    [NET_TEXT_FORWARD] = { "On your router, forward", NULL },
    [NET_TEXT_FORWARD_TO] = { "to HOST IP.", NULL },   /* after "UDP" and the port: "UDP 9496 to HOST IP." */
    [NET_TEXT_PUBLIC_IP] = { "Friends need your public", NULL },
    [NET_TEXT_PUBLIC_IP_WHERE] = { "IP: your router shows it.", NULL },
    [NET_TEXT_INVITE_PORT] = { "Port:", "Port:" },
    [NET_TEXT_INVITE_KEY] = { "Key:", "Key:" },
    [NET_TEXT_INVITE_COPIED] = { "Invitation copied to the clipboard.", "Invitation copied to the clipboard." },
    [NET_TEXT_INVITE_SEND] = { "The IP is your LAN one.\nFriends outside it use your public IP.", "The IP is your LAN one.\nFriends outside it use your public IP." },
    [NET_TEXT_INVITE_BUTTON] = { "INVITE...", "INVITE..." },
};

const char *net_text_of(NetText id, int german)
{
    if (id >= NET_TEXT_COUNT) return "";
    return TEXTS[id][german != 0] != NULL ? TEXTS[id][german != 0] : TEXTS[id][0];   /* port: no German yet: the English */
}

void net_text_named(NetText id, int german, const char *name, char *out, size_t size)
{
    switch (id) {
    case NET_TEXT_JOINING: snprintf(out, size, german ? "Verbinde mit %ss Rennen..." : "Joining %s's race...", name); break;
    case NET_TEXT_JOINED: snprintf(out, size, german ? "%ss Rennen beigetreten." : "Joined %s's race.", name); break;
    case NET_TEXT_NO_ANSWER: snprintf(out, size, german ? "%ss Rennen antwortet nicht." : "%s's race did not answer.", name); break;
    case NET_TEXT_OTHER_LEFT: snprintf(out, size, german ? "%s hat das Rennen verlassen." : "%s left the race.", name); break;
    case NET_TEXT_OTHER_LOST: snprintf(out, size, german ? "%s: Verbindung verloren." : "%s: connection lost.", name); break;
    case NET_TEXT_OTHER_LEFT_OPEN: snprintf(out, size, german ? "%s ist gegangen. Beitritt offen." : "%s left. Others can join.", name); break;
    default: snprintf(out, size, "%s", net_text_of(id, german)); break;
    }
}

int net_check_lines(int german, NetPlatform platform, const char *version, const char *address, char lines[NET_CHECK_LINES][NET_CHECK_TEXT])
{
    const int de = german != 0;
    int n = 0;
    snprintf(lines[n++], NET_CHECK_TEXT, "%s", de ? "Nichts gefunden:" : "None found:");
    snprintf(lines[n++], NET_CHECK_TEXT, "%s", de ? "Rennen er\x94" "ffnet?" : "Is a race open?");
    snprintf(lines[n++], NET_CHECK_TEXT, "%s", de ? "Selbes Netzwerk?" : "Same network?");
    snprintf(lines[n++], NET_CHECK_TEXT, "%s", de ? "Kein G\x84ste-WLAN?" : "No guest Wi-Fi?");
    snprintf(lines[n++], NET_CHECK_TEXT, "%s: %d", de ? "Netzwerkversion" : "Network version", NET_PROTOCOL);
    if (platform == NET_ON_MAC) snprintf(lines[n++], NET_CHECK_TEXT, "%s", de ? "Lokales Netzwerk?" : "Local Network on?");
    if (platform == NET_ON_WINDOWS) snprintf(lines[n++], NET_CHECK_TEXT, "%s", de ? "Windows: privates Netzwerk?" : "Windows: private network?");
    snprintf(lines[n++], NET_CHECK_TEXT, "%s: %s", de ? "Spielversion" : "Game Version", version);   /* informative: the versions need not match */
    if (address[0] != '\0') {
        snprintf(lines[n++], NET_CHECK_TEXT, "%s", de ? "Deine Adresse" : "Your address");
        snprintf(lines[n++], NET_CHECK_TEXT, "%s", de ? "in diesem Netzwerk:" : "on this network:");
        snprintf(lines[n++], NET_CHECK_TEXT, "%s", address);
    }
    return n;
}

const char *net_text_banner(uint32_t at, const char *name, char *out, size_t size)
{
    static const struct { uint32_t en, de; NetText id; int named; } OWN[] = {
        { RACE_NET_CREATED, RACE_NET_CREATED_G, NET_TEXT_OPEN, 0 },
        { RACE_NET_CREATE_FAILED, RACE_NET_CREATE_FAILED_G, NET_TEXT_HOST_FAILED, 0 },
        { RACE_NET_CONNECTING, RACE_NET_CONNECTING_G, NET_TEXT_JOINING, 1 },
        { RACE_NET_CONNECTED, RACE_NET_CONNECTED_G, NET_TEXT_JOINED, 1 },
        { RACE_NET_CONNECT_FAILED, RACE_NET_CONNECT_FAILED_G, NET_TEXT_NO_ANSWER, 1 },
        { RACE_NET_LINK_FAILED, RACE_NET_LINK_FAILED_G, NET_TEXT_NO_ANSWER, 1 },
    };
    for (size_t i = 0; i < sizeof OWN / sizeof OWN[0]; i++) {
        if (at != OWN[i].en && at != OWN[i].de) continue;
        if (OWN[i].named && name[0] == '\0') return NULL;
        net_text_named(OWN[i].id, at == OWN[i].de, name, out, size);
        return out;
    }
    return NULL;
}

size_t net_text_fit(const char *text, int max_w, NetTextWidth width, void *ctx)
{
    const size_t len = strlen(text);
    if (width(ctx, text, len) <= max_w) return len;
    size_t best = 0;
    for (size_t i = 0; i < len; i++)
        if (text[i] == ' ' && i > 0) {
            if (width(ctx, text, i) > max_w) break;
            best = i;
        }
    if (best != 0) return best;
    const char *const space = strchr(text, ' ');
    return space != NULL ? (size_t)(space - text) : len;
}
