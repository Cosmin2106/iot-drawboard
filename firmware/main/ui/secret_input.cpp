#include "ui/secret_input.h"

UIPuzzleInput::UIPuzzleInput(const bool both_pots) :
    UIPotentiometersStatus("INPUT", both_pots ? "Press\n\"Verify\"\nto check" : "Press\n\"Advance\"\nto move", both_pots,
                           true), both_pots_(both_pots) {
}

bool UIPuzzleInput::hasBothPots() const {
    return both_pots_;
}

void UIPuzzleInput::onChangeLeft() {
}

void UIPuzzleInput::onChangeRight() {
}
