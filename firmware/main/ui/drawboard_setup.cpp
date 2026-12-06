#include "ui/drawboard_setup.h"

#include "hw_peripherals.h"
#include "ui/multiplayer.h"
#include "u8g2.h"

UIDrawboardSetup::UIDrawboardSetup(const UIMultiplayer* multiplayer) :
    UIPotentiometersStatus("SETUP", "Press\n\"Select\"\nto start", true, true), multiplayer_(multiplayer) {
}

void UIDrawboardSetup::stopServer() const {
    if (multiplayer_) {
        multiplayer_->stopServer();
    }
}

std::pair<int, int> UIDrawboardSetup::captureStartCursor(const int left_perc, const int right_perc) {
    cursor_start_x_ = cursorPosition(left_perc, u8g2_GetDisplayWidth(&HWPeripherals::dd));
    cursor_start_y_ = cursorPosition(right_perc, u8g2_GetDisplayHeight(&HWPeripherals::dd));
    return {cursor_start_x_, cursor_start_y_};
}

void UIDrawboardSetup::onChangeLeft() {
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const int left_perc = HWPeripherals::pot_left_perc;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    cursor_start_x_ = cursorPosition(left_perc, u8g2_GetDisplayWidth(&HWPeripherals::dd));
}

void UIDrawboardSetup::onChangeRight() {
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const int right_perc = HWPeripherals::pot_right_perc;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    cursor_start_y_ = cursorPosition(right_perc, u8g2_GetDisplayHeight(&HWPeripherals::dd));
}
