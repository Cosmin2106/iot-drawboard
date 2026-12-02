#include <cstdlib>

#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui/brightness.h"
#include "ui/debug_info.h"
#include "ui/download.h"
#include "ui/drawboard.h"
#include "ui/drawboard_alert.h"
#include "ui/drawboard_setup.h"
#include "ui/tutorial_info.h"
#include "ui/list.h"
#include "ui/storage_full_alert.h"
#include "ui/ui.h"

static constexpr int MaxDrawings = 470;

static void init_ui() {
    uint8_t tutorial_on = 1;
    nvs_handle_t handle;
    if (ESP_OK == nvs_open(TUTORIAL_NAMESPACE, NVS_READONLY, &handle)) {
        ESP_ERROR_CHECK(nvs_get_u8(handle, TUTORIAL_KEY1, &tutorial_on));
        nvs_close(handle);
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
    static UITutorialInfo drawboard_info("Adjust the sticks to\nset a start position,\nthen press \"Select\".");
    static UIDrawboardSetup drawboard_setup;
    static UIStorageFullAlert storage_full_alert(
        tutorial_on == 2 ? static_cast<Canvas&>(drawboard_setup) : drawboard_info,
        [] {
            int drawings_count = 0;
            nvs_iterator_t iterator;
            auto err = nvs_entry_find(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_TYPE_BLOB, &iterator);
            while (err == ESP_OK && drawings_count < MaxDrawings) {
                drawings_count++;
                err = nvs_entry_next(&iterator);
            }
            nvs_release_iterator(iterator);
            if (err != ESP_ERR_NVS_NOT_FOUND) {
                drawings_count = MaxDrawings;
            }
            return drawings_count >= MaxDrawings;
        }
    );
    static UIDrawboard drawboard;
    static UIDrawboardAlert save_drawing_alert;
    static UIDownload download;
    static UIBrightnessSetting brightness_setting;
    static UIDebugInfo debug_info;

    UI::addScreen(menu_list, true, {
                      {0, nullptr, &storage_full_alert},
                      {1, nullptr, nullptr},
                      {2, nullptr, nullptr},
                      {3, nullptr, &download},
                      {4, nullptr, &brightness_setting},
                      {5, nullptr, &debug_info}
                  });
    UI::addScreen(drawboard_info, false, {{0, &menu_list, &drawboard_setup}});
    UI::addScreen(drawboard_setup, false, {{0, &menu_list, &drawboard}});
    UI::addScreen(drawboard, false, {{0, &save_drawing_alert, nullptr}});
    UI::addScreen(save_drawing_alert, false, {
                      {0, &drawboard, &menu_list},
                      {1, &drawboard, &menu_list}
                  });
    UI::addScreen(storage_full_alert, false, {
                      {0, &menu_list, &download},
                      {1, &menu_list, &menu_list}
                  });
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
    HWPeripherals::init();
    init_ui();

    if (pdPASS != xTaskCreate(update_inputs_task, "inputs", 4096, nullptr, 1, nullptr)) {
        std::abort();
    }

    while (true) {
        UI::draw();
        vTaskDelay(1);
    }
}
