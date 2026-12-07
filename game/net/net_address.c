/* port: see net_address.h */
#include "game/net/net_address.h"

#include "game/net/net_invite.h"
#include "monocypher.h"

#include <stdio.h>

static int is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/* A decimal number of at most `digits` digits and no leading zero (a lone 0 is fine), up to `max`.
 * Advances *i past it; returns -1 when it is not one. */
static long number(const char *t, size_t n, size_t *i, int digits, long max)
{
    size_t start = *i;
    long v = 0;
    while (*i < n && t[*i] >= '0' && t[*i] <= '9') {
        if ((int)(*i - start) >= digits) return -1;
        v = v * 10 + (t[*i] - '0');
        (*i)++;
    }
    if (*i == start) return -1;
    if (t[start] == '0' && *i - start > 1) return -1;
    return v > max ? -1 : v;
}

int net_address_parse(const char *text, size_t n, char out[NET_ADDRESS_TEXT])
{
    if (!out) return 0;
    out[0] = 0;
    if (!text || n > NET_ADDRESS_MAX_TEXT) return 0;
    while (n > 0 && is_space(text[0])) text++, n--;
    while (n > 0 && is_space(text[n - 1])) n--;

    size_t i = 0;
    long part[4];
    for (int k = 0; k < 4; k++) {
        if (k > 0) {
            if (i >= n || text[i] != '.') return 0;
            i++;
        }
        part[k] = number(text, n, &i, 3, 255);
        if (part[k] < 0) return 0;
    }
    if (part[0] == 0 || part[0] >= 224) return 0;

    long port = NET_ADDRESS_PORT;
    if (i < n && text[i] != '#') {
        if (text[i] != ':') return 0;
        i++;
        port = number(text, n, &i, 5, 65535);
        if (port < 1) return 0;
    }
    uint8_t key[NET_INVITE_BYTES];
    char key_text[NET_INVITE_TEXT + 1];
    const int keyed = i < n && text[i] == '#';
    if (keyed) {   /* the invite line: the key follows the address */
        if (!net_invite_parse(key, text + i + 1, n - i - 1)) { crypto_wipe(key, sizeof key); return 0; }
        net_invite_format(key_text, key);
        i = n;
    }
    if (i != n) return 0;

    if (keyed) snprintf(out, NET_ADDRESS_TEXT, "%ld.%ld.%ld.%ld:%ld#%s", part[0], part[1], part[2], part[3], port, key_text);
    else snprintf(out, NET_ADDRESS_TEXT, "%ld.%ld.%ld.%ld:%ld", part[0], part[1], part[2], part[3], port);
    crypto_wipe(key, sizeof key);   /* the key lives on only in the caller's line */
    crypto_wipe(key_text, sizeof key_text);
    return 1;
}

int net_address_is(const char *line, const uint8_t address[6])
{
    unsigned ip[4], port;
    int end = 0;
    if (line == NULL || sscanf(line, "%3u.%3u.%3u.%3u:%5u%n", &ip[0], &ip[1], &ip[2], &ip[3], &port, &end) != 5) return 0;
    if (line[end] != '\0' && line[end] != '#') return 0;
    return ip[0] == address[0] && ip[1] == address[1] && ip[2] == address[2] && ip[3] == address[3] && port == ((unsigned)address[4] << 8 | address[5]);
}
