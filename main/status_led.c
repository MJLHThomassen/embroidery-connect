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

#define TICK_MS           25
#define HALF_FAST         5
#define HALF_SLOW         40
#define FLASH_STEP_TICKS  4
#define FLASH_TOTAL_TICKS (FLASH_STEP_TICKS * 6)

/* Keeps every channel at or below this so the stick is not glaring or power hungry. */
#define LED_MAX 40

static const char *TAG = "status_led";

static _Atomic led_net_t s_net = LED_NET_BOOT;
static _Atomic led_activity_t s_activity = LED_ACT_NONE;
static _Atomic led_hold_t s_hold = LED_HOLD_NONE;
static atomic_bool s_storage_error;
static atomic_bool s_receiving;
static atomic_uint s_flash;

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

static uint8_t pulse_level(uint32_t tick, uint32_t period, uint8_t max)
{
    uint32_t phase = tick % period;
    uint32_t half = period / 2;
    uint32_t up = phase < half ? phase : period - phase;
    return (uint8_t)(2 + (up * (max - 2u)) / half);
}

static bool blink(uint32_t tick, uint32_t half)
{
    return (tick / half) % 2 == 0;
}

typedef struct {
    uint8_t r, g, b;
} rgb_t;

static rgb_t net_color(led_net_t net, uint32_t tick)
{
    switch (net) {
    case LED_NET_BOOT:
        return (rgb_t){20, 20, 20};
    case LED_NET_SETUP:
        return blink(tick, HALF_SLOW) ? (rgb_t){0, 0, LED_MAX} : (rgb_t){0};
    case LED_NET_CONNECTING:
        return blink(tick, HALF_FAST) ? (rgb_t){0, 0, LED_MAX} : (rgb_t){0};
    case LED_NET_FAILED:
        return blink(tick, HALF_SLOW) ? (rgb_t){LED_MAX, 0, 0} : (rgb_t){0};
    case LED_NET_ONLINE_HOST:
        return (rgb_t){0, 10, 0};
    case LED_NET_ONLINE_FREE:
        return (rgb_t){0, pulse_level(tick, 120, 30), 0};
    case LED_NET_PAIRING: {
        uint8_t lvl = pulse_level(tick, 60, LED_MAX);
        return (rgb_t){lvl, 0, lvl};
    }
    }
    return (rgb_t){0};
}

static void led_task(void *arg)
{
    (void)arg;
    uint32_t tick = 0;
    unsigned flash_seen = 0;
    bool flash_queued = false;
    bool flash_ok = false;
    int flash_pos = 0;
    rgb_t last = {1, 1, 1};

    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        unsigned flash_req = atomic_load(&s_flash);
        if (flash_req != flash_seen) {
            flash_seen = flash_req;
            flash_queued = true;
            flash_ok = flash_req & 1;
            flash_pos = 0;
        }

        led_activity_t act = atomic_load(&s_activity);
        led_hold_t hold = atomic_load(&s_hold);
        rgb_t c;

        if (atomic_load(&s_storage_error)) {
            c = (rgb_t){LED_MAX, 0, 0};
        } else if (hold == LED_HOLD_ARMED) {
            c = (rgb_t){LED_MAX, 0, 0};
        } else if (hold == LED_HOLD_HELD) {
            c = blink(tick, HALF_FAST) ? (rgb_t){22, 22, 22} : (rgb_t){0};
        } else if (act == LED_ACT_WRITING) {
            c = (rgb_t){LED_MAX, 10, 0};
        } else if (act == LED_ACT_HANDBACK) {
            c = (rgb_t){0, 28, 28};
        } else if (atomic_load(&s_receiving)) {
            c = blink(tick, HALF_FAST) ? (rgb_t){LED_MAX, 28, 0} : (rgb_t){0};
        } else if (flash_queued) {
            bool on = (flash_pos / FLASH_STEP_TICKS) % 2 == 0;
            c = !on ? (rgb_t){0} : flash_ok ? (rgb_t){0, LED_MAX, 0} : (rgb_t){LED_MAX, 0, 0};
            if (++flash_pos >= FLASH_TOTAL_TICKS) {
                flash_queued = false;
            }
        } else {
            c = net_color(atomic_load(&s_net), tick);
        }

        if (c.r != last.r || c.g != last.g || c.b != last.b) {
            led_write(c.r, c.g, c.b);
            last = c;
        }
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

void status_led_set_net(led_net_t state)
{
    atomic_store(&s_net, state);
}

void status_led_set_activity(led_activity_t activity)
{
    atomic_store(&s_activity, activity);
}

void status_led_set_receiving(bool on)
{
    atomic_store(&s_receiving, on);
}

void status_led_set_storage_error(bool on)
{
    atomic_store(&s_storage_error, on);
}

void status_led_set_hold(led_hold_t hold)
{
    atomic_store(&s_hold, hold);
}

void status_led_flash_result(bool ok)
{
    unsigned cur = atomic_load(&s_flash);
    atomic_store(&s_flash, (((cur >> 1) + 1) << 1) | (ok ? 1u : 0u));
}

#else

void status_led_init(void) {}
void status_led_set_net(led_net_t state) { (void)state; }
void status_led_set_activity(led_activity_t activity) { (void)activity; }
void status_led_set_receiving(bool on) { (void)on; }
void status_led_set_storage_error(bool on) { (void)on; }
void status_led_set_hold(led_hold_t hold) { (void)hold; }
void status_led_flash_result(bool ok) { (void)ok; }

#endif
