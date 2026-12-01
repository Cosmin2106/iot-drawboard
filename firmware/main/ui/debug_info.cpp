#include "ui/debug_info.h"

#include <cstdio>

#include "esp_mac.h"
#include "hw_peripherals.h"
#include "u8g2.h"

UIDebugInfo::UIDebugInfo() : Canvas(true, "DEBUG") {
    uint8_t mac_addr[6];
    if (ESP_OK != esp_read_mac(mac_addr, ESP_MAC_EFUSE_FACTORY)) {
        mac_addr_str_ = "MAC: unavailable";
        return;
    }
    char mac_text[sizeof("MAC: ff:ff:ff:ff:ff:ff")];
    std::snprintf(mac_text, sizeof(mac_text), "MAC: " MACSTR, MAC2STR(mac_addr));
    mac_addr_str_ = mac_text;
}

void UIDebugInfo::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    u8g2_SetFont(&HWPeripherals::dd, u8g2_font_5x7_tr);
    u8g2_SetFontPosBaseline(&HWPeripherals::dd);

    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const float battery_percent = HWPeripherals::bat_perc_raw;
    const float battery_voltage = HWPeripherals::bat_v;
    const int left_percent = HWPeripherals::pot_left_perc;
    const int right_percent = HWPeripherals::pot_right_perc;
    const bool left_pressed = HWPeripherals::trigger_left_pressed;
    const bool right_pressed = HWPeripherals::trigger_right_pressed;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    char battery_text[48];
    char pot_text[36];
    char trigger_text[sizeof("Triggers: DOWN  DOWN")];
    std::snprintf(
        battery_text,
        sizeof(battery_text),
        "Battery: %.6g%%  %.6gV",
        static_cast<double>(battery_percent), static_cast<double>(battery_voltage)
    );
    std::snprintf(
        pot_text,
        sizeof(pot_text),
        "Pot.: %d%%  %d%%",
        left_percent, right_percent
    );
    std::snprintf(
        trigger_text,
        sizeof(trigger_text),
        "Triggers: %s  %s",
        left_pressed ? "DOWN" : "up", right_pressed ? "DOWN" : "up"
    );

    const int baseline = contentTop() + (10 + u8g2_GetAscent(&HWPeripherals::dd)
        + u8g2_GetDescent(&HWPeripherals::dd)) / 2 + 4;
    u8g2_DrawStr(&HWPeripherals::dd, 4, baseline, mac_addr_str_.c_str());
    u8g2_DrawStr(&HWPeripherals::dd, 4, baseline + 10, battery_text);
    u8g2_DrawStr(&HWPeripherals::dd, 4, baseline + 20, pot_text);
    u8g2_DrawStr(&HWPeripherals::dd, 4, baseline + 30, trigger_text);

    endDraw();
}
