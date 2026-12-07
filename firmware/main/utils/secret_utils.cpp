#include "utils/secret_utils.h"

#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"

bool secret_step0() {
    nvs_handle_t handle;
    if (ESP_OK != nvs_open(PUZZLE_NAMESPACE, NVS_READWRITE, &handle)) {
        return false;
    }
    uint8_t clicked = 0;
    const auto click_err = nvs_get_u8(handle, PUZZLE_BTN_STEP1_KEY, &clicked);
    if ((click_err == ESP_ERR_NVS_NOT_FOUND || (click_err == ESP_OK && clicked == 0)) &&
        ESP_OK == nvs_set_u8(handle, PUZZLE_BTN_STEP1_KEY, 1)) {
        nvs_commit(handle);
    }
    nvs_close(handle);
    if (click_err != ESP_OK || clicked == 0) {
        return false;
    }

    if (ESP_OK != nvs_open(TUTORIAL_NAMESPACE, NVS_READONLY, &handle)) {
        return false;
    }
    uint8_t tutorial = 1;
    const auto err = nvs_get_u8(handle, TUTORIAL_KEY1, &tutorial);
    nvs_close(handle);
    if (err != ESP_OK || tutorial != 2) {
        return false;
    }

    nvs_iterator_t drawing = nullptr;
    const bool has_drawing = ESP_OK == nvs_entry_find(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_TYPE_BLOB, &drawing);
    nvs_release_iterator(drawing);
    return has_drawing;
}

bool verify_step1() {
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const bool correct = HWPeripherals::pot_left_perc == 27 && HWPeripherals::pot_right_perc == 58;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);
    return correct;
}
