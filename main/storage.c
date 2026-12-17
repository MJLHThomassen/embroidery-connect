#include "storage.h"
#include "board.h"

#include <string.h>
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_vfs_fat.h"
#include "wear_levelling.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "tinyusb.h"
#include "tusb.h"
#include "tusb_msc_storage.h"
#if CONFIG_TINYUSB_CDC_ENABLED
#include "tusb_cdc_acm.h"
#include "tusb_console.h"
#endif
#if BOARD_HAS_SDMMC
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"
#endif

static const char *TAG = "storage";

static SemaphoreHandle_t s_lock;
static volatile bool s_local;
static bool s_is_sd;

#if BOARD_HAS_SDMMC
static esp_err_t init_sd(void)
{
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 4;
    slot.clk = BOARD_SD_CLK;
    slot.cmd = BOARD_SD_CMD;
    slot.d0 = BOARD_SD_D0;
    slot.d1 = BOARD_SD_D1;
    slot.d2 = BOARD_SD_D2;
    slot.d3 = BOARD_SD_D3;
    slot.cd = SDMMC_SLOT_NO_CD;
    slot.wp = SDMMC_SLOT_NO_WP;

    esp_err_t err = sdmmc_host_init();
    if (err != ESP_OK) {
        return err;
    }
    err = sdmmc_host_init_slot(host.slot, &slot);
    if (err != ESP_OK) {
        sdmmc_host_deinit();
        return err;
    }

    static sdmmc_card_t card;
    err = sdmmc_card_init(&host, &card);
    if (err != ESP_OK) {
        sdmmc_host_deinit();
        return err;
    }

    const tinyusb_msc_sdmmc_config_t cfg = {
        .card = &card,
        .mount_config.format_if_mount_failed = false,
        .mount_config.max_files = 5,
    };
    err = tinyusb_msc_storage_init_sdmmc(&cfg);
    if (err != ESP_OK) {
        sdmmc_host_deinit();
    }
    return err;
}
#endif

static esp_err_t init_flash(void)
{
    const esp_partition_t *part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "storage");
    if (!part) {
        ESP_LOGE(TAG, "no 'storage' partition");
        return ESP_ERR_NOT_FOUND;
    }

    static wl_handle_t wl;
    esp_err_t err = wl_mount(part, &wl);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "wl_mount: %s", esp_err_to_name(err));
        return err;
    }

    const tinyusb_msc_spiflash_config_t cfg = {
        .wl_handle = wl,
        .mount_config.format_if_mount_failed = true,
        // 512 B clusters keep the small volume above 4085 clusters so it is FAT16, not FAT12.
        .mount_config.allocation_unit_size = 512,
        .mount_config.max_files = 5,
    };
    err = tinyusb_msc_storage_init_spiflash(&cfg);
    if (err != ESP_OK) {
        wl_unmount(wl);
    }
    return err;
}

esp_err_t storage_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = ESP_FAIL;
    bool ready = false;

#if BOARD_HAS_SDMMC
    err = init_sd();
    if (err == ESP_OK) {
        s_is_sd = true;
        ready = true;
    } else {
        ESP_LOGW(TAG, "no usable SD card (%s), using internal flash", esp_err_to_name(err));
    }
#endif

    if (!ready) {
        err = init_flash();
        if (err != ESP_OK) {
            return err;
        }
    }

    // The first local mount is what formats a blank internal volume.
    err = tinyusb_msc_storage_mount(STORAGE_MOUNT);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "%s volume would not mount: %s", storage_backend_name(), esp_err_to_name(err));
        return ESP_FAIL;
    }
    uint32_t sectors = tinyusb_msc_storage_get_sector_count();
    uint32_t sector_size = tinyusb_msc_storage_get_sector_size();
    ESP_LOGI(TAG, "%s drive: %lu sectors x %lu B", storage_backend_name(),
             (unsigned long)sectors, (unsigned long)sector_size);
    err = tinyusb_msc_storage_unmount();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "unmount: %s", esp_err_to_name(err));
        return err;
    }

    const tinyusb_config_t tusb_cfg = {0};
    err = tinyusb_driver_install(&tusb_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "tinyusb_driver_install: %s", esp_err_to_name(err));
        return err;
    }
#if CONFIG_TINYUSB_CDC_ENABLED
    // Debug builds only: boards like the S3-Zero have no other way to show logs once the
    // native USB port becomes the drive. Some machines reject composite devices.
    const tinyusb_config_cdcacm_t acm = {
        .usb_dev = TINYUSB_USBDEV_0,
        .cdc_port = TINYUSB_CDC_ACM_0,
    };
    if (tusb_cdc_acm_init(&acm) == ESP_OK) {
        esp_tusb_init_console(TINYUSB_CDC_ACM_0);
    }
#endif
    return ESP_OK;
}

const char *storage_backend_name(void)
{
    return s_is_sd ? "SD" : "Flash";
}

esp_err_t storage_begin_local(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = tinyusb_msc_storage_mount(STORAGE_MOUNT);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mount: %s", esp_err_to_name(err));
        xSemaphoreGive(s_lock);
        return err;
    }
    s_local = true;
    return ESP_OK;
}

void storage_end_local(void)
{
    if (!s_local) {
        return;
    }
    esp_err_t err = tinyusb_msc_storage_unmount();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "unmount: %s", esp_err_to_name(err));
    }
    s_local = false;
    // Hosts only poll for media changes now and then; give them time to see the "re-insert".
    vTaskDelay(pdMS_TO_TICKS(300));
    xSemaphoreGive(s_lock);
}

bool storage_is_local(void)
{
    return s_local;
}

bool storage_usb_host_connected(void)
{
    return tud_mounted();
}

esp_err_t storage_space(uint64_t *total_bytes, uint64_t *free_bytes)
{
    if (!s_local) {
        return ESP_ERR_INVALID_STATE;
    }
    uint64_t total = 0, free_b = 0;
    esp_err_t err = esp_vfs_fat_info(STORAGE_MOUNT, &total, &free_b);
    if (err != ESP_OK) {
        return err;
    }
    if (total_bytes) {
        *total_bytes = total;
    }
    if (free_bytes) {
        *free_bytes = free_b;
    }
    return ESP_OK;
}
