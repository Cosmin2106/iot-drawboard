#include "ui/download.h"

#include <algorithm>
#include <string_view>

#include "utils/download_utils.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "freertos/task.h"
#include "hw_peripherals.h"
#include "nvs.h"
#include "u8g2.h"

static constexpr uint32_t DownloadTaskStackSize = 8192;
static constexpr char DWStartMessage[] = "Press \"Select\"\nto start hotspot";
static constexpr char DWLoadingMessage[] = "Loading ...";
static constexpr char DWStoppingMessage[] = "Stopping ...";

UIDownload::UIDownload() : Canvas(true, "DOWNLOAD") {
}

void UIDownload::startServer() {
    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    if (HWPeripherals::server_state != HWPeripherals::SERVER_OFF) {
        portEXIT_CRITICAL(&HWPeripherals::srv_mux);
        return;
    }

    HWPeripherals::server_state = HWPeripherals::SERVER_INITIALIZING;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    draw(); // Update intermediate UI text
    if (pdPASS != xTaskCreate(download_task, "download", DownloadTaskStackSize, nullptr, 2, &dw_task_handle_)) {
        std::abort();
    }
}

void UIDownload::stopServer() {
    if (!dw_task_handle_) {
        return;
    }
    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    HWPeripherals::server_state = HWPeripherals::SERVER_STOPPING;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);

    xTaskNotifyGive(dw_task_handle_);
    dw_task_handle_ = nullptr;
}

void UIDownload::draw() {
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

    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    const auto state = HWPeripherals::server_state;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);

    auto display_text = [&](const std::string& text_src) {
        std::string_view text(text_src);
        std::string line;

        int y = std::max(
            contentTop() + ascent,
            (contentTop() + height + ascent + descent) / 2 - std::ranges::count(text, '\n') * line_height / 2
        );

        while (y < height && !text.empty()) {
            const auto delimiter = text.find('\n');
            line.assign(text.substr(0, delimiter));
            u8g2_DrawStr(&HWPeripherals::dd, 4, y, line.c_str());
            if (delimiter == std::string_view::npos) {
                break;
            }
            text.remove_prefix(delimiter + 1);
            y += line_height;
        }
    };

    switch (state) {
    case HWPeripherals::SERVER_OFF: {
        display_text(DWStartMessage);
        break;
    }
    case HWPeripherals::SERVER_INITIALIZING:
        display_text(DWLoadingMessage);
        break;
    case HWPeripherals::SERVER_RUNNING:
        display_text("Wi-Fi: " + SSID + "\nPass: " + PWD + "\nURL: http://10.0.0.1");
        break;
    case HWPeripherals::SERVER_STOPPING:
        display_text(DWStoppingMessage);
        break;
    default:
        display_text("Error: " + std::to_string(err_line) + "-" + std::to_string(err_code));
        break;
    }

    endDraw();
}
