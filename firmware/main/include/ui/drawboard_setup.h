#pragma once

#include <utility>

#include "potentiometers_status.h"

class UIDrawboardSetup : public UIPotentiometersStatus {
    int cursor_start_x_ = 0;
    int cursor_start_y_ = 0;

    static int cursorPosition(const int percentage, const int extent) { return percentage * extent / 100; }

public:
    UIDrawboardSetup();

    std::pair<int, int> captureStartCursor(int left_perc, int right_perc);

    void onChangeLeft() override;

    void onChangeRight() override;
};
