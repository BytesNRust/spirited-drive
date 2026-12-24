/* port: one bank of controls per device model (assignments and settings, FFB with them), in its own file in the player's controls folder, so that a wheel's
 * bindings are not a gamepad's and a file can be shared. controls.cfg keeps what is the player's and not a device's: the keyboard and the device chosen. */
#ifndef TNFS_CONTROL_BANKS_H
#define TNFS_CONTROL_BANKS_H

#include "game/sys/port_controls.h"

/* what tells one model from another; NULL where a function takes one: no device */
typedef struct {
    uint16_t vendor, product;   /* 0 both: unknown, the model is told by its name */
    const char *name, *guid;    /* guid: this device's, for a controls.cfg of before that chose it */
    int wheel;                  /* a wheel by detection */
} ControlsModel;

/* the controls the game plays with for this device: its bank, with the keyboard and the device chosen over it */
PortControls control_banks_get(const ControlsModel *model);
/* the same changed: kept in memory until control_banks_save */
void control_banks_set(const ControlsModel *model, const PortControls *c);
bool control_banks_save(void);    /* writes what was set since the last save */
void control_banks_reset(void);   /* forgets what is in memory: what was not saved is lost, the files are read again */

#endif
