/* port: see join_form.h */
#include "game/frontend/join_form.h"

#include "game/frontend/net_address_saved.h"
#include "game/net/net_invite.h"
#include "game/platform/platform.h"
#include "monocypher.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const unsigned default_port[2] = { JOIN_LAN_PORT, JOIN_INTERNET_PORT };

void join_form_init(JoinForm *f)
{
    memset(f, 0, sizeof *f);
    f->type = JOIN_LAN;
}

void join_form_clear(JoinForm *f)
{
    crypto_wipe(f, sizeof *f);
    join_form_init(f);
}

void join_form_set_type(JoinForm *f, JoinType type)
{
    f->type = type == JOIN_INTERNET ? JOIN_INTERNET : JOIN_LAN;
}

static int is_digit(char c) { return c >= '0' && c <= '9'; }
static int is_ip_char(char c) { return is_digit(c) || c == '.'; }
static int is_key_char(char c)
{
    return is_digit(c) || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == ' ';
}

/* text[0..n) into out (room for max and its end) when every character passes; else 0 and out unchanged */
static int take(char *out, size_t max, const char *text, size_t n, int (*ok)(char))
{
    if (n > max) return 0;
    for (size_t i = 0; i < n; i++)
        if (!ok(text[i])) return 0;
    memcpy(out, text, n);
    memset(out + n, 0, max + 1 - n);
    return 1;
}

int join_form_set_ip(JoinForm *f, const char *text, size_t n) { return take(f->at[f->type].ip, JOIN_IP_MAX, text, n, is_ip_char); }
int join_form_set_port(JoinForm *f, const char *text, size_t n) { return take(f->at[f->type].port, JOIN_PORT_MAX, text, n, is_digit); }
int join_form_set_key(JoinForm *f, const char *text, size_t n) { return take(f->key, JOIN_KEY_MAX, text, n, is_key_char); }

/* the typed port's value, 0 when it is outside 1..65535 */
static unsigned port_value(const char *text)
{
    unsigned v = 0;
    for (const char *p = text; *p != 0; p++) {
        v = v * 10 + (unsigned)(*p - '0');
        if (v > 65535) return 0;
    }
    return v;
}

static unsigned address_port(const JoinAddress *a, JoinType type)
{
    return a->port[0] == 0 ? default_port[type] : port_value(a->port);
}

unsigned join_form_port(const JoinForm *f) { return address_port(&f->at[f->type], f->type); }

/* the canonical "a.b.c.d:port" of one type's fields, or the first error (out empty) */
static JoinError address_line(const JoinAddress *a, JoinType type, char out[NET_ADDRESS_TEXT])
{
    out[0] = 0;
    if (a->ip[0] == 0 || strcmp(a->ip, "0.0.0.0") == 0) return JOIN_NO_IP;
    char line[JOIN_IP_MAX + 8];
    snprintf(line, sizeof line, "%s:1", a->ip);
    if (!net_address_parse(line, strlen(line), out)) return JOIN_BAD_IP;
    const unsigned port = address_port(a, type);
    if (port == 0) {
        out[0] = 0;
        return JOIN_BAD_PORT;
    }
    snprintf(line, sizeof line, "%s:%u", a->ip, port);
    return net_address_parse(line, strlen(line), out) ? JOIN_OK : JOIN_BAD_IP;
}

JoinError join_form_connect(const JoinForm *f, char out[NET_ADDRESS_TEXT])
{
    const JoinError e = address_line(&f->at[f->type], f->type, out);
    if (e != JOIN_OK || f->type == JOIN_LAN) return e;
    uint8_t key[NET_INVITE_BYTES];
    char text[NET_INVITE_TEXT + 1];
    JoinError result = JOIN_BAD_KEY;
    if (net_invite_parse(key, f->key, strlen(f->key))) {
        net_invite_format(text, key);
        const size_t len = strlen(out);
        snprintf(out + len, NET_ADDRESS_TEXT - len, "#%s", text);
        result = JOIN_OK;
    }
    crypto_wipe(key, sizeof key), crypto_wipe(text, sizeof text);
    if (result != JOIN_OK) out[0] = 0;
    return result;
}

static int is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/* text[0..n) without the spaces at its ends */
static void trim(const char **text, size_t *n)
{
    while (*n > 0 && is_space(**text)) (*text)++, (*n)--;
    while (*n > 0 && is_space((*text)[*n - 1])) (*n)--;
}

