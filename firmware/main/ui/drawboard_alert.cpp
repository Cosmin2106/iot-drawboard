#include "ui/drawboard_alert.h"

#include <cinttypes>
#include <cstdio>

#include "hal_extensions.h"
#include "nvs.h"
#include "nvs_map.h"
#include "driver/gpio.h"
#include "ui/drawboard.h"

UIDrawboardAlert::UIDrawboardAlert() : UIAlert("Save drawing?", "Yes", "No") {
}

void UIDrawboardAlert::onLeftSelected() {
    if (!drawing) {
        return;
    }
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
    nvs_handle_t meta_handle, main_handle;
    uint32_t drawings_ctr = 0;

    if (ESP_OK == nvs_open_from_partition(DRAWINGS_PARTITION, DRAWINGS_META_NAMESPACE, NVS_READWRITE, &meta_handle)) {
        if (
            const auto err = nvs_get_u32(meta_handle, DRAWINGS_META_CTR_KEY, &drawings_ctr);
            (err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND) &&
            ESP_OK == nvs_open_from_partition(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_READWRITE, &main_handle)
        ) {
            if (drawings_ctr == UINT32_MAX - 2) {
                drawings_ctr = 0;
            }
            char dyn_key[11];
            std::snprintf(dyn_key, sizeof(dyn_key), drawings_ctr < 999 ? "%03" PRIu32 : "%10" PRIu32, drawings_ctr);

            uint16_t drawings_count = 0;
            if (
                const auto count_err = nvs_get_u16(meta_handle, DRAWINGS_META_CNT, &drawings_count);
                count_err != ESP_ERR_NVS_NOT_FOUND
            ) {
                ESP_ERROR_CHECK(count_err);
            }

            ESP_ERROR_CHECK(nvs_set_blob(main_handle, dyn_key, drawing->data(), drawing->size()));
            ESP_ERROR_CHECK(nvs_commit(main_handle));
            ESP_ERROR_CHECK(nvs_set_u32(meta_handle, DRAWINGS_META_CTR_KEY, drawings_ctr + 1));
            ESP_ERROR_CHECK(nvs_set_u16(meta_handle, DRAWINGS_META_CNT, drawings_count + 1));
            ESP_ERROR_CHECK(nvs_commit(meta_handle));
            nvs_close(main_handle);
        }
        nvs_close(meta_handle);
    }
    drawing.reset();
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));
}

void UIDrawboardAlert::onRightSelected() {
    drawing.reset();
}
