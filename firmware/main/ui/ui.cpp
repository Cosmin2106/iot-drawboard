#include "ui/ui.h"

#include <utility>

#include "constants.hpp"
#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"
#include "ui/battery_critical_alert.hpp"
#include "ui/brightness.h"
#include "ui/debug_info.h"
#include "ui/download.h"
#include "ui/drawboard.h"
#include "ui/drawboard_alert.h"
#include "ui/storage_full_alert.hpp"
#include "ui/drawboard_setup.h"
#include "ui/message.h"
#include "ui/list.h"
#include "ui/multiplayer.h"
#include "ui/secret_input.h"
#include "ui/splash_screen.h"
#include "utils/secret_utils.h"

UI::tracked_hw_state_t UI::current_hw_state_{
    .trigger_left_pressed = false,
    .trigger_right_pressed = false,
    .pot_left_perc = -1,
    .pot_right_perc = -1,
    .bat_perc = -1,
    .server_state = HWPeripherals::SERVER_OFF,
    .p2p_state = HWPeripherals::P2P_STOPPED,
    .peer_cursor_updates = 0
};
UI::tracked_hw_state_t UI::old_hw_state_ = current_hw_state_;
bool UI::change_screens_ = false;
std::map<Canvas*, std::vector<ui_node_t>> UI::ui_graph_{};

void UI::setActiveScreen(Canvas& screen) {
    if (active_screen_) {
        active_screen_->focus(false);
    }
    active_screen_ = &screen;
    screen.focus(true);
    change_screens_ = true;
}

void UI::select(const int node_id) {
    const auto screen_node = ui_graph_.find(active_screen_);
    if (screen_node == ui_graph_.end()) {
        return;
    }

    for (const auto& node : screen_node->second) {
        if (node.node_id == node_id) {
            if (const auto* next_drawboard = dynamic_cast<UIDrawboard*>(node.to)) {
                int drawings_count = 0;
                nvs_iterator_t iterator = nullptr;
                auto err = nvs_entry_find(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_TYPE_BLOB, &iterator);
                while (err == ESP_OK && drawings_count < constants::drawings::MaxDrawings) {
                    drawings_count++;
                    err = nvs_entry_next(&iterator);
                }
                nvs_release_iterator(iterator);
                if (err != ESP_ERR_NVS_NOT_FOUND) {
                    drawings_count = constants::drawings::MaxDrawings;
                }
                if (drawings_count >= constants::drawings::MaxDrawings) {
                    if (const auto* hosts = dynamic_cast<UIHostsList*>(active_screen_)) {
                        hosts->stopServer();
                    }
                    else if (const auto* multiplayer = dynamic_cast<UIMultiplayer*>(active_screen_)) {
                        multiplayer->stopServer();
                    }
                    else if (const auto* setup = dynamic_cast<UIDrawboardSetup*>(active_screen_)) {
                        setup->stopServer();
                    }
                    setActiveScreen(next_drawboard->getAlertRef());
                    return;
                }
            }
            if (node.to) {
                auto* multiplayer = dynamic_cast<UIMultiplayer*>(node.to);
                if (multiplayer && current_hw_state_.server_state != HWPeripherals::SERVER_OFF) {
                    return;
                }
                setActiveScreen(*node.to);
                if (multiplayer) {
                    multiplayer->startServer();
                }
            }
            return;
        }
    }
}

void UI::back() {
    const auto screen_node = ui_graph_.find(active_screen_);
    if (screen_node == ui_graph_.end()) {
        return;
    }

    if (!screen_node->second.empty() && screen_node->second[0].from) {
        // All elements in a canvas should point to the same source
        const auto& node = screen_node->second[0];
        auto* destination = node.from;
        if (node.to && dynamic_cast<UIDrawboard*>(active_screen_)) {
            if (const auto* hosts = dynamic_cast<UIHostsList*>(destination)) {
                hosts->stopServer();
                destination = node.to;
            }
            else if (const auto* multiplayer = dynamic_cast<UIMultiplayer*>(destination)) {
                multiplayer->stopServer();
                destination = node.to;
            }
        }
        setActiveScreen(*destination);
    }
}

void UI::lazyDraw() {
    if (auto* hosts = dynamic_cast<UIHostsList*>(active_screen_);
        (hosts && hosts->refresh()) || current_hw_state_ != old_hw_state_ || change_screens_) {
        if (auto* active_list = dynamic_cast<UIList*>(active_screen_)) {
            if (active_list->size()) {
                active_list->setCurrentPosition(
                    current_hw_state_.pot_left_perc * static_cast<int>(active_list->size()) / 100
                );
            }
        }
        active_screen_->draw();
        old_hw_state_ = current_hw_state_;
        change_screens_ = false;
    }
}

void UI::addScreen(Canvas& screen, const bool focused,
                   std::vector<std::tuple<int, Canvas*, Canvas*>> screen_nav_map) {
    auto& nodes = ui_graph_[&screen];
    nodes.reserve(nodes.size() + screen_nav_map.size());
    for (auto& [node_id, from, to] : screen_nav_map) {
        nodes.push_back({
            .node_id = node_id,
            .from = from,
            .to = to
        });
    }

    if (focused) {
        setActiveScreen(screen);
    }
    else if (active_screen_ != &screen) {
        screen.focus(false);
    }
}