/* "IP[:PORT]" into a (an empty port: not typed); the form's rules, a port that is empty after ':' refused */
static JoinError paste_address(JoinAddress *a, JoinType type, const char *text, size_t n)
{
    char out[NET_ADDRESS_TEXT];
    const char *colon = memchr(text, ':', n);
    const size_t ip_n = colon != NULL ? (size_t)(colon - text) : n;
    const size_t port_n = colon != NULL ? n - ip_n - 1 : 0;
    memset(a, 0, sizeof *a);
    if (ip_n == 0) return JOIN_NO_IP;
    if (ip_n > JOIN_IP_MAX) return JOIN_BAD_IP;
    for (size_t i = 0; i < ip_n; i++)
        if (!is_ip_char(text[i])) return JOIN_BAD_IP;
    memcpy(a->ip, text, ip_n);
    if (colon != NULL) {
        if (port_n == 0 || port_n > JOIN_PORT_MAX) return JOIN_BAD_PORT;
        for (size_t i = 0; i < port_n; i++)
            if (!is_digit(colon[1 + i])) return JOIN_BAD_PORT;
        memcpy(a->port, colon + 1, port_n);
    }
    return address_line(a, type, out);
}

JoinError join_form_paste(JoinForm *f, const char *text, size_t n)
{
    trim(&text, &n);
    const char *hash = memchr(text, '#', n);
    const char *address = text;
    size_t address_n = hash != NULL ? (size_t)(hash - text) : n;
    trim(&address, &address_n);
    const JoinType type = hash != NULL ? JOIN_INTERNET : f->type;
    JoinForm next = *f;
    next.type = type;
    JoinError e = paste_address(&next.at[type], type, address, address_n);
    if (e == JOIN_OK && hash != NULL) {
        uint8_t key[NET_INVITE_BYTES];
        const char *key_text = hash + 1;
        const size_t key_n = n - (size_t)(key_text - text);
        if (memchr(key_text, '#', key_n) == NULL && net_invite_parse(key, key_text, key_n)) {
            memset(next.key, 0, sizeof next.key);
            net_invite_format(next.key, key);
        } else {
            e = JOIN_BAD_KEY;
        }
        crypto_wipe(key, sizeof key);
    }
    if (e == JOIN_OK) *f = next;
    crypto_wipe(&next, sizeof next);
    return e;
}

void join_form_ip_shown(const JoinForm *f, char out[JOIN_IP_MAX + 1], int *dim)
{
    const char *ip = f->at[f->type].ip;
    *dim = ip[0] == 0;
    snprintf(out, JOIN_IP_MAX + 1, "%s", *dim ? "0.0.0.0" : ip);
}

void join_form_port_shown(const JoinForm *f, char out[JOIN_PORT_MAX + 1], int *dim)
{
    const char *port = f->at[f->type].port;
    *dim = port[0] == 0;
    if (*dim) snprintf(out, JOIN_PORT_MAX + 1, "%u", default_port[f->type]);
    else snprintf(out, JOIN_PORT_MAX + 1, "%s", port);
}

void join_form_key_shown(const JoinForm *f, char out[JOIN_KEY_MAX + 1])
{
    const size_t n = strlen(f->key);
    int shown = 0;
    out[n] = 0;
    for (size_t i = n; i-- > 0;) {
        const char c = f->key[i];
        if (c == '-' || c == ' ') out[i] = c;
        else out[i] = shown++ < 4 ? c : '.';
    }
}

/* one type's saved "a.b.c.d:port" into a; a port equal to the default loads as not typed */
static void load_address(JoinAddress *a, JoinType type, const char *line)
{
    const char *colon = strchr(line, ':');
    if (colon == NULL || (size_t)(colon - line) > JOIN_IP_MAX) return;
    memcpy(a->ip, line, (size_t)(colon - line));
    if (port_value(colon + 1) != default_port[type]) snprintf(a->port, sizeof a->port, "%.*s", JOIN_PORT_MAX, colon + 1);
}

void join_form_load(JoinForm *f)
{
    char line[NET_ADDRESS_TEXT];
    join_form_init(f);
    if (net_address_saved_get(line)) load_address(&f->at[JOIN_LAN], JOIN_LAN, line);
    size_t size = 0;
    uint8_t *data = platform_read_user_file(JOIN_INTERNET_FILE, &size);
    if (data == NULL) return;
    const int ok = size <= NET_ADDRESS_MAX_TEXT && net_address_parse((const char *)data, size, line) && strchr(line, '#') == NULL;
    crypto_wipe(data, size);   /* a key written there by hand */
    platform_free_file(data);
    if (ok) load_address(&f->at[JOIN_INTERNET], JOIN_INTERNET, line);
    crypto_wipe(line, sizeof line);
}

int join_form_save(const JoinForm *f)
{
    char line[NET_ADDRESS_TEXT + 1];
    if (address_line(&f->at[f->type], f->type, line) != JOIN_OK) return 0;
    if (f->type == JOIN_LAN) return net_address_saved_set(line);
    const size_t len = strlen(line);
    line[len] = '\n';
    return platform_write_user_file(JOIN_INTERNET_FILE, (const uint8_t *)line, len + 1);
}
