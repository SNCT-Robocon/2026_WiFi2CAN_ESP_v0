#include <stdint.h>
#include <string.h>
#include "esp_mac.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"


#define EXAMPLE_ESP_WIFI_SSID      "esp32_can"
#define EXAMPLE_ESP_WIFI_PASS      "pilolololo"
#define EXAMPLE_ESP_WIFI_CHANNEL   36
#define EXAMPLE_MAX_STA_CONN       4



void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
void wifi_init(void);