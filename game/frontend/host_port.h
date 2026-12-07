/* port: the port an internet race is hosted on (not an exe function; a LAN race keeps NET_ADDRESS_PORT). HOST_PORT_INTERNET until the player
 * types another on Host a race's INTERNET choice; kept in a file of the player's folder, the machine's (the same in every mode), written only
 * when it changes. */
#ifndef TNFS_HOST_PORT_H
#define TNFS_HOST_PORT_H

#include <stddef.h>

#define HOST_PORT_FILE "net_host_port.txt"

enum {
    HOST_PORT_INTERNET = 9496,   /* IANA: 9451-9499 unassigned (registry of 2026-11-30) */
    HOST_PORT_MIN = 1024,        /* below it the system's ports, which a player's game cannot open everywhere */
    HOST_PORT_MAX = 65535,
    HOST_PORT_DIGITS = 5
};

/* The port `text` (n bytes, a line end after it allowed) names: HOST_PORT_MIN..HOST_PORT_MAX in at most HOST_PORT_DIGITS digits; 0 otherwise */
int host_port_parse(const char *text, size_t n);

/* The saved port, or HOST_PORT_INTERNET when there is none or the file holds anything but one good port */
int host_port_saved(void);

/* Saves `port` when it differs from the saved one: 1 done (or nothing to do), 0 not a port or the file could not be written */
int host_port_save(int port);

/* The field the port is typed in: digits only, HOST_PORT_DIGITS at most */
typedef struct {
    char text[HOST_PORT_DIGITS + 1];
    int len;
} HostPortField;

void host_port_field_init(HostPortField *f);   /* the saved port */
void host_port_field_clear(HostPortField *f);
void host_port_field_type(HostPortField *f, int ch);   /* a digit at the end; anything else, or a full field, is ignored */
void host_port_field_backspace(HostPortField *f);
const char *host_port_field_text(const HostPortField *f);

/* The port to host on: the typed one when it is a port, else the saved one, which the field then shows. Nothing is saved here: the caller
 * saves it (host_port_save) once the race has opened on it, so a port that could not be opened is not kept for the next race */
int host_port_field_port(HostPortField *f);

#endif
