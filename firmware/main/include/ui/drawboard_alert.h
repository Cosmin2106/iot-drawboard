#pragma once

#include "alert.h"

class UIDrawboardAlert : public UIAlert {
public:
    UIDrawboardAlert();

    void onLeftSelected() override;

    void onRightSelected() override;
};
