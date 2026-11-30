#include "ui/download.h"

#include <algorithm>
#include <cstring>
#include <string_view>

#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "freertos/task.h"
#include "hal_extensions.h"
#include "hw_peripherals.h"
#include "u8g2.h"
#include "driver/gpio.h"

#define SRV_ERROR_CHECK(x) do { \
    if (x != ESP_OK) { \
        portENTER_CRITICAL(srv_mux); \
        server_state = SERVER_ERROR; \
        portEXIT_CRITICAL(srv_mux); \
        return; \
    } \
} while (0)

static constexpr char StartMessage[] = "Press \"Select\"\nto start hotspot";
static std::string SSID = "DRAW_1234";
static std::string PWD = "98765432";

static void download_task(void*) {
    SRV_ERROR_CHECK(esp_netif_init());
    SRV_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t wifi_init = WIFI_INIT_CONFIG_DEFAULT();
    SRV_ERROR_CHECK(esp_wifi_init(&wifi_init));

    wifi_config_t wifi_config{};
    std::memcpy(wifi_config.ap.ssid, SSID.c_str(), SSID.length());
    std::memcpy(wifi_config.ap.password, PWD.c_str(), PWD.length());
    wifi_config.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK;
    wifi_config.ap.max_connection = 5;

    SRV_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    SRV_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    SRV_ERROR_CHECK(esp_wifi_start());

    portENTER_CRITICAL(srv_mux);
    server_state = SERVER_RUNNING;
    portEXIT_CRITICAL(srv_mux);
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));

    while (true) {
        vTaskSuspend(nullptr);
    }
}

UIDownload::UIDownload(portMUX_TYPE& hw_mux) : Canvas(hw_mux, true, "DOWNLOAD") {
}

void UIDownload::startServer() {
    if (server_state != SERVER_OFF) {
        return;
    }

    portENTER_CRITICAL(srv_mux);
    server_state = SERVER_INITIALIZING;
    portEXIT_CRITICAL(srv_mux);
    if (pdPASS != xTaskCreate(download_task, "download", 8192, nullptr, 2, &dw_task_handle_)) {
        std::abort();
    }

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void UIDownload::stopServer() {
    if (server_state != SERVER_RUNNING) {
        return;
    }

    // TODO: stop task

    portENTER_CRITICAL(srv_mux);
    server_state = SERVER_OFF;
    portEXIT_CRITICAL(srv_mux);
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));
}

void UIDownload::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    switch (server_state) {
    case SERVER_OFF:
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

        std::string_view text(StartMessage);
        std::string line;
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
        break;
    case SERVER_INITIALIZING:
        break;
    case SERVER_RUNNING:
        break;
    default:
        break;
    }

    endDraw();
}
