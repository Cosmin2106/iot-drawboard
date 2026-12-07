#include "ui/secret_input.h"

UIPuzzleInput::UIPuzzleInput(const bool both_pots) :
    UIPotentiometersStatus("INPUT", "Press\n\"Verify\"\nto check", both_pots, true), both_pots_(both_pots) {
}

bool UIPuzzleInput::hasBothPots() const {
    return both_pots_;
}

void UIPuzzleInput::onChangeLeft() {
}

void UIPuzzleInput::onChangeRight() {
}
