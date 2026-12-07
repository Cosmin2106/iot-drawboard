#pragma once

#include "alert.h"

class UIStorageFullAlert : public UIAlert {
public:
    UIStorageFullAlert() : UIAlert("Storage is full!", "Free", "Cancel") {
    }

    void onLeftSelected() override {
    }

    void onRightSelected() override {
    }
};
