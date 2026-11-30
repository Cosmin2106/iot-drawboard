#include <cstdlib>

#include "hw_peripherals.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui/brightness.h"
#include "ui/debug_info.h"
#include "ui/download.h"
#include "ui/list.h"
#include "ui/ui.h"

static portMUX_TYPE state_mux = portMUX_INITIALIZER_UNLOCKED;

static void init_ui() {
    UI::init(state_mux);

    static UIList menu_list(state_mux, "MENU", {
                                "Draw Solo",
                                "Host Session",
                                "Join Session",
                                "Download Drawings",
                                "Change Brightness",
                                "Debug Info"
                            });
    static UIDownload download(state_mux);
    static UIBrightnessSetting brightness_setting(state_mux);
    static UIDebugInfo debug_info(state_mux);

    UI::addScreen(menu_list, true, {
                      {0, nullptr, nullptr},
                      {1, nullptr, nullptr},
                      {2, nullptr, nullptr},
                      {3, nullptr, &download},
                      {4, nullptr, &brightness_setting},
                      {5, nullptr, &debug_info}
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
    HWPeripherals::init(state_mux);
    init_ui();

    if (pdPASS != xTaskCreate(update_inputs_task, "inputs", 4096, nullptr, 1, nullptr)) {
        std::abort();
    }

    while (true) {
        UI::draw();
        vTaskDelay(1);
    }
}
