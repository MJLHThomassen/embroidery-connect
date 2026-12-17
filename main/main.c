#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "board.h"
#include "http_api.h"
#include "status_led.h"
#include "storage.h"
#include "wifi_prov.h"

static const char *TAG = "main";

static void watch_boot_button(void *arg)
{
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << BOARD_BOOT_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&io);
    int held_ms = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(100));
        bool down = gpio_get_level(BOARD_BOOT_GPIO) == 0;
        if (!down && held_ms > 0 && held_ms < 2000) {
            ESP_LOGI(TAG, "BOOT tapped: pairing window open");
            http_api_open_pairing();
        }
        held_ms = down ? held_ms + 100 : 0;
        if (held_ms >= 5000) {
            ESP_LOGW(TAG, "BOOT held 5 s: forgetting Wi-Fi");
            wifi_prov_forget_and_restart();
        }
    }
}

static void follow_network_state(void *arg)
{
    for (;;) {
        net_state_t now = wifi_prov_state();
        led_state_t want = now == NET_SETUP_AP ? LED_SETUP : now == NET_CONNECTING ? LED_CONNECTING : LED_ONLINE;
        if (want == LED_ONLINE && http_api_pairing_open()) {
            want = LED_PAIRING;
        }
        led_state_t cur = status_led_get();
        if (cur != want && cur != LED_ERROR && cur != LED_BUSY && !storage_is_local()) {
            status_led_set(want);
        }
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    status_led_init();
    status_led_set(LED_CONNECTING);

    if (storage_init() != ESP_OK) {
        ESP_LOGE(TAG, "no storage");
        status_led_set(LED_ERROR);
        return;
    }
    ESP_LOGI(TAG, "%s, storage %s", BOARD_NAME, storage_backend_name());

    ESP_ERROR_CHECK(wifi_prov_start());
    ESP_ERROR_CHECK(http_api_start());

    xTaskCreate(watch_boot_button, "boot_btn", 3072, NULL, 5, NULL);
    xTaskCreate(follow_network_state, "net_led", 3072, NULL, 4, NULL);
}
