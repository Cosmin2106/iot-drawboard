#include "ui/potentiometers_status.h"

#include <algorithm>
#include <string_view>
#include <utility>

#include "hw_peripherals.h"
#include "u8g2.h"

UIPotentiometersStatus::UIPotentiometersStatus(const std::string& title, std::string msg, const bool monitor_left,
                                               const bool monitor_right) :
    Canvas(true, title), message_(std::move(msg)), left_(monitor_left), right_(monitor_right) {
}

void UIPotentiometersStatus::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    constexpr int Radius = 20;
    constexpr int CenterXLeft = 20;
    constexpr int CenterYLeft = 45;
    constexpr int CenterXRight = 107;
    constexpr int CenterYRight = 45;
    constexpr int ArcStart = 224;
    constexpr int ArcEnd = 160;
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const int left_perc = HWPeripherals::pot_left_perc;
    const int right_perc = HWPeripherals::pot_right_perc;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    u8g2_SetFont(&HWPeripherals::dd, u8g2_font_5x7_tr);
    u8g2_SetFontPosBaseline(&HWPeripherals::dd);

    if (left_) {
        if (old_pot_left_perc_ != left_perc) {
            onChangeLeft();
            old_pot_left_perc_ = left_perc;
        }

        if (left_perc > 0) {
            for (int i = 1; i < Radius; i++) {
                u8g2_DrawArc(
                    &HWPeripherals::dd,
                    CenterXLeft,
                    CenterYLeft,
                    i,
                    static_cast<uint8_t>(ArcEnd - (256 + ArcEnd - ArcStart) * left_perc / 100),
                    ArcEnd
                );
            }
            u8g2_DrawPixel(&HWPeripherals::dd, CenterXLeft, CenterYLeft);
        }
        u8g2_DrawArc(&HWPeripherals::dd, CenterXLeft, CenterYLeft, Radius, ArcStart, ArcEnd);
        u8g2_DrawStr(
            &HWPeripherals::dd,
            CenterXLeft - u8g2_GetStrWidth(&HWPeripherals::dd, std::to_string(left_perc).c_str()) / 2,
            CenterYLeft + 15,
            std::to_string(left_perc).c_str()
        );
    }

    if (right_) {
        if (old_pot_right_perc_ != right_perc) {
            onChangeRight();
            old_pot_right_perc_ = right_perc;
        }

        if (right_perc > 0) {
            for (int i = 1; i < Radius; i++) {
                u8g2_DrawArc(
                    &HWPeripherals::dd,
                    CenterXRight,
                    CenterYRight,
                    i,
                    static_cast<uint8_t>(ArcEnd - (256 + ArcEnd - ArcStart) * right_perc / 100),
                    ArcEnd
                );
            }
            u8g2_DrawPixel(&HWPeripherals::dd, CenterXRight, CenterYRight);
        }
        u8g2_DrawArc(&HWPeripherals::dd, CenterXRight, CenterYRight, Radius, ArcStart, ArcEnd);
        u8g2_DrawStr(
            &HWPeripherals::dd,
            CenterXRight - u8g2_GetStrWidth(&HWPeripherals::dd, std::to_string(right_perc).c_str()) / 2,
            CenterYRight + 15,
            std::to_string(right_perc).c_str()
        );
    }

    if (left_ || right_) {
        const int left_edge = left_ ? CenterXLeft + Radius + 1 : 0;
        const int right_edge = right_ ? CenterXRight - Radius : u8g2_GetDisplayWidth(&HWPeripherals::dd);
        const int height = u8g2_GetDisplayHeight(&HWPeripherals::dd);

        if (left_ && right_) {
            u8g2_SetFont(&HWPeripherals::dd, u8g2_font_5x7_tr);
        }
        else {
            u8g2_SetFont(&HWPeripherals::dd, u8g2_font_6x13_tr);
        }

        const auto ascent = u8g2_GetAscent(&HWPeripherals::dd);
        const auto descent = u8g2_GetDescent(&HWPeripherals::dd);
        const int line_height = ascent - descent + 1;
        int y = std::max(
            contentTop() + ascent,
            CenterYLeft + (ascent + descent) / 2 - std::ranges::count(message_, '\n') * line_height / 2
        );
        std::string_view text(message_);
        std::string line;

        u8g2_SetClipWindow(&HWPeripherals::dd, left_edge, contentTop(), right_edge, height);
        while (y < height && !text.empty()) {
            const auto delimiter = text.find('\n');
            line.assign(text.substr(0, delimiter));
            u8g2_DrawStr(&HWPeripherals::dd, left_edge, y, line.c_str());
            if (delimiter == std::string_view::npos) {
                break;
            }
            text.remove_prefix(delimiter + 1);
            y += line_height;
        }
    }

    endDraw();
}
