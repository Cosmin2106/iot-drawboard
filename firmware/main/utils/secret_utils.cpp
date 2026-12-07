#include "utils/secret_utils.h"

#include <cstdio>
#include <tuple>

#include "esp_mac.h"
#include "esp_random.h"
#include "hw_peripherals.h"
#include "nvs.h"
#include "nvs_map.h"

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

bool secret_step0(const int step) {
    (void) step;
    nvs_handle_t handle;
    if (ESP_OK != nvs_open(PUZZLE_NAMESPACE, NVS_READWRITE, &handle)) {
        return false;
    }
    uint8_t clicked = 0;
    const auto click_err = nvs_get_u8(handle, PUZZLE_BTN_STEP1_KEY, &clicked);
    if ((click_err == ESP_ERR_NVS_NOT_FOUND || (click_err == ESP_OK && clicked == 0)) &&
        ESP_OK == nvs_set_u8(handle, PUZZLE_BTN_STEP1_KEY, 1)) {
        nvs_commit(handle);
    }
    nvs_close(handle);
    if (click_err != ESP_OK || clicked == 0) {
        return false;
    }

    if (ESP_OK != nvs_open(TUTORIAL_NAMESPACE, NVS_READONLY, &handle)) {
        return false;
    }
    uint8_t tutorial = 1;
    const auto err = nvs_get_u8(handle, TUTORIAL_KEY1, &tutorial);
    nvs_close(handle);
    if (err != ESP_OK || tutorial != 2) {
        return false;
    }

    nvs_iterator_t drawing = nullptr;
    const bool has_drawing = ESP_OK == nvs_entry_find(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_TYPE_BLOB, &drawing);
    nvs_release_iterator(drawing);
    return has_drawing;
}

bool verify_step1(const int step) {
    (void) step;
    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    const bool correct = HWPeripherals::pot_left_perc == 27 && HWPeripherals::pot_right_perc == 58;
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);
    return correct;
}

bool verify_step2(const int step) {
    (void) step;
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