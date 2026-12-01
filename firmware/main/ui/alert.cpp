#include "ui/alert.h"

#include "hw_peripherals.h"
#include "u8g2.h"

UIAlert::UIAlert(std::string title, std::string left_button, std::string right_button) :
    Canvas(false, std::move(title)), left_button_(std::move(left_button)), right_button_(std::move(right_button)) {
}

void UIAlert::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const int left_selected_ = HWPeripherals::pot_left_perc <= 50;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    constexpr auto selected_flags = U8G2_BTN_HCENTER | U8G2_BTN_BW1 | U8G2_BTN_INV;
    u8g2_SetFont(&HWPeripherals::dd, u8g2_font_7x13B_tr);
    u8g2_DrawUTF8Line(&HWPeripherals::dd, 0, 26, u8g2_GetDisplayWidth(&HWPeripherals::dd), title_.c_str(), 0, 0);
    u8g2_SetFont(&HWPeripherals::dd, u8g2_font_7x13_tr);
    u8g2_DrawButtonUTF8(
        &HWPeripherals::dd, u8g2_GetDisplayWidth(&HWPeripherals::dd) / 4, 50,
        left_selected_ ? selected_flags : U8G2_BTN_HCENTER, 40, 3, 2, left_button_.c_str()
    );
    u8g2_DrawButtonUTF8(
        &HWPeripherals::dd, u8g2_GetDisplayWidth(&HWPeripherals::dd) * 3 / 4, 50,
        left_selected_ ? U8G2_BTN_HCENTER : selected_flags, 40, 3, 2, right_button_.c_str()
    );

    u8g2_DrawHLine(&HWPeripherals::dd, Padding, Padding, u8g2_GetDisplayWidth(&HWPeripherals::dd) - 2 * Padding);
    u8g2_DrawHLine(&HWPeripherals::dd, Padding, u8g2_GetDisplayHeight(&HWPeripherals::dd) - Padding,
                   u8g2_GetDisplayWidth(&HWPeripherals::dd) - 2 * Padding);
    u8g2_DrawVLine(&HWPeripherals::dd, Padding, Padding, u8g2_GetDisplayHeight(&HWPeripherals::dd) - 2 * Padding);
    u8g2_DrawVLine(&HWPeripherals::dd, u8g2_GetDisplayWidth(&HWPeripherals::dd) - Padding, Padding,
                   u8g2_GetDisplayHeight(&HWPeripherals::dd) - 2 * Padding + 1);

    endDraw();
}
