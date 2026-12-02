#include "ui/ui.h"

#include <utility>

#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"
#include "ui/alert.h"
#include "ui/brightness.h"
#include "ui/debug_info.h"
#include "ui/download.h"
#include "ui/drawboard.h"
#include "ui/drawboard_setup.h"
#include "ui/tutorial_info.h"
#include "ui/list.h"

UI::TrackedHWState UI::current_hw_state_{};
UI::TrackedHWState UI::old_hw_state_{};
bool UI::change_screens_ = false;
std::map<Canvas*, std::vector<UINode>> UI::ui_graph_{};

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
            if (node.to) {
                if (auto* setup = dynamic_cast<UIDrawboardSetup*>(active_screen_)) {
                    if (auto* drawboard = dynamic_cast<UIDrawboard*>(node.to)) {
                        drawboard->updateCursor(setup->captureStartCursor(
                            current_hw_state_.pot_left_perc, current_hw_state_.pot_right_perc
                        ));
                    }
                }
                setActiveScreen(*node.to);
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
        setActiveScreen(*screen_node->second[0].from);
    }
}

void UI::lazyDraw() {
    if (current_hw_state_ != old_hw_state_ || change_screens_) {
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

    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    current_hw_state_.server_state = HWPeripherals::server_state;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    current_hw_state_.trigger_left_pressed = HWPeripherals::trigger_left_pressed;
    current_hw_state_.trigger_right_pressed = HWPeripherals::trigger_right_pressed;
    current_hw_state_.pot_left_perc = HWPeripherals::pot_left_perc;
    current_hw_state_.pot_right_perc = HWPeripherals::pot_right_perc;
    current_hw_state_.bat_perc = static_cast<int>(HWPeripherals::bat_perc_raw);
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    if (auto* active_list = dynamic_cast<UIList*>(active_screen_)) {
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
    else if (dynamic_cast<UITutorialInfo*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            back();
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            nvs_handle_t handle;
            if (nvs_open(TUTORIAL_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK) {
                nvs_set_u8(handle, TUTORIAL_DRAWBOARD, 2);
                nvs_commit(handle);
                nvs_close(handle);
            }
            select(0);
        }
    }
    else if (dynamic_cast<UIDrawboardSetup*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            back();
        }
        else if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
            select(0);
        }
    }
    else if (auto* drawboard = dynamic_cast<UIDrawboard*>(active_screen_)) {
        if ((current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) ||
            (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed)) {
            // TODO: trigger temp save
            back();
        }
    }
    else if (auto* alert = dynamic_cast<UIAlert*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            back();
        }
        if (current_hw_state_.trigger_right_pressed && !old_hw_state_.trigger_right_pressed) {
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
    else if (auto* download = dynamic_cast<UIDownload*>(active_screen_)) {
        if (current_hw_state_.trigger_left_pressed && !old_hw_state_.trigger_left_pressed) {
            download->stopServer();
            back();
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
    lazyDraw();
}
