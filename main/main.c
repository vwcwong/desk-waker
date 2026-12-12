#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "microlink.h"
#include "nvs_flash.h"
#include "usb_wake.h"
#include "wifi.h"

static const char *TAG = "desk_waker";

static void on_state(microlink_t *ml, microlink_state_t state, void *ctx)
{
    if (state == ML_STATE_AUTH_FAILED) {
        ESP_LOGE(TAG, "Tailscale auth failed: auth key rejected or node key expired");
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

    usb_wake_init();
    wifi_connect_blocking(CONFIG_WAKE_WIFI_SSID, CONFIG_WAKE_WIFI_PASSWORD);

    microlink_config_t cfg = {
        .auth_key = CONFIG_WAKE_TS_AUTH_KEY,
        .device_name = CONFIG_WAKE_DEVICE_NAME,
    };
    microlink_t *ml = microlink_init(&cfg);
    microlink_set_state_callback(ml, on_state, NULL);
    ESP_ERROR_CHECK(microlink_start(ml));

    while (!microlink_is_connected(ml)) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    char ip[16];
    microlink_ip_to_str(microlink_get_vpn_ip(ml), ip);
    ESP_LOGI(TAG, "on tailnet as %s", ip);
}
