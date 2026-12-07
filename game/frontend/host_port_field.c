/* port: the port's field, editing only (no file: yes_no_box.c draws it without the player's folder); see host_port.h */
#include "game/frontend/host_port.h"

void host_port_field_clear(HostPortField *f) { f->text[0] = 0, f->len = 0; }

void host_port_field_type(HostPortField *f, int ch)
{
    if (ch < '0' || ch > '9' || f->len >= HOST_PORT_DIGITS) return;
    f->text[f->len++] = (char)ch;
    f->text[f->len] = 0;
}

void host_port_field_backspace(HostPortField *f)
{
    if (f->len > 0) f->text[--f->len] = 0;
}

const char *host_port_field_text(const HostPortField *f) { return f->text; }
