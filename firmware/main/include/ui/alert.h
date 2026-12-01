#pragma once

#include "ui/canvas.h"

class UIAlert : public Canvas {
    static constexpr int Padding = 1;

    std::string left_button_;
    std::string right_button_;

public:
    UIAlert(std::string title, std::string left_button, std::string right_button);

    virtual void onLeftSelected() = 0;

    virtual void onRightSelected() = 0;

    void draw() override;
};
