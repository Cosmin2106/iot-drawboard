#include "ui/brightness.h"

#include <algorithm>

#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"
#include "u8g2.h"

static constexpr char DWStartMessage[] = "Press \"Select\"\nto start";
static constexpr char FollowupMessage[] = "Adjust screen\nbrightness";

UIBrightnessSetting::UIBrightnessSetting() :
    UIPotentiometersStatus("BRIGHT.", DWStartMessage, false, true) {
}

void UIBrightnessSetting::startSetting() {
    if (setting_active_) {
        return;
    }
    setting_active_ = true;
    setMessage(FollowupMessage);
    onChangeRight();
}

void UIBrightnessSetting::stopSetting() {
    if (!setting_active_) {
        return;
    }
    saveBrightnessLevel();
    setting_active_ = false;
    setMessage(DWStartMessage);
}

void UIBrightnessSetting::saveBrightnessLevel() const {
    nvs_handle_t handle;
    if (ESP_OK == nvs_open(BRIGHTNESS_NAMESPACE, NVS_READWRITE, &handle)) {
        ESP_ERROR_CHECK(nvs_set_u8(handle, BRIGHTNESS_KEY, brightness_level_));
        ESP_ERROR_CHECK(nvs_commit(handle));
        nvs_close(handle);
    }
}

void UIBrightnessSetting::onChangeLeft() {
}

void UIBrightnessSetting::onChangeRight() {
    if (!setting_active_) {
        return;
    }

    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const int right_perc = HWPeripherals::pot_right_perc;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    brightness_level_ = std::max(1, right_perc * 255 / 100);
    u8g2_SetContrast(&HWPeripherals::dd, brightness_level_);
}
