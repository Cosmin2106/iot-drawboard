#pragma once
#include "potentiometers_status.h"

class UIBrightnessSetting : public UIPotentiometersStatus {
    uint8_t brightness_level_ = 0;

public:
    UIBrightnessSetting(portMUX_TYPE& mux, const std::string& title, const std::string& msg);

    void saveBrightnessLevel() const;

    void onChangeLeft() override;

    void onChangeRight() override;
};
