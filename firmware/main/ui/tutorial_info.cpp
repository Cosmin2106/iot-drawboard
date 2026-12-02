#include "ui/tutorial_info.h"

#include <algorithm>
#include <utility>

#include "hw_peripherals.h"
#include "u8g2.h"

UITutorialInfo::UITutorialInfo(std::string msg) : Canvas(true, "TUTORIAL"), message_(std::move(msg)) {
}

void UITutorialInfo::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    u8g2_SetFont(&HWPeripherals::dd, u8g2_font_6x13_tr);
    u8g2_SetFontPosBaseline(&HWPeripherals::dd);
    const int height = u8g2_GetDisplayHeight(&HWPeripherals::dd);
    const auto ascent = u8g2_GetAscent(&HWPeripherals::dd);
    const auto descent = u8g2_GetDescent(&HWPeripherals::dd);
    const int line_height = ascent - descent + 1;
    int y = std::max(
        contentTop() + ascent,
        (contentTop() + height + ascent + descent - std::ranges::count(message_, '\n') * line_height) / 2
    );

    for (std::string::size_type start = 0; start < message_.size() && y < height; y += line_height) {
        u8g2_DrawUTF8(&HWPeripherals::dd, 0, y, message_.c_str() + start);
        const auto newline = message_.find('\n', start);
        if (newline == std::string::npos) {
            break;
        }
        start = newline + 1;
    }

    endDraw();
}
