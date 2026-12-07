#pragma once

#include "potentiometers_status.h"

class UIPuzzleInput : public UIPotentiometersStatus {
    bool both_pots_;

public:
    explicit UIPuzzleInput(bool both_pots);

    [[nodiscard]] bool hasBothPots() const;

    void onChangeLeft() override;

    void onChangeRight() override;
};
