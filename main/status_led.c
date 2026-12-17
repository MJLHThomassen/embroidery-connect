#include "status_led.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "board.h"

#if BOARD_LED_KIND != LED_KIND_NONE

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#if BOARD_LED_KIND == LED_KIND_WS2812
#include "led_strip.h"
#endif

#define TICK_MS          50
#define ERROR_HOLD_TICKS (3000 / TICK_MS)
#define PULSE_TICKS      40
#define BLINK_HALF_TICKS 10
#define FLASH_STEP_TICKS 2
#define FLASH_TOTAL_TICKS (FLASH_STEP_TICKS * 6)

/* Keeps every channel at or below this so the stick is not glaring next to the user. */
#define LED_MAX 40

static const char *TAG = "status_led";

static _Atomic led_state_t s_state = LED_CONNECTING;
static atomic_uint s_flash_requests;

#if BOARD_LED_KIND == LED_KIND_WS2812
static led_strip_handle_t s_strip;
#endif

static void led_write(uint8_t r, uint8_t g, uint8_t b)
{
#if BOARD_LED_KIND == LED_KIND_WS2812
    led_strip_set_pixel(s_strip, 0, r, g, b);
    led_strip_refresh(s_strip);
#elif BOARD_LED_KIND == LED_KIND_APA102
    const int data = BOARD_LED_GPIO;
    const int clk = BOARD_LED_CLK_GPIO;
    const uint8_t frame[] = {
        0x00, 0x00, 0x00, 0x00,
        0xE0 | 31, b, g, r,
        0xFF, 0xFF, 0xFF, 0xFF,
    };
    for (size_t i = 0; i < sizeof(frame); i++) {
        for (int bit = 7; bit >= 0; bit--) {
            gpio_set_level(data, (frame[i] >> bit) & 1);
            gpio_set_level(clk, 1);
            gpio_set_level(clk, 0);
        }
    }
#endif
}

static uint8_t pulse_level(uint32_t tick)
{
    uint32_t phase = tick % PULSE_TICKS;
    uint32_t half = PULSE_TICKS / 2;
    uint32_t up = phase < half ? phase : PULSE_TICKS - phase;
    return (uint8_t)(4 + (up * (LED_MAX - 4)) / half);
}

static void led_task(void *arg)
{
    (void)arg;
    uint32_t tick = 0;
    led_state_t base = LED_CONNECTING;
    bool in_error = false;
    uint32_t error_end = 0;
    unsigned flash_seen = 0;
    int flash_pos = -1;

    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        led_state_t st = atomic_load(&s_state);

        if (st == LED_ERROR) {
            if (!in_error) {
                in_error = true;
                error_end = tick + ERROR_HOLD_TICKS;
            } else if ((int32_t)(tick - error_end) >= 0) {
                in_error = false;
                st = base;
                led_state_t expected = LED_ERROR;
                // A concurrent status_led_set() wins over the restore.
                if (!atomic_compare_exchange_strong(&s_state, &expected, base)) {
                    st = expected;
                    base = st;
                }
            }
        } else {
            in_error = false;
            base = st;
        }

        unsigned requested = atomic_load(&s_flash_requests);
        if (requested != flash_seen) {
            flash_seen = requested;
            flash_pos = 0;
        }

        uint8_t r = 0, g = 0, b = 0;

        if (flash_pos >= 0) {
            if ((flash_pos / FLASH_STEP_TICKS) % 2 == 0) {
                r = g = b = LED_MAX;
            }
            if (++flash_pos >= FLASH_TOTAL_TICKS) {
                flash_pos = -1;
            }
        } else {
            switch (st) {
            case LED_SETUP:
                if ((tick / BLINK_HALF_TICKS) % 2 == 0) {
                    b = LED_MAX;
                }
                break;
            case LED_CONNECTING: {
                uint8_t lvl = pulse_level(tick);
                g = lvl;
                b = lvl;
                break;
            }
            case LED_ONLINE:
                g = 15;
                break;
            case LED_BUSY:
                r = LED_MAX;
                g = 16;
                break;
            case LED_ERROR:
                r = LED_MAX;
                break;
            case LED_PAIRING: {
                uint8_t lvl = pulse_level(tick / 2);
                r = lvl;
                b = lvl;
                break;
            }
            }
        }

        led_write(r, g, b);
        tick++;
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TICK_MS));
    }
}

void status_led_init(void)
{
#if BOARD_LED_KIND == LED_KIND_WS2812
    led_strip_config_t strip_cfg = {
        .strip_gpio_num = BOARD_LED_GPIO,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .flags.invert_out = false,
    };
    led_strip_rmt_config_t rmt_cfg = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
        .flags.with_dma = false,
    };
    esp_err_t err = led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &s_strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "led_strip init failed: %s", esp_err_to_name(err));
        return;
    }
    led_strip_clear(s_strip);
#elif BOARD_LED_KIND == LED_KIND_APA102
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << BOARD_LED_GPIO) | (1ULL << BOARD_LED_CLK_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "gpio_config failed: %s", esp_err_to_name(err));
        return;
    }
    gpio_set_level(BOARD_LED_CLK_GPIO, 0);
    gpio_set_level(BOARD_LED_GPIO, 0);
#endif

    if (xTaskCreate(led_task, "status_led", 3072, NULL, 3, NULL) != pdPASS) {
        ESP_LOGE(TAG, "failed to create LED task");
    }
}

void status_led_set(led_state_t state)
{
    atomic_store(&s_state, state);
}

void status_led_flash_received(void)
{
    atomic_fetch_add(&s_flash_requests, 1);
}

led_state_t status_led_get(void)
{
    return atomic_load(&s_state);
}

#else

void status_led_init(void) {}
void status_led_set(led_state_t state) { (void)state; }
void status_led_flash_received(void) {}
led_state_t status_led_get(void) { return LED_ONLINE; }

#endif
