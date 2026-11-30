#include "ui/brightness.h"

#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"
#include "u8g2.h"

UIBrightnessSetting::UIBrightnessSetting(portMUX_TYPE& mux, const std::string& title, const std::string& msg) :
    UIPotentiometersStatus(mux, title, msg, false, true) {
}

void UIBrightnessSetting::saveBrightnessLevel() const {
    nvs_handle_t handle;
    if (nvs_open(BRIGHTNESS_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK) {
        nvs_set_u8(handle, BRIGHTNESS_KEY, brightness_level_);
        nvs_commit(handle);
        nvs_close(handle);
    }
}

void UIBrightnessSetting::onChangeLeft() {
}

void UIBrightnessSetting::onChangeRight() {
    portENTER_CRITICAL(mux_);
    const int right_perc = HWPeripherals::pot_right_perc;
    portEXIT_CRITICAL(mux_);

    brightness_level_ = std::max(1, right_perc * 255 / 100);
    u8g2_SetContrast(&HWPeripherals::dd, brightness_level_);
}
