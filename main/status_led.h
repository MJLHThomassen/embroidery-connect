#pragma once

typedef enum {
    LED_SETUP,
    LED_CONNECTING,
    LED_ONLINE,
    LED_BUSY,
    LED_ERROR,
    LED_PAIRING,
} led_state_t;

void status_led_init(void);
void status_led_set(led_state_t state);
void status_led_flash_received(void);
led_state_t status_led_get(void);
