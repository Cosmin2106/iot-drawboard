#include "ui/download.h"

#include <algorithm>
#include <sstream>

#include "hal_extensions.h"
#include "hw_peripherals.h"
#include "u8g2.h"
#include "driver/gpio.h"

static constexpr char StartMessage[] = "Press \"Select\"\nto start hotspot";

UIDownload::UIDownload(portMUX_TYPE& mux) : Canvas(mux, true, "DOWNLOAD") {
}

void UIDownload::startServer() {
    // TODO: start server on in a separate task
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
}

void UIDownload::stopServer() {
    // TODO: stop task
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));
}

void UIDownload::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    if (!server_active_) {
        u8g2_SetFont(&HWPeripherals::dd, u8g2_font_6x13_tr);
        u8g2_SetFontPosBaseline(&HWPeripherals::dd);

        const int height = u8g2_GetDisplayHeight(&HWPeripherals::dd);
        const auto ascent = u8g2_GetAscent(&HWPeripherals::dd);
        const auto descent = u8g2_GetDescent(&HWPeripherals::dd);
        const int line_height = ascent - descent + 1;
        int y = std::max(
            contentTop() + ascent,
            (contentTop() + height + ascent + descent) / 2 - std::ranges::count(StartMessage, '\n') * line_height / 2
        );
        std::istringstream text(StartMessage);
        std::string line;
        while (y < height && std::getline(text, line)) {
            u8g2_DrawStr(&HWPeripherals::dd, 4, y, line.c_str());
            y += line_height;
        }
    }

    endDraw();
}
