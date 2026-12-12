#include <string.h>

#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "microlink.h"
#include "nvs_flash.h"
#include "usb_wake.h"
#include "wifi.h"

static const char *TAG = "desk_waker";

_Static_assert(sizeof(CONFIG_WAKE_WIFI_SSID) > 1, "set CONFIG_WAKE_WIFI_SSID in sdkconfig.credentials");
_Static_assert(sizeof(CONFIG_WAKE_TS_AUTH_KEY) > 1, "set CONFIG_WAKE_TS_AUTH_KEY in sdkconfig.credentials");

#define TAILNET_TIMEOUT_MS (2 * 60 * 1000)

static void restart(const char *reason)
{
    ESP_LOGE(TAG, "%s, restarting", reason);
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
}

static void on_state(microlink_t *ml, microlink_state_t state, void *ctx)
{
    if (state == ML_STATE_AUTH_FAILED) {
        ESP_LOGE(TAG, "Tailscale auth failed: auth key rejected or node key expired");
    }
}

static void on_packet(microlink_udp_socket_t *sock, uint32_t src_ip, uint16_t src_port,
                      const uint8_t *data, size_t len, void *ctx)
{
    char src[16];
    microlink_ip_to_str(src_ip, src);

    const char *secret = CONFIG_WAKE_SECRET;
    size_t secret_len = strlen(secret);
    while (len > 0 && (data[len - 1] == '\n' || data[len - 1] == '\r')) {
        len--;
    }
    if (len != secret_len || memcmp(data, secret, len) != 0) {
        ESP_LOGW(TAG, "ignored %u-byte packet from %s", (unsigned)len, src);
        return;
    }

    ESP_LOGI(TAG, "wake request from %s", src);
    const char *reply = usb_wake_host() ? "ok\n" : "failed\n";
    microlink_udp_send(sock, src_ip, src_port, reply, strlen(reply));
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
    if (ml == NULL) {
        restart("MicroLink init failed");
    }
    microlink_set_state_callback(ml, on_state, NULL);
    ESP_ERROR_CHECK(microlink_start(ml));

    TickType_t start = xTaskGetTickCount();
    while (!microlink_is_connected(ml)) {
        if (xTaskGetTickCount() - start >= pdMS_TO_TICKS(TAILNET_TIMEOUT_MS)) {
            restart("not on tailnet after 2 minutes");
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    char ip[16];
    microlink_ip_to_str(microlink_get_vpn_ip(ml), ip);

    microlink_udp_socket_t *sock = microlink_udp_create(ml, CONFIG_WAKE_UDP_PORT);
    if (sock == NULL) {
        restart("UDP socket create failed");
    }
    microlink_udp_set_rx_callback(sock, on_packet, NULL);
    ESP_LOGI(TAG, "on tailnet as %s, listening on UDP %d", ip, CONFIG_WAKE_UDP_PORT);
}
