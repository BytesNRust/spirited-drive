/* port: Join a race's form (not an exe function): the connection type (LAN or Internet), and per type the host's IP and port, plus the
 * Internet key. No drawing and no input here: the screen edits the texts and asks this module what to show and what to connect to.
 * The key lives in memory only, for the session: it is never written to a file or the log, and join_form_clear wipes it. Nothing here
 * logs, and no error repeats the text or the key. */
#ifndef TNFS_JOIN_FORM_H
#define TNFS_JOIN_FORM_H

#include <stddef.h>

#include "game/net/net_address.h"

typedef enum { JOIN_LAN = 0, JOIN_INTERNET = 1 } JoinType;

enum {
    JOIN_LAN_PORT = 9495,        /* NET_ADDRESS_PORT: the game's LAN port */
    JOIN_INTERNET_PORT = 9496,   /* LINK_INTERNET_PORT: the internet host's default */
    JOIN_IP_MAX = 15,            /* "255.255.255.255" */
    JOIN_PORT_MAX = 5,           /* "65535" */
    JOIN_KEY_MAX = 24            /* "K7QM-2FXD-9RTA-HC4P" with room for spaces; net_invite_parse reads it */
};

#define JOIN_INTERNET_FILE "net_join_internet.txt"   /* the last internet IP:port (the LAN one stays in NET_ADDRESS_FILE) */

typedef struct {
    char ip[JOIN_IP_MAX + 1];     /* as typed; "" = not typed (shown as 0.0.0.0, dim) */
    char port[JOIN_PORT_MAX + 1]; /* as typed; "" = not typed (the type's default is shown dim, and used) */
} JoinAddress;

typedef struct {
    JoinType type;
    JoinAddress at[2];            /* [JOIN_LAN], [JOIN_INTERNET] */
    char key[JOIN_KEY_MAX + 1];   /* Internet only; memory only */
} JoinForm;

typedef enum {
    JOIN_OK = 0,
    JOIN_NO_IP,     /* empty, or 0.0.0.0 */
    JOIN_BAD_IP,    /* not net_address_parse's IPv4 */
    JOIN_BAD_PORT,  /* outside 1..65535 */
    JOIN_BAD_KEY    /* Internet: not net_invite_parse's key (empty included) */
} JoinError;

/* LAN, every text empty. */
void join_form_init(JoinForm *f);

/* join_form_init, then the saved IP and port of each type from the player's folder (LAN: net_address_saved, the address every search
 * also asks; Internet: JOIN_INTERNET_FILE). A saved port equal to the type's default loads as not typed. The key stays empty. */
void join_form_load(JoinForm *f);

/* Saves the active type's IP and port (as join_form_connect resolved them) for the next time; never the key. 1 done, 0 not valid or not
 * written. Call it once a connect was accepted. */
int join_form_save(const JoinForm *f);

/* Wipes every text (crypto_wipe) and returns to join_form_init's state: on quit, and when the session's form is dropped. */
void join_form_clear(JoinForm *f);

void join_form_set_type(JoinForm *f, JoinType type);

/* Replace one text of the active type (the key: Internet's, whatever the type). Only what the field may hold is taken: IP digits and
 * '.', port digits, key letters, digits, '-' and ' '; too long or another character: 0 and the text is unchanged. Validity is
 * join_form_connect's, not these. */
int join_form_set_ip(JoinForm *f, const char *text, size_t n);
int join_form_set_port(JoinForm *f, const char *text, size_t n);
int join_form_set_key(JoinForm *f, const char *text, size_t n);

/* Paste, all or nothing. text[0..n) is split at its first '#' and trimmed (spaces, tabs, line ends). With a '#': "IP[:PORT]#KEY" sets
 * the type to Internet and fills its IP, port (none given: not typed) and key. Without: "IP[:PORT]" fills the active type's IP and port.
 * Any part not valid (join_form_connect's rules; a port outside 1..65535 included): that error, and the form is unchanged. */
JoinError join_form_paste(JoinForm *f, const char *text, size_t n);

/* What to draw. IP: the typed one, or "0.0.0.0" with *dim = 1. Port: the typed one, or the type's default with *dim = 1. Key: as many
 * characters as typed, all '.' but the last 4 (hyphens and spaces kept), NUL ended. */
void join_form_ip_shown(const JoinForm *f, char out[JOIN_IP_MAX + 1], int *dim);
void join_form_port_shown(const JoinForm *f, char out[JOIN_PORT_MAX + 1], int *dim);
void join_form_key_shown(const JoinForm *f, char out[JOIN_KEY_MAX + 1]);

/* The active type's port, the typed one or the default; 0 when the typed one is outside 1..65535. */
unsigned join_form_port(const JoinForm *f);

/* CONNECT: JOIN_OK and the canonical line in out ("a.b.c.d:port" for LAN, "a.b.c.d:port#K7QM-2FXD-9RTA-HC4P" for Internet; the caller
 * crypto_wipes it after use), or the first error in field order (IP, port, key) and out empty. */
JoinError join_form_connect(const JoinForm *f, char out[NET_ADDRESS_TEXT]);

#endif
