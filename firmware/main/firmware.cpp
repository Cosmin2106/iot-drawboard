#include <cstdlib>
#include <string>

#include "constants.hpp"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "hal_extensions.h"
#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"
#include "driver/gpio.h"
#include "freertos/task.h"
#include "ui/battery_critical_alert.hpp"
#include "ui/brightness.h"
#include "ui/debug_info.h"
#include "ui/download.h"
#include "ui/drawboard.h"
#include "ui/drawboard_alert.h"
#include "ui/drawboard_setup.h"
#include "ui/message.h"
#include "ui/list.h"
#include "ui/multiplayer.h"
#include "ui/secret_input.h"
#include "ui/splash_screen.h"
#include "ui/storage_full_alert.hpp"
#include "ui/ui.h"
#include "utils/conn_utils.h"

static void init_ui() {
    uint8_t tutorial_on = 1;
    nvs_handle_t read_handle;
    if (ESP_OK == nvs_open(TUTORIAL_NAMESPACE, NVS_READONLY, &read_handle)) {
        ESP_ERROR_CHECK(nvs_get_u8(read_handle, TUTORIAL_KEY1, &tutorial_on));
        nvs_close(read_handle);
    }

    uint8_t puzzle_progress = 0;
    if (ESP_OK == nvs_open(PUZZLE_NAMESPACE, NVS_READONLY, &read_handle)) {
        nvs_get_u8(read_handle, PUZZLE_PROGRESS_KEY, &puzzle_progress);
        nvs_close(read_handle);
    }
    const bool challenge_done = puzzle_progress >= constants::puzzle::PuzzleSteps.size();

    refresh_conn_data();

    static UIBatteryCriticalAlert battery_critical_alert;
    static UISplashScreen splash_screen(
        std::string(constants::puzzle::Greetings[esp_random() % constants::puzzle::Greetings.size()]) + ",\n"
        DEVICE_OWNER);
    static UIList menu_list(
        "MENU",
        {
            "Draw Solo",
            "Host Session",
            "Join Session",
            "Download Drawings",
            "Change Brightness",
            "Debug Info"
        });
    static UIMessage drawboard_info(
        "TUTORIAL", "Adjust the sticks to\nset a start position,\nthen press \"Select\".", [] {
            nvs_handle_t write_handle;
            if (ESP_OK == nvs_open(TUTORIAL_NAMESPACE, NVS_READWRITE, &write_handle)) {
                ESP_ERROR_CHECK(nvs_set_u8(write_handle, TUTORIAL_KEY1, 2));
                ESP_ERROR_CHECK(nvs_commit(write_handle));
                nvs_close(write_handle);
            }
        });
    static UIDrawboardSetup drawboard_setup_solo;
    static UIStorageFullAlert storage_full_alert;
    static UIDrawboard drawboard_solo(storage_full_alert, false);
    static UIDrawboardAlert save_drawing_alert;
    static UIDrawboard drawboard_duo_host(storage_full_alert, true);
    static UIDrawboard drawboard_duo_join(storage_full_alert, true);
    static UIMultiplayer p2p_host(drawboard_duo_host, true);
    static UIMultiplayer p2p_join(drawboard_duo_join, false);
    static UIHostsList discovered_hosts(p2p_join);
    static UIDrawboardSetup drawboard_setup_duo_host(&p2p_host);
    static UIDrawboardSetup drawboard_setup_duo_join(&p2p_join);
    static UIDrawboardAlert save_duo_drawing_alert;
    static UIDownload download;
    static UIBrightnessSetting brightness_setting;
    static UIDebugInfo debug_info;
    static UIPuzzleInput puzzle_input_right(false);
    static UIPuzzleInput puzzle_input_both(true);

    const bool battery_critical = HWPeripherals::bat_perc_raw >= -0.f && HWPeripherals::bat_perc_raw < 5.f;
    UI::addScreen(battery_critical_alert, battery_critical, {
                      {0, &menu_list, &menu_list},
                      {1, &menu_list, &menu_list}
                  });
    UI::addScreen(splash_screen, !battery_critical && challenge_done, {{0, nullptr, &menu_list}});
    UI::addScreen(menu_list, !battery_critical && !challenge_done, {
                      {0, nullptr, tutorial_on != 1 ? static_cast<Canvas*>(&drawboard_setup_solo) : &drawboard_info},
                      {1, nullptr, &p2p_host},
                      {2, nullptr, &p2p_join},
                      {3, nullptr, &download},
                      {4, nullptr, &brightness_setting},
                      {5, nullptr, &debug_info}
                  });
    UI::addScreen(drawboard_info, false, {{0, &menu_list, &drawboard_setup_solo}});
    UI::addScreen(drawboard_setup_solo, false, {{0, &menu_list, &drawboard_solo}});
    UI::addScreen(drawboard_solo, false, {{0, &save_drawing_alert, nullptr}});
    UI::addScreen(save_drawing_alert, false, {
                      {0, &drawboard_solo, &menu_list},
                      {1, &drawboard_solo, &menu_list}
                  });
    UI::addScreen(storage_full_alert, false, {
                      {0, &menu_list, &download},
                      {1, &menu_list, &menu_list}
                  });
    UI::addScreen(p2p_host, false, {{0, &menu_list, &drawboard_setup_duo_host}});
    UI::addScreen(p2p_join, false, {{0, &menu_list, &discovered_hosts}});
    UI::addScreen(discovered_hosts, false, {{0, &menu_list, &drawboard_setup_duo_join}});
    UI::addScreen(drawboard_setup_duo_host, false, {{0, &menu_list, &drawboard_duo_host}});
    UI::addScreen(drawboard_setup_duo_join, false, {{0, &menu_list, &drawboard_duo_join}});
    UI::addScreen(drawboard_duo_host, false, {{0, &p2p_host, &save_duo_drawing_alert}});
    UI::addScreen(drawboard_duo_join, false, {{0, &discovered_hosts, &save_duo_drawing_alert}});
    UI::addScreen(save_duo_drawing_alert, false, {
                      {0, &menu_list, &menu_list},
                      {1, &menu_list, &menu_list}
                  });
    UI::addScreen(download, false, {
                      {0, &menu_list, &puzzle_input_right},
                      {1, &menu_list, &puzzle_input_both}
                  });
    UI::addScreen(puzzle_input_right, false, {{1, &download, &puzzle_input_both}});
    UI::addScreen(puzzle_input_both, false, {{0, &download, &puzzle_input_right}});
    UI::addScreen(brightness_setting, false, {{0, &menu_list, nullptr}});
    UI::addScreen(debug_info, false, {{0, &menu_list, nullptr}});
}

static void update_inputs_task(void*) {
    while (true) {
        HWPeripherals::updateInputs();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

extern "C" void app_main() {
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
    HWPeripherals::init();
    HWPeripherals::updateInputs();
    init_ui();
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));

    if (pdPASS != xTaskCreate(update_inputs_task, "inputs", 4096, nullptr, 1, nullptr)) {
        std::abort();
    }

    while (true) {
        UI::draw();
        vTaskDelay(1);
    }
}
