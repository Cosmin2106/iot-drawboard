#include "ui/multiplayer.h"

#include <algorithm>
#include <utility>

#include "hw_peripherals.h"
#include "utils/conn_utils.h"
#include "utils/multiplayer_utils.h"
#include "u8g2.h"
#include "ui/drawboard.h"

static constexpr uint32_t P2PTaskStackSize = 8192;
static constexpr uint32_t BlinkingTaskStackSize = 1024;
static constexpr char P2PLoadingMessage[] = "Loading ...";
static constexpr char P2PStoppingMessage[] = "Stopping ...";

UIMultiplayer::UIMultiplayer(UIDrawboard& target_drawboard, const bool is_hosting) :
    Canvas(true, is_hosting ? "HOSTING" : "JOIN"), drawboard_(target_drawboard), hosting_(is_hosting) {
}

void UIMultiplayer::startServer() {
    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    if (HWPeripherals::server_state != HWPeripherals::SERVER_OFF) {
        portEXIT_CRITICAL(&HWPeripherals::srv_mux);
        return;
    }

    HWPeripherals::server_state = HWPeripherals::SERVER_INITIALIZING;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    drawboard_.resetPeerCursor();
    draw(); // Update intermediate UI text
    static p2p_task_params_t params{};
    params = {
        .blink_task_handle = &blink_task_handle_,
        .p2p_task_handle = &p2p_task_handle_,
        .is_hosting = hosting_,
        .drawboard_ref = &drawboard_
    };
    if (pdPASS != xTaskCreate(blinking_task, "blink", BlinkingTaskStackSize, &p2p_task_handle_, 0,
                              &blink_task_handle_)) {
        std::abort();
    }
    if (pdPASS != xTaskCreate(espnow_task, "p2p", P2PTaskStackSize, &params, 2, &p2p_task_handle_)) {
        std::abort();
    }
}

void UIMultiplayer::stopServer() const {
    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    if (p2p_task_handle_) {
        HWPeripherals::server_state = HWPeripherals::SERVER_STOPPING;
        portENTER_CRITICAL(&HWPeripherals::p2p_mux);
        HWPeripherals::p2p_state = HWPeripherals::P2P_STOPPED;
        portEXIT_CRITICAL(&HWPeripherals::p2p_mux);
    }
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
}

void UIMultiplayer::draw() {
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
    case HWPeripherals::SERVER_OFF:
    case HWPeripherals::SERVER_INITIALIZING:
        display_text(P2PLoadingMessage);
        break;
    case HWPeripherals::SERVER_RUNNING: {
        if (hosting_) {
            display_text(SSID.empty() ? "SSID unavailable" : "Name: " + SSID + "\n\nWaiting ...");
        }
        break;
    }
    case HWPeripherals::SERVER_STOPPING:
        display_text(P2PStoppingMessage);
        break;
    default:
        display_text("Error: " + std::to_string(err_line) + "-" + std::to_string(err_code));
        break;
    }

    endDraw();
}

UIHostsList::UIHostsList(const UIMultiplayer& join_screen) :
    UIList("JOIN", {"Searching ..."}), join_screen_(join_screen) {
}

bool UIHostsList::refresh() {
    std::vector<std::string> labels;

    if (!hosts_mux || pdTRUE != xSemaphoreTake(hosts_mux, portMAX_DELAY)) {
        return false;
    }
    labels.reserve(hosts_list.size());
    macs_.clear();
    macs_.reserve(hosts_list.size());
    for (const auto& host : hosts_list) {
        labels.emplace_back(host.host_id.begin(), std::ranges::find(host.host_id, uint8_t{0}));
        macs_.emplace_back(host.host_mac);
    }
    xSemaphoreGive(hosts_mux);

    if (labels.empty()) {
        labels.emplace_back("Searching ...");
    }
    setItems(std::move(labels));
    return true;
}

void UIHostsList::joinCurrentHost() const {
    if (position_ >= macs_.size()) {
        return;
    }
    const auto host_mac = macs_[position_];
    request_join(host_mac);
}
