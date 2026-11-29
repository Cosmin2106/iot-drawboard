#include "ui/debug_info.h"

#include <cstdio>
#include <sstream>

#include "esp_mac.h"
#include "hw_peripherals.h"
#include "u8g2.h"

UIDebugInfo::UIDebugInfo(portMUX_TYPE& mux, const std::string& title) :
    Canvas(mux, true, title) {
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

    u8g2_SetClipWindow(
        &HWPeripherals::dd,
        0,
        contentTop(),
        u8g2_GetDisplayWidth(&HWPeripherals::dd),
        u8g2_GetDisplayHeight(&HWPeripherals::dd)
    );
    u8g2_SetFont(&HWPeripherals::dd, u8g2_font_5x7_tr);
    u8g2_SetFontPosBaseline(&HWPeripherals::dd);

    std::stringstream bat_ss, pot_ss, trig_ss;
    portENTER_CRITICAL(mux_);
    bat_ss << "Battery: " << HWPeripherals::bat_perc_raw << "%  " << HWPeripherals::bat_v << "V";
    pot_ss << "Pot.: " << HWPeripherals::pot_left_perc << "%  " << HWPeripherals::pot_right_perc << "%";
    trig_ss << "Triggers: " << (HWPeripherals::trigger_left_pressed ? "DOWN" : "up") << "  "
        << (HWPeripherals::trigger_right_pressed ? "DOWN" : "up");
    portEXIT_CRITICAL(mux_);

    const int baseline = contentTop() + (10 + u8g2_GetAscent(&HWPeripherals::dd)
        + u8g2_GetDescent(&HWPeripherals::dd)) / 2 + 4;
    u8g2_DrawStr(&HWPeripherals::dd, 4, baseline, mac_addr_str_.c_str());
    u8g2_DrawStr(&HWPeripherals::dd, 4, baseline + 10, bat_ss.str().c_str());
    u8g2_DrawStr(&HWPeripherals::dd, 4, baseline + 20, pot_ss.str().c_str());
    u8g2_DrawStr(&HWPeripherals::dd, 4, baseline + 30, trig_ss.str().c_str());

    u8g2_SetMaxClipWindow(&HWPeripherals::dd);
    endDraw();
}
