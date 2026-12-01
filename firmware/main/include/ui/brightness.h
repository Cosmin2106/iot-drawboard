#pragma once

#include "potentiometers_status.h"

class UIBrightnessSetting : public UIPotentiometersStatus {
    bool setting_active_ = false;
    uint8_t brightness_level_ = 0;

public:
    explicit UIBrightnessSetting();

    void startSetting();

    void stopSetting();

    void saveBrightnessLevel() const;

    void onChangeLeft() override;

    void onChangeRight() override;
};
