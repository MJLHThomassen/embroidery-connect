#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define STORAGE_MOUNT "/store"

// Picks the TF card when the board has one and a card is inserted, else the internal FAT
// partition (formatted on first boot), and exposes it to the USB host as a flash drive.
esp_err_t storage_init(void);
const char *storage_backend_name(void);

// Takes the drive away from the USB host and mounts it at STORAGE_MOUNT. Blocks while another
// task holds it. Every successful call must be paired with storage_end_local().
esp_err_t storage_begin_local(void);
// Unmounts and gives the drive back to the host, which sees it as re-inserted.
void storage_end_local(void);

bool storage_is_local(void);
bool storage_usb_host_connected(void);
// Only valid between storage_begin_local() and storage_end_local().
esp_err_t storage_space(uint64_t *total_bytes, uint64_t *free_bytes);
