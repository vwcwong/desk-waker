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

bool usb_wake_host(void)
{
    if (tud_suspended()) {
        bool ok = tud_remote_wakeup();
        ESP_LOGI(TAG, "host suspended, remote wakeup %s", ok ? "sent" : "refused (wakeup not armed by host)");
        return ok;
    }
    if (!tud_hid_ready()) {
        ESP_LOGW(TAG, "HID not ready (not enumerated?)");
        return false;
    }
    // Host is awake: tap Shift so a blanked display/screensaver also wakes.
    tud_hid_keyboard_report(0, KEYBOARD_MODIFIER_LEFTSHIFT, NULL);
    vTaskDelay(pdMS_TO_TICKS(20));
    tud_hid_keyboard_report(0, 0, NULL);
    ESP_LOGI(TAG, "host awake, sent Shift tap");
    return true;
}