void UI::draw() {
    if (!active_screen_) {
        return;
    }

    portENTER_CRITICAL(&HWPeripherals::p2p_mux)
    current_hw_state_.p2p_state = HWPeripherals::p2p_state;
    current_hw_state_.peer_cursor_updates = HWPeripherals::peer_cursor_update_cnt;
    portEXIT_CRITICAL(&HWPeripherals::p2p_mux);
    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    current_hw_state_.server_state = HWPeripherals::server_state;
    const bool input_open = puzzle_input_open;
    const bool input_both_pots = puzzle_input_both_pots;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    current_hw_state_.trigger_left_pressed = HWPeripherals::trigger_left_pressed;
    current_hw_state_.trigger_right_pressed = HWPeripherals::trigger_right_pressed;
    current_hw_state_.pot_left_perc = HWPeripherals::pot_left_perc;
    current_hw_state_.pot_right_perc = HWPeripherals::pot_right_perc;
    current_hw_state_.bat_perc = static_cast<int>(HWPeripherals::bat_perc_raw);
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    if (const auto* hosts = dynamic_cast<UIHostsList*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            hosts->stopServer();
            back();
        }
        else if (current_hw_state_.p2p_state == HWPeripherals::P2P_CONNECTED) {
            select(0);
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            hosts->joinCurrentHost();
        }
    }
    else if (auto* active_list = dynamic_cast<UIList*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            back();
        }
        if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            if (active_list->size()) {
                active_list->setCurrentPosition(
                    current_hw_state_.pot_left_perc * static_cast<int>(active_list->size()) / 100
                );
            }
            select(active_list->getCurrentPosition());
        }
    }
    else if (const auto* message = dynamic_cast<UIMessage*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            back();
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            message->onSelect();
            select(0);
        }
    }
    else if (const auto* multiplayer = dynamic_cast<UIMultiplayer*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            multiplayer->stopServer();
            back();
        }
        else if (
            (!multiplayer->isHosting() && current_hw_state_.server_state == HWPeripherals::SERVER_RUNNING) ||
            (multiplayer->isHosting() && current_hw_state_.p2p_state == HWPeripherals::P2P_CONNECTED)
        ) {
            // If joining, open the hosts list
            // If hosting, start the drawboard directly
            select(0);
        }
    }
    else if (const auto* input = dynamic_cast<UIPuzzleInput*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            portENTER_CRITICAL(&HWPeripherals::srv_mux);
            puzzle_input_open = false;
            portEXIT_CRITICAL(&HWPeripherals::srv_mux);
            back();
        }
        else if (!input_open) {
            back();
        }
        else if (input->hasBothPots() != input_both_pots) {
            select(input_both_pots ? 1 : 0);
        }
    }
    else if (const auto* setup = dynamic_cast<UIDrawboardSetup*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            setup->stopServer();
            back();
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            select(0);
        }
    }
    else if (auto* drawboard = dynamic_cast<UIDrawboard*>(active_screen_)) {
        if ((current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) ||
            (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed)) {
            drawboard->resetStroke();
            back();
        }
    }
    else if (auto* alert = dynamic_cast<UIDrawboardAlert*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            back();
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            if (current_hw_state_.pot_left_perc <= 50) {
                alert->onLeftSelected();
                select(0);
            }
            else {
                alert->onRightSelected();
                select(1);
            }
        }
    }
    else if (dynamic_cast<UIStorageFullAlert*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            back();
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            if (current_hw_state_.pot_left_perc <= 50) {
                select(0);
            }
            else {
                select(1);
            }
        }
    }
    else if (dynamic_cast<UIBatteryCriticalAlert*>(active_screen_) && !change_screens_) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            back();
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            select(current_hw_state_.pot_left_perc <= 50 ? 0 : 1);
        }
    }
    else if (auto* download = dynamic_cast<UIDownload*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            download->stopServer();
            back();
        }
        else if (current_hw_state_.server_state == HWPeripherals::SERVER_RUNNING && input_open) {
            select(input_both_pots ? 1 : 0);
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            download->startServer();
        }
    }
    else if (auto* brightness_setting = dynamic_cast<UIBrightnessSetting*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            brightness_setting->stopSetting();
            back();
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            brightness_setting->startSetting();
        }
    }
    else if (dynamic_cast<UIDebugInfo*>(active_screen_)) {
        if (!current_hw_state_.trigger_left_pressed && old_hw_state_.trigger_left_pressed) {
            back();
        }
    }
    else if (dynamic_cast<UISplashScreen*>(active_screen_)) {
        static TickType_t shown_at = 0;
        if (change_screens_) {
            lazyDraw();
            shown_at = xTaskGetTickCount();
            return;
        }
        if (xTaskGetTickCount() - shown_at >= pdMS_TO_TICKS(1500)) {
            select(0);
        }
    }

    lazyDraw();
}
