#include "ui/drawboard.h"

#include <cstdio>

#include "hw_peripherals.h"
#include "u8g2.h"

UIDrawboard::UIDrawboard() : Canvas(false, "") {
}

void UIDrawboard::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    char cursor_text[32];
    std::snprintf(cursor_text, sizeof(cursor_text), "X: %d Y: %d", cursor_.first, cursor_.second);
    u8g2_SetFont(&HWPeripherals::dd, u8g2_font_6x13_tr);
    u8g2_SetFontPosBaseline(&HWPeripherals::dd);
    u8g2_DrawStr(&HWPeripherals::dd, 4, 14, cursor_text);

    endDraw();
}
