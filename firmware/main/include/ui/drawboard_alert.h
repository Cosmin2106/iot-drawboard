#pragma once

#include "alert.h"

class UIDrawboardAlert : public UIAlert {

public:
    UIDrawboardAlert(std::string title, std::string left_button, std::string right_button);

    void onLeftSelected() override;

    void onRightSelected() override;
};
