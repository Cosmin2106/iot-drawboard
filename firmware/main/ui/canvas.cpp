#include "ui/canvas.h"

#include <algorithm>
#include <utility>

#include "hw_peripherals.h"

Canvas::Canvas(const bool topbar_on, std::string title) : topbar_on_(topbar_on), title_(std::move(title)) {
}

void Canvas::focus(const bool focused) {
    focused_ = focused;
}

void Canvas::beginDraw() const {
    u8g2_SetFontMode(&HWPeripherals::dd, 1);
    u8g2_ClearBuffer(&HWPeripherals::dd);
    u8g2_SetDrawColor(&HWPeripherals::dd, 1);

    if (topbar_on_) {
        portENTER_CRITICAL(&HWPeripherals::hw_mux);
        const float bat_perc = HWPeripherals::bat_perc_raw;
        portEXIT_CRITICAL(&HWPeripherals::hw_mux);

        u8g2_SetFont(&HWPeripherals::dd, u8g2_font_9x15B_tr);
        const int x = u8g2_GetDisplayWidth(&HWPeripherals::dd) -
            u8g2_GetStrWidth(&HWPeripherals::dd, title_.c_str());
        u8g2_DrawStr(&HWPeripherals::dd, bat_perc > -1 ? x - 10 : x / 2, 14, title_.c_str());
        if (bat_perc > -1) {
            u8g2_SetFont(&HWPeripherals::dd, u8g2_font_waffle_t_all);
            u8g2_DrawGlyph(&HWPeripherals::dd, 4, 13, 0xe242 + std::clamp(static_cast<int>(bat_perc), 1, 99) / 10);
            u8g2_SetFont(&HWPeripherals::dd, u8g2_font_6x10_tr);
            u8g2_DrawStr(
                &HWPeripherals::dd,
                20,
                13,
                (std::to_string(std::min(static_cast<int>(bat_perc), 100)) + "%").c_str()
            );
        }
        u8g2_DrawHLine(&HWPeripherals::dd, 0, TopbarHeight, u8g2_GetDisplayWidth(&HWPeripherals::dd));
    }

    u8g2_SetClipWindow(
        &HWPeripherals::dd,
        0,
        contentTop(),
        u8g2_GetDisplayWidth(&HWPeripherals::dd),
        u8g2_GetDisplayHeight(&HWPeripherals::dd)
    );
}

void Canvas::endDraw() const {
    u8g2_SetMaxClipWindow(&HWPeripherals::dd);
    u8g2_SendBuffer(&HWPeripherals::dd);
}

void Canvas::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();
    endDraw();
}
