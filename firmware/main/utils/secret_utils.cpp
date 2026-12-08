#include "utils/secret_utils.h"

#include <cstdio>
#include <tuple>

#include "esp_mac.h"
#include "esp_random.h"
#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"

std::tuple<char, char, std::string> puzzle_mac_res{};

void gen_puzzle_mac() {
    uint8_t mac_addr[6];
    if (ESP_OK != esp_read_mac(mac_addr, ESP_MAC_EFUSE_FACTORY)) {
        puzzle_mac_res = {'0', '0', "Puzzle error :( Input 0, 0 to continue."};
        return;
    }

    char puzzle_mac_text[sizeof("ff:ff:ff:ff:ff:ff")];
    std::snprintf(puzzle_mac_text, sizeof(puzzle_mac_text), MACSTR, MAC2STR(mac_addr));
    auto ch1_pos = esp_random() % 12;
    auto ch2_pos = esp_random() % 12;
    while (ch2_pos == ch1_pos) {
        ch2_pos = esp_random() % 12;
    }

    ch1_pos = ch1_pos + ch1_pos / 2;
    ch2_pos = ch2_pos + ch2_pos / 2;
    if (ch1_pos > ch2_pos) {
        const auto tmp = ch1_pos;
        ch1_pos = ch2_pos;
        ch2_pos = tmp;
    }

    char ch1 = puzzle_mac_text[ch1_pos];
    char ch2 = puzzle_mac_text[ch2_pos];
    puzzle_mac_text[ch1_pos] = '_';
    puzzle_mac_text[ch2_pos] = '_';

    puzzle_mac_res = {ch1, ch2, std::string(puzzle_mac_text)};
}

bool secret_step0(int) {
    nvs_handle_t handle;
    if (ESP_OK != nvs_open(PUZZLE_NAMESPACE, NVS_READWRITE, &handle)) {
        return false;
    }
    const auto click_err = nvs_find_key(handle, PUZZLE_BTN_STEP1_KEY, nullptr);
    if (click_err == ESP_ERR_NVS_NOT_FOUND &&
        ESP_OK == nvs_set_u8(handle, PUZZLE_BTN_STEP1_KEY, 1)) {
        nvs_commit(handle);
    }
    nvs_close(handle);
    if (click_err != ESP_OK) {
        return false;
    }

    uint8_t tutorial = 1;
    if (ESP_OK == nvs_open(TUTORIAL_NAMESPACE, NVS_READONLY, &handle)) {
        nvs_get_u8(handle, TUTORIAL_KEY1, &tutorial);
        nvs_close(handle);
    }
    if (tutorial != 2) {
        return false;
    }

    nvs_iterator_t drawing = nullptr;
    const bool has_drawing = ESP_OK == nvs_entry_find(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_TYPE_BLOB, &drawing);
    nvs_release_iterator(drawing);
    return has_drawing;
}

bool verify_step1(int) {
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const bool correct = HWPeripherals::pot_left_perc == 27 && HWPeripherals::pot_right_perc == 58;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);
    return correct;
}

bool verify_step2(int) {
    static constexpr char HexDigits[] = "0123456789abcdef";

    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const bool correct =
        static_cast<unsigned>(HWPeripherals::pot_left_perc) < 16 &&
        static_cast<unsigned>(HWPeripherals::pot_right_perc) < 16 &&
        HexDigits[HWPeripherals::pot_left_perc] == std::get<0>(puzzle_mac_res) &&
        HexDigits[HWPeripherals::pot_right_perc] == std::get<1>(puzzle_mac_res);
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);
    return correct;
}

bool verify_step3(const int step) {
    bool correct = false;
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    if (step == 0 || step == 3) {
        correct = 47 <= HWPeripherals::pot_right_perc && HWPeripherals::pot_right_perc <= 53;
    }
    else if (step == 1) {
        correct = 0 <= HWPeripherals::pot_right_perc && HWPeripherals::pot_right_perc <= 3;
    }
    else if (step == 2) {
        correct = 64 <= HWPeripherals::pot_right_perc && HWPeripherals::pot_right_perc <= 70;
    }
    else if (step == 4) {
        correct = 81 <= HWPeripherals::pot_right_perc && HWPeripherals::pot_right_perc <= 87;
    }
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);
    return correct;
}

bool verify_step4(const int black_ds) {
    if (black_ds == 2) {
        uint32_t ctr = 0;
        nvs_handle_t meta_handle, puzzle_handle;
        if (ESP_OK == nvs_open_from_partition(DRAWINGS_PARTITION, DRAWINGS_META_NAMESPACE, NVS_READONLY, &meta_handle)) {
            ESP_ERROR_CHECK(nvs_get_u32(meta_handle, DRAWINGS_META_CTR_KEY, &ctr));
            nvs_close(meta_handle);
            if (ESP_OK == nvs_open(PUZZLE_NAMESPACE, NVS_READWRITE, &puzzle_handle)) {
                ESP_ERROR_CHECK(nvs_set_u8(puzzle_handle, PUZZLE_BTN_STEP5_CTR_BEFORE, ctr));
                nvs_close(puzzle_handle);
            }
        }
        return true;
    }
    return false;
}

bool verify_step5(int) {
    uint32_t before_ctr = 0;
    uint32_t ctr = 0;
    nvs_handle_t meta_handle, puzzle_handle, brightness_handle;
    if (ESP_OK == nvs_open_from_partition(DRAWINGS_PARTITION, DRAWINGS_META_NAMESPACE, NVS_READONLY, &meta_handle) &&
        ESP_OK == nvs_open(PUZZLE_NAMESPACE, NVS_READONLY, &puzzle_handle)) {
        ESP_ERROR_CHECK(nvs_get_u32(meta_handle, DRAWINGS_META_CTR_KEY, &ctr));
        ESP_ERROR_CHECK(nvs_get_u32(puzzle_handle, PUZZLE_BTN_STEP5_CTR_BEFORE, &before_ctr));
        nvs_close(meta_handle);
        nvs_close(puzzle_handle);

        if (ctr > before_ctr) {
            if (ESP_OK == nvs_open(BRIGHTNESS_NAMESPACE, NVS_READWRITE, &brightness_handle)) {
                ESP_ERROR_CHECK(nvs_set_u8(brightness_handle, BRIGHTNESS_KEY, 255));
                ESP_ERROR_CHECK(nvs_commit(brightness_handle));
                nvs_close(brightness_handle);
                u8g2_SetContrast(&HWPeripherals::dd, 255);
            }
            return true;
        }
    }
    return false;
}

bool verify_step6(int) {
    uint8_t brightness = 255;
    nvs_handle_t handle;
    if (ESP_OK == nvs_open(BRIGHTNESS_NAMESPACE, NVS_READONLY, &handle)) {
        ESP_ERROR_CHECK(nvs_get_u8(handle, BRIGHTNESS_KEY, &brightness));
        nvs_close(handle);
    }
    return brightness < 2;
}
