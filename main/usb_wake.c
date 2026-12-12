#include "usb_wake.h"

#include "class/hid/hid_device.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tinyusb.h"

static const char *TAG = "usb_wake";

static const uint8_t hid_report_descriptor[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(),
};

static const char *string_descriptor[] = {
    (const char[]){0x09, 0x04},
    "DeskWaker",
    "Desk Waker",
    "000001",
    "Wake keyboard",
};

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN)

static const uint8_t configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, CONFIG_TOTAL_LEN, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
    TUD_HID_DESCRIPTOR(0, 4, HID_ITF_PROTOCOL_KEYBOARD, sizeof(hid_report_descriptor), 0x81, 8, 10),
};

uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance)
{
    return hid_report_descriptor;
}

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                               uint8_t *buffer, uint16_t reqlen)
{
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                           uint8_t const *buffer, uint16_t bufsize)
{
}

void usb_wake_init(void)
{
    const tinyusb_config_t cfg = {
        .device_descriptor = NULL,
        .string_descriptor = string_descriptor,
        .string_descriptor_count = sizeof(string_descriptor) / sizeof(string_descriptor[0]),
        .external_phy = false,
        .configuration_descriptor = configuration_descriptor,
    };
    ESP_ERROR_CHECK(tinyusb_driver_install(&cfg));
}

static bool wait_hid_ready(TickType_t timeout)
{
    TickType_t start = xTaskGetTickCount();
    while (!tud_hid_ready()) {
        if (xTaskGetTickCount() - start >= timeout) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    return true;
}

static bool tap_shift(void)
{
    if (!tud_hid_keyboard_report(0, KEYBOARD_MODIFIER_LEFTSHIFT, NULL)) {
        ESP_LOGW(TAG, "Shift press report not sent");
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(20));
    // The press report may still be in flight; sending before it completes drops the release.
    if (!wait_hid_ready(pdMS_TO_TICKS(500)) || !tud_hid_keyboard_report(0, 0, NULL)) {
        ESP_LOGE(TAG, "Shift release report not sent, key may be held");
        return false;
    }
    return true;
}

static TaskHandle_t resume_tap_task;

// Some hosts resume with the display still off; a keypress once the bus is back turns it on.
static void tap_after_resume(void *arg)
{
    if (wait_hid_ready(pdMS_TO_TICKS(10000))) {
        ESP_LOGI(TAG, "host resumed, Shift tap %s", tap_shift() ? "sent" : "failed");
    } else {
        ESP_LOGW(TAG, "host did not resume within 10 s");
    }
    resume_tap_task = NULL;
    vTaskDelete(NULL);
}

bool usb_wake_host(void)
{
    if (tud_suspended()) {
        bool ok = tud_remote_wakeup();
        ESP_LOGI(TAG, "host suspended, remote wakeup %s", ok ? "sent" : "refused (wakeup not armed by host)");
        if (ok && resume_tap_task == NULL) {
            xTaskCreate(tap_after_resume, "resume_tap", 3072, NULL, 5, &resume_tap_task);
        }
        return ok;
    }
    if (!tud_hid_ready()) {
        ESP_LOGW(TAG, "HID not ready (not enumerated?)");
        return false;
    }
    // Host is awake: tap Shift so a blanked display/screensaver also wakes.
    if (!tap_shift()) {
        return false;
    }
    ESP_LOGI(TAG, "host awake, sent Shift tap");
    return true;
}
