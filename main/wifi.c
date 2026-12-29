#include <string.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "wifi_secrets.h"   // your name + password, never pushed to GitHub

static const char *TAG = "wifi";
static EventGroupHandle_t wifi_events;
#define CONNECTED_BIT BIT0

// Runs automatically whenever something happens with the Wi-Fi
static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();                                   // knock on the door
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "Disconnected, retrying...");
        esp_wifi_connect();                                   // kicked out: try again
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "Connected! Open http://" IPSTR " on your phone",
                 IP2STR(&event->ip_info.ip));                 // got our room number
        xEventGroupSetBits(wifi_events, CONNECTED_BIT);
    }
}

void wifi_connect(void)
{
    // 1. Get ready
    ESP_ERROR_CHECK(nvs_flash_init());               // storage Wi-Fi needs
    ESP_ERROR_CHECK(esp_netif_init());               // network tools
    ESP_ERROR_CHECK(esp_event_loop_create_default()); // event "mailbox"
    esp_netif_create_default_wifi_sta();             // "station" = joins a router

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi_event, NULL));

    // 2. Give it the booking details
    wifi_config_t wc = {0};
    strncpy((char *)wc.sta.ssid, WIFI_SSID, sizeof(wc.sta.ssid));
    strncpy((char *)wc.sta.password, WIFI_PASS, sizeof(wc.sta.password));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    ESP_ERROR_CHECK(esp_wifi_start());

    // 3. Wait here until we get an IP address
    xEventGroupWaitBits(wifi_events, CONNECTED_BIT, pdFALSE, pdTRUE, portMAX_DELAY);
}