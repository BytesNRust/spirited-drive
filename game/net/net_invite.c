/* port: the invite key's text (see net_invite.h). */
#include "game/net/net_invite.h"

#include <stdio.h>
#include <string.h>

#define SYMBOLS 16 /* 80 bits / 5 */

static const char alphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

static void wipe(uint8_t *p, size_t n)
{
    volatile uint8_t *v = p; /* not optimised away: the key must not stay in a buffer the caller is done with */
    while (n--)
        *v++ = 0;
}

/* the value of one symbol, or -1 */
static int symbol_value(char c)
{
    if (c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 'A');
    if (c == 'O')
        return 0;
    if (c == 'I' || c == 'L')
        return 1;
    const char *at = (c != 0) ? strchr(alphabet, c) : NULL;
    return at ? (int)(at - alphabet) : -1;
}

void net_invite_line(char out[NET_INVITE_LINE + 1], const uint8_t ip[4], uint16_t port, const uint8_t key[NET_INVITE_BYTES])
{
    char text[NET_INVITE_TEXT + 1];
    net_invite_format(text, key);
    snprintf(out, NET_INVITE_LINE + 1, "%u.%u.%u.%u:%u#%s", (unsigned)ip[0], (unsigned)ip[1], (unsigned)ip[2], (unsigned)ip[3], (unsigned)port, text);
    wipe((uint8_t *)text, sizeof text);
}

void net_invite_format(char out[NET_INVITE_TEXT + 1], const uint8_t key[NET_INVITE_BYTES])
{
    int o = 0;
    for (int i = 0; i < SYMBOLS; i++) {
        const int bit = i * 5; /* the first bit of this symbol, from the top */
        const int byte = bit / 8, shift = bit % 8;
        unsigned two = (unsigned)key[byte] << 8;
        if (byte + 1 < NET_INVITE_BYTES)
            two |= key[byte + 1];
        if (i > 0 && i % 4 == 0)
            out[o++] = '-';
        out[o++] = alphabet[(two >> (11 - shift)) & 31u];
    }
    out[o] = 0;
}

int net_invite_parse(uint8_t key[NET_INVITE_BYTES], const char *text, size_t n)
{
    uint8_t got[NET_INVITE_BYTES] = { 0 };
    int count = 0;
    int ok = 1;
    for (size_t i = 0; i < n && ok; i++) {
        if (text[i] == '-' || text[i] == ' ')
            continue;
        const int v = symbol_value(text[i]);
        if (v < 0 || count >= SYMBOLS) {
            ok = 0;
            break;
        }
        const int bit = count * 5;
        const int byte = bit / 8, shift = bit % 8;
        const unsigned two = (unsigned)v << (11 - shift);
        got[byte] = (uint8_t)(got[byte] | (two >> 8));
        if (byte + 1 < NET_INVITE_BYTES)
            got[byte + 1] = (uint8_t)(got[byte + 1] | (two & 0xFFu));
        count++;
    }
    if (!ok || count != SYMBOLS) {
        wipe(got, sizeof got);
        wipe(key, NET_INVITE_BYTES);
        return 0;
    }
    memcpy(key, got, sizeof got);
    wipe(got, sizeof got);
    return 1;
}

int net_invite_split(const char *line, size_t n, size_t *address_n, uint8_t key[NET_INVITE_BYTES])
{
    size_t at = 0;
    while (at < n && line[at] != '#')
        at++;
    *address_n = at;
    if (at == n)
        return 0;
    return net_invite_parse(key, line + at + 1, n - at - 1) ? 1 : -1;
}
