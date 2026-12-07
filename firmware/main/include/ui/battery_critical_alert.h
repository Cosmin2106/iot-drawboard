#pragma once

#include "alert.h"

class UIBatteryCriticalAlert : public UIAlert {
public:
    UIBatteryCriticalAlert() : UIAlert("Battery critical", "Damn", "Crazy") {
    }

    void onLeftSelected() override {
    }

    void onRightSelected() override {
    }
};
