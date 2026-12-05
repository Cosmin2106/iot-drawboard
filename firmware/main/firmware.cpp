#include <cstdlib>

#include "freertos/FreeRTOS.h"
#include "hal_extensions.h"
#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"
#include "driver/gpio.h"
#include "freertos/task.h"
#include "ui/brightness.h"
#include "ui/debug_info.h"
#include "ui/download.h"
#include "ui/drawboard.h"
#include "ui/drawboard_alert.h"
#include "ui/drawboard_setup.h"
#include "ui/message.h"
#include "ui/list.h"
#include "ui/multiplayer.h"
#include "ui/storage_full_alert.h"
#include "ui/ui.h"
#include "utils/conn_utils.h"

// TODO: disable -Og compiler flag
// TODO: refuse to start if battery is lower than 5%

static void init_ui() {
    uint8_t tutorial_on = 1;
    nvs_handle_t read_handle;
    if (ESP_OK == nvs_open(TUTORIAL_NAMESPACE, NVS_READONLY, &read_handle)) {
        ESP_ERROR_CHECK(nvs_get_u8(read_handle, TUTORIAL_KEY1, &tutorial_on));
        nvs_close(read_handle);
    }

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
    static UIDrawboardSetup drawboard_setup;
    static UIStorageFullAlert storage_full_alert;
    static UIDrawboard drawboard_solo(storage_full_alert, false);
    static UIDrawboardAlert save_drawing_alert;
    refresh_conn_data();
    static UIMultiplayer host_info(true);
    static UIMultiplayer join_info(false);
    static UIHostsList discovered_hosts(join_info);
    static UIDownload download;
    static UIBrightnessSetting brightness_setting;
    static UIDebugInfo debug_info;

    UI::addScreen(menu_list, true, {
                      {0, nullptr, tutorial_on != 1 ? static_cast<Canvas*>(&drawboard_setup) : &drawboard_info},
                      {1, nullptr, &host_info},
                      {2, nullptr, &join_info},
                      {3, nullptr, &download},
                      {4, nullptr, &brightness_setting},
                      {5, nullptr, &debug_info}
                  });
    UI::addScreen(drawboard_info, false, {{0, &menu_list, &drawboard_setup}});
    UI::addScreen(drawboard_setup, false, {{0, &menu_list, &drawboard_solo}});
    UI::addScreen(drawboard_solo, false, {{0, &save_drawing_alert, nullptr}});
    UI::addScreen(save_drawing_alert, false, {
                      {0, &drawboard_solo, &menu_list},
                      {1, &drawboard_solo, &menu_list}
                  });
    UI::addScreen(storage_full_alert, false, {
                      {0, &menu_list, &download},
                      {1, &menu_list, &menu_list}
                  });
    UI::addScreen(host_info, false, {{0, &menu_list, nullptr}});
    UI::addScreen(join_info, false, {{0, &menu_list, &discovered_hosts}});
    UI::addScreen(discovered_hosts, false, {{0, &menu_list, nullptr}});
    UI::addScreen(download, false, {{0, &menu_list, nullptr}});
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
