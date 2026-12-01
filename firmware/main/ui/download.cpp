#include "ui/download.h"

#include <algorithm>
#include <cstring>
#include <string_view>

#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "freertos/task.h"
#include "hal_extensions.h"
#include "hw_peripherals.h"
#include "u8g2.h"
#include "driver/gpio.h"

using enum HWPeripherals::ServerState;

#define SRV_ERROR_CHECK(x) do { \
    err_code = x; \
    if (err_code != ESP_OK) { \
        err_line = __LINE__; \
        return false; \
    } \
} while (0)

static constexpr uint32_t DownloadTaskStackSize = 8192;
static constexpr char StartMessage[] = "Press \"Select\"\nto start hotspot";
static constexpr char LoadingMessage[] = "Loading ...";
static constexpr char StoppingMessage[] = "Stopping ...";

static std::string SSID;
static std::string PWD;
static int err_line = 0;
static int err_code = 0;
static httpd_handle_t server = nullptr;

static esp_err_t http_list_drawings(httpd_req_t* req) {
    std::string html = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Drawboard</title>
    </head>
<body>
    <h1>Download Drawings</h1>
    <ul>
)HTML";

    // TODO: load images

    html += R"HTML(
    </ul>
</body>
</html>
)HTML";
    return httpd_resp_sendstr(req, html.c_str());
}

static esp_err_t http_delete_drawing(httpd_req_t* req) {
    return ESP_OK;
}

static bool init_server(esp_netif_t*& ap) {
    SRV_ERROR_CHECK(esp_netif_init());
    SRV_ERROR_CHECK(esp_event_loop_create_default());
    ap = esp_netif_create_default_wifi_ap();

    constexpr esp_netif_ip_info_t ip{
        .ip = {ESP_IP4TOADDR(10, 0, 0, 1)},
        .netmask = {ESP_IP4TOADDR(255, 255, 255, 0)},
        .gw = {ESP_IP4TOADDR(10, 0, 0, 1)}
    };
    SRV_ERROR_CHECK(esp_netif_dhcps_stop(ap));
    SRV_ERROR_CHECK(esp_netif_set_ip_info(ap, &ip));
    SRV_ERROR_CHECK(esp_netif_dhcps_start(ap));

    wifi_init_config_t wifi_init = WIFI_INIT_CONFIG_DEFAULT();
    SRV_ERROR_CHECK(esp_wifi_init(&wifi_init));

    SSID = "BIDON_" + std::to_string(static_cast<uint16_t>(esp_random()));
    PWD = std::to_string(esp_random());

    wifi_config_t wifi_config{};
    std::memcpy(wifi_config.ap.ssid, SSID.c_str(), SSID.length());
    std::memcpy(wifi_config.ap.password, PWD.c_str(), PWD.length());
    wifi_config.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK;
    wifi_config.ap.max_connection = 5;

    SRV_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    SRV_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    SRV_ERROR_CHECK(esp_wifi_start());

    httpd_config_t server_config = HTTPD_DEFAULT_CONFIG();
    SRV_ERROR_CHECK(httpd_start(&server, &server_config));

    constexpr httpd_uri_t server_routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = http_list_drawings, .user_ctx = nullptr},
        {.uri = "/delete", .method = HTTP_POST, .handler = http_delete_drawing, .user_ctx = nullptr}
    };
    for (const auto& route : server_routes) {
        SRV_ERROR_CHECK(httpd_register_uri_handler(server, &route));
    }

    return true;
}

static void download_task(void*) {
    esp_netif_t* ap = nullptr;
    const bool started = init_server(ap);

    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    const bool stopping = HWPeripherals::server_state == SERVER_STOPPING;
    if (!stopping) {
        HWPeripherals::server_state = started ? SERVER_RUNNING : SERVER_ERROR;
    }
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    if (started && !stopping) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
    }

    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    ESP_ERROR_CHECK(httpd_stop(server));
    esp_err_t err = ESP_OK;
    if (ap) {
        err = esp_wifi_stop();
        if (err == ESP_OK) {
            err = esp_wifi_deinit();
        }
        if (err == ESP_OK || err == ESP_ERR_WIFI_NOT_INIT) {
            esp_netif_destroy_default_wifi(ap);
            err = esp_event_loop_delete_default();
        }
    }

    SSID.erase();
    PWD.erase();
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));

    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    HWPeripherals::server_state = err == ESP_OK ? SERVER_OFF : SERVER_ERROR;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    vTaskDelete(nullptr);
}

UIDownload::UIDownload() : Canvas(true, "DOWNLOAD") {
}

void UIDownload::startServer() {
    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    if (HWPeripherals::server_state != SERVER_OFF) {
        portEXIT_CRITICAL(&HWPeripherals::srv_mux);
        return;
    }

    HWPeripherals::server_state = SERVER_INITIALIZING;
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
    HWPeripherals::server_state = SERVER_STOPPING;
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
    case SERVER_OFF: {
        display_text(StartMessage);
        break;
    }
    case SERVER_INITIALIZING:
        display_text(LoadingMessage);
        break;
    case SERVER_RUNNING:
        display_text("Wi-Fi: " + SSID + "\nPass: " + PWD + "\nURL: http://10.0.0.1");
        break;
    case SERVER_STOPPING:
        display_text(StoppingMessage);
        break;
    default:
        display_text("Hotspot error: " + std::to_string(err_line) + "-" + std::to_string(err_code));
        break;
    }

    endDraw();
}
