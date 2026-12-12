#include "wifi.h"

#include <string.h>
#include <sys/param.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "wifi";
static EventGroupHandle_t wifi_events;
#define GOT_IP_BIT BIT0

#define RETRY_MIN_MS 1000
#define RETRY_MAX_MS 60000
static esp_timer_handle_t retry_timer;
static uint32_t retry_delay_ms = RETRY_MIN_MS;

static void retry_connect(void *arg)
{
    esp_wifi_connect();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *event = data;
        xEventGroupClearBits(wifi_events, GOT_IP_BIT);
        ESP_LOGW(TAG, "disconnected (reason %d), retrying in %lu ms", event->reason,
                 (unsigned long)retry_delay_ms);
        esp_timer_start_once(retry_timer, retry_delay_ms * 1000ULL);
        retry_delay_ms = MIN(retry_delay_ms * 2, RETRY_MAX_MS);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = data;
        ESP_LOGI(TAG, "got IP " IPSTR, IP2STR(&event->ip_info.ip));
        retry_delay_ms = RETRY_MIN_MS;
        xEventGroupSetBits(wifi_events, GOT_IP_BIT);
    }
}

void wifi_connect_blocking(const char *ssid, const char *password)
{
    wifi_events = xEventGroupCreate();
    const esp_timer_create_args_t timer_args = {.callback = retry_connect, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &retry_timer));
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));

    wifi_config_t cfg = {0};
    strlcpy((char *)cfg.sta.ssid, ssid, sizeof(cfg.sta.ssid));
    strlcpy((char *)cfg.sta.password, password, sizeof(cfg.sta.password));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    // Power save adds latency to tailnet packets; the board is USB-powered anyway.
    esp_wifi_set_ps(WIFI_PS_NONE);

    xEventGroupWaitBits(wifi_events, GOT_IP_BIT, pdFALSE, pdTRUE, portMAX_DELAY);
}
