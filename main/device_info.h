#pragma once
#include <stdbool.h>

// Name of the read-only text file at the top of the drive that shows the device's settings.
#define DEVICE_INFO_FILE "DEVICE-INFO.TXT"

// Keeps DEVICE_INFO_FILE up to date: rewritten whenever the device's address, name or network
// changes while it is online, and left alone otherwise.
void device_info_start(void);
// Rewrites the file from the text saved last time, if it is missing or different. Call after
// storage_init() and before storage_start_usb(), so the machine never sees the file change.
void device_info_restore(void);
// True for the info file's path, which the HTTP API treats as the device's own, not a design.
bool device_info_is_path(const char *rel);
