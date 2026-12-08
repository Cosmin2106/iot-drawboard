#include "ui/splash_screen.h"

#include <algorithm>
#include <utility>

#include "hw_peripherals.h"
#include "u8g2.h"

UISplashScreen::UISplashScreen(std::string msg) : Canvas(false), message_(std::move(msg)) {
}

void UISplashScreen::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    u8g2_SetFont(&HWPeripherals::dd, u8g2_font_7x13B_tr);
    u8g2_SetFontPosBaseline(&HWPeripherals::dd);
    const int width = u8g2_GetDisplayWidth(&HWPeripherals::dd);
    const int height = u8g2_GetDisplayHeight(&HWPeripherals::dd);
    const auto ascent = u8g2_GetAscent(&HWPeripherals::dd);
    const auto descent = u8g2_GetDescent(&HWPeripherals::dd);
    const int line_height = ascent - descent + 1;
    const int line_breaks = std::ranges::count(message_, '\n');
    int y = std::max<int>(ascent, (height + ascent + descent - line_breaks * line_height) / 2);

    for (std::string::size_type start = 0; start < message_.size() && y < height; y += line_height) {
        u8g2_DrawUTF8Line(&HWPeripherals::dd, 0, y, width, message_.c_str() + start, 0, 0);
        const auto newline = message_.find('\n', start);
        if (newline == std::string::npos) {
            break;
        }
        start = newline + 1;
    }

    endDraw();
}
