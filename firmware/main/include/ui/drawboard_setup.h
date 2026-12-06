#pragma once

#include <utility>

#include "potentiometers_status.h"

class UIMultiplayer;

class UIDrawboardSetup : public UIPotentiometersStatus {
    const UIMultiplayer* multiplayer_;
    int cursor_start_x_ = 0;
    int cursor_start_y_ = 0;

    static int cursorPosition(const int percentage, const int extent) { return percentage * extent / 100; }

public:
    explicit UIDrawboardSetup(const UIMultiplayer* multiplayer = nullptr);

    void stopServer() const;

    std::pair<int, int> captureStartCursor(int left_perc, int right_perc);

    void onChangeLeft() override;

    void onChangeRight() override;
};
