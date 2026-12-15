#include "daily_wake.h"

#include <stdlib.h>
#include <sys/param.h>
#include <time.h>

#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usb_wake.h"

static const char *TAG = "daily_wake";

static time_t next_wake_after(time_t now)
{
    struct tm t;
    localtime_r(&now, &t);
    t.tm_hour = CONFIG_WAKE_DAILY_HOUR;
    t.tm_min = 0;
    t.tm_sec = 0;
    t.tm_isdst = -1;
    time_t next = mktime(&t);
    if (next <= now) {
        t.tm_mday += 1;
        t.tm_hour = CONFIG_WAKE_DAILY_HOUR;
        t.tm_isdst = -1;
        next = mktime(&t);
    }
    return next;
}

static void daily_wake_task(void *arg)
{
    while (esp_netif_sntp_sync_wait(pdMS_TO_TICKS(60000)) != ESP_OK) {
        ESP_LOGW(TAG, "clock not synced yet");
    }
    time_t target = next_wake_after(time(NULL));
    struct tm t;
    localtime_r(&target, &t);
    ESP_LOGI(TAG, "clock synced, next wake %04d-%02d-%02d %02d:00", t.tm_year + 1900, t.tm_mon + 1,
             t.tm_mday, t.tm_hour);

    for (;;) {
        time_t now = time(NULL);
        if (now >= target) {
            ESP_LOGI(TAG, "daily wake %s", usb_wake_host() ? "sent" : "failed");
            target = next_wake_after(now);
        }
        // Short sleeps pick up clock corrections from SNTP.
        vTaskDelay(pdMS_TO_TICKS(MIN(target - now, 60) * 1000));
    }
}

void daily_wake_start(void)
{
    setenv("TZ", CONFIG_WAKE_TZ, 1);
    tzset();
    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    ESP_ERROR_CHECK(esp_netif_sntp_init(&cfg));
    xTaskCreate(daily_wake_task, "daily_wake", 4096, NULL, 5, NULL);
}
