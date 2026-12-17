#pragma once

typedef enum {
    LED_SETUP,
    LED_CONNECTING,
    LED_ONLINE,
    LED_BUSY,
    LED_ERROR,
} led_state_t;

void status_led_init(void);
void status_led_set(led_state_t state);
void status_led_flash_received(void);
