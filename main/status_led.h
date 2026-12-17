#pragma once
#include <stdbool.h>

typedef enum {
    LED_NET_BOOT,
    LED_NET_SETUP,
    LED_NET_CONNECTING,
    LED_NET_FAILED,
    LED_NET_ONLINE_HOST,
    LED_NET_ONLINE_FREE,
    LED_NET_PAIRING,
} led_net_t;

typedef enum {
    LED_ACT_NONE,
    LED_ACT_WRITING,
    LED_ACT_HANDBACK,
} led_activity_t;

typedef enum {
    LED_HOLD_NONE,
    LED_HOLD_HELD,
    LED_HOLD_ARMED,
} led_hold_t;

void status_led_init(void);
void status_led_set_net(led_net_t state);
void status_led_set_activity(led_activity_t activity);
void status_led_set_receiving(bool on);
void status_led_set_storage_error(bool on);
void status_led_set_hold(led_hold_t hold);
// Queued until nothing more important (writing, handing back, ...) is showing.
void status_led_flash_result(bool ok);
