#ifndef TNFS_ANDROID_CONFIG_H
#define TNFS_ANDROID_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Only the optional Pocket Classic profile remaps GammaOS's virtual Xbox pad. */
bool android_classic_controller(bool enabled, uint16_t vendor, uint16_t product);
int android_pause_scancode(bool classic);
/* SDL Android I/O needs an absolute path to the extracted engine assets. */
bool android_engine_path(const char *internal, char *out, size_t size);

#endif
