#include "ui/drawboard_alert.h"

UIDrawboardAlert::UIDrawboardAlert(std::string title, std::string left_button, std::string right_button) :
    UIAlert(std::move(title), std::move(left_button), std::move(right_button)) {
}

void UIDrawboardAlert::onLeftSelected() {
}

void UIDrawboardAlert::onRightSelected() {
}
