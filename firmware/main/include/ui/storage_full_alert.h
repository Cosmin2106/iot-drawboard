#pragma once

#include "alert.h"

class UIStorageFullAlert : public UIAlert {
    Canvas& drawboard_screen_;
    bool (*drawings_full_)();

public:
    UIStorageFullAlert(Canvas& drawboard_screen, bool (*drawings_full)());

    Canvas& destination();

    void onLeftSelected() override {}

    void onRightSelected() override {}
};
