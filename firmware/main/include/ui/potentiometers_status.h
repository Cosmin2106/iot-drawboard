#pragma once

#include "canvas.h"

class UIPotentiometersStatus : public Canvas {
    std::string message_;
    bool left_, right_;
    int old_pot_left_perc_ = -1;
    int old_pot_right_perc_ = -1;

protected:
    void setMessage(const char* message) { message_ = message; }

public:
    UIPotentiometersStatus(portMUX_TYPE& mux, const std::string& title, std::string msg, bool monitor_left,
                           bool monitor_right);

    void draw() override;

    virtual void onChangeLeft() = 0;

    virtual void onChangeRight() = 0;
};
