#pragma once
#include <stddef.h>
#include "esp_err.h"
#include "esp_http_server.h"

typedef enum {
    NET_SETUP_AP,
    NET_CONNECTING,
    NET_ONLINE,
} net_state_t;

// Joins the saved network, or opens the setup access point (with a captive DNS) when there is
// none or it can't be joined within 20 s.
esp_err_t wifi_prov_start(void);
net_state_t wifi_prov_state(void);
void wifi_prov_ip(char *buf, size_t len);
void wifi_prov_forget_and_restart(void);
// Why the last attempt to join the saved network failed, in words, or NULL.
const char *wifi_prov_last_error(void);

// Adds the setup routes (/setup, /api/scan, POST /api/wifi and captive-portal probes) to the
// shared server. They only answer while in NET_SETUP_AP.
void wifi_prov_register_handlers(httpd_handle_t server);
