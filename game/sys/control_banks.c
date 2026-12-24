#include "game/sys/control_banks.h"

#include "game/platform/platform.h"

#include <stdio.h>
#include <string.h>

#define BANK_EXT ".controls"
enum { BANKS = 8, FILE_SIZE = 128 };

typedef struct {
    char id[FILE_SIZE];     /* what the model's file name ends with (the whole name for an unknown model); "" a free slot */
    char file[FILE_SIZE];
    PortControls c;
    bool dirty;
} Bank;

static Bank banks[BANKS];
static PortControls shared;                  /* controls.cfg: the keyboard, the device chosen, and the controls with no device */
static bool shared_known, shared_dirty;

static PortControls *the_player_s(void)
{
    if (!shared_known) shared = port_controls_load(), shared_known = true;
    return &shared;
}

static void keep_the_player_s(PortControls *to, const PortControls *from)
{
    to->keys_custom = from->keys_custom;
    memcpy(to->key, from->key, sizeof to->key);
    memcpy(to->pad_guid, from->pad_guid, sizeof to->pad_guid);
    memcpy(to->pad_name, from->pad_name, sizeof to->pad_name);
}

static void names_of(const ControlsModel *m, char id[FILE_SIZE], char file[FILE_SIZE])
{
    char name[64];
    const char *const full = m->name != NULL && m->name[0] != '\0' ? m->name : "Controller";
    size_t cut = strlen(full);
    if (cut >= sizeof name) {
        cut = sizeof name - 1;
        while (cut > 0 && ((unsigned char)full[cut] & 0xC0) == 0x80) cut--;   /* between UTF-8 characters: macOS refuses half of one */
    }
    snprintf(name, sizeof name, "%.*s", (int)cut, full);
    for (char *p = name; *p != '\0'; p++)
        if ((unsigned char)*p < 32 || strchr("/\\:*?\"<>|", *p) != NULL) *p = '_';
    snprintf(file, FILE_SIZE, "%s (%04x-%04x)" BANK_EXT, name, (unsigned)m->vendor, (unsigned)m->product);
    if (m->vendor == 0 && m->product == 0) snprintf(id, FILE_SIZE, "%s", file);
    else snprintf(id, FILE_SIZE, "(%04x-%04x)" BANK_EXT, (unsigned)m->vendor, (unsigned)m->product);
}

/* the first file of the player's whose name ends with `id`, or none */
static bool file_ending(const char *id, char *file)
{
    char pattern[FILE_SIZE + 1];
    int count = 0;
    snprintf(pattern, sizeof pattern, "*%s", id);
    char **names = platform_list_user_files(pattern, &count);
    if (count > 0 && file != NULL) snprintf(file, FILE_SIZE, "%s", names[0]);
    platform_free_names(names);
    return count > 0;
}

/* a controls.cfg of before is one device's: the one it chose, else the kind its bindings tell (a pedal that rests at an end is a wheel's); one with no
 * bindings of its own tells nothing */
static bool made_with(const PortControls *old, const ControlsModel *m)
{
    if (old->pad_guid[0] != '\0') return m->guid != NULL && strcmp(old->pad_guid, m->guid) == 0;
    if (old->device_type != DEVICE_AUTO) return (old->device_type == DEVICE_WHEEL) == (m->wheel != 0);
    if (!old->custom) return true;
    for (int act = 0; act < ACT_COUNT; act++)
        for (int slot = 0; slot < 2; slot++)
            if (old->bind[act][slot].rest != 0 && old->bind[act][slot].kind != SRC_HAT) return m->wheel != 0;
    return m->wheel == 0;
}

static bool write_bank(const Bank *bank)
{
    PortControls only = bank->c;   /* nothing of the player's: the file is shared as it is */
    const PortControls none = port_controls_defaults();
    keep_the_player_s(&only, &none);
    char text[2048];
    const size_t n = port_controls_format(&only, text, sizeof text);
    return n > 0 && platform_write_user_file(bank->file, (const uint8_t *)text, n);
}

static Bank *bank_of(const ControlsModel *m)
{
    char id[FILE_SIZE], file[FILE_SIZE];
    names_of(m, id, file);
    Bank *empty = NULL, *clean = NULL;
    for (int i = 0; i < BANKS; i++) {
        if (strcmp(banks[i].id, id) == 0) return &banks[i];
        if (empty == NULL && banks[i].id[0] == '\0') empty = &banks[i];
        if (clean == NULL && !banks[i].dirty) clean = &banks[i];
    }
    Bank *const slot = empty != NULL ? empty : clean != NULL ? clean : &banks[0];
    snprintf(slot->id, sizeof slot->id, "%s", id);
    slot->dirty = false;
    const bool found = file_ending(id, file);
    snprintf(slot->file, sizeof slot->file, "%s", file);
    if (found && port_controls_read(file, &slot->c)) return slot;
    const PortControls *const old = the_player_s();
    if (!file_ending(BANK_EXT, NULL) && platform_user_file_exists(CONTROLS_CFG_NAME) && made_with(old, m)) {
        slot->c = *old;   /* taken once: from here there is a file of a device */
        slot->dirty = !write_bank(slot);   /* that file only: what else is unsaved can still be cancelled */
    } else slot->c = port_controls_defaults();
    return slot;
}

PortControls control_banks_get(const ControlsModel *model)
{
    if (model == NULL) return *the_player_s();
    PortControls c = bank_of(model)->c;
    keep_the_player_s(&c, the_player_s());
    return c;
}

void control_banks_set(const ControlsModel *model, const PortControls *c)
{
    PortControls *const mine = the_player_s();
    if (model == NULL) {
        *mine = *c;
        shared_dirty = true;
        return;
    }
    Bank *const bank = bank_of(model);
    PortControls before = *mine;
    keep_the_player_s(&before, c);
    if (memcmp(&before, mine, sizeof before) != 0) *mine = before, shared_dirty = true;
    bank->c = *c;
    bank->dirty = true;
}

bool control_banks_save(void)
{
    bool all = true;
    for (int i = 0; i < BANKS; i++) {
        if (!banks[i].dirty) continue;
        if (write_bank(&banks[i])) banks[i].dirty = false;
        else all = false;
    }
    if (shared_dirty) {
        if (port_controls_save(&shared)) shared_dirty = false;
        else all = false;
    }
    return all;
}

void control_banks_reset(void)
{
    memset(banks, 0, sizeof banks);
    shared_known = shared_dirty = false;
}
