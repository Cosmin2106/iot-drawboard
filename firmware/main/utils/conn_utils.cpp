#include "utils/conn_utils.h"

#include <cinttypes>

#include "constants.hpp"
#include "esp_random.h"
#include "nvs.h"
#include "nvs_map.h"

std::string SSID;
std::string PWD;
int err_line = 0;
int err_code = 0;

bool refresh_conn_data() {
    char ssid_suffix[constants::connection::SSIDLength - 6];
    char pwd[11];
    size_t ssid_suffix_size = sizeof(ssid_suffix);
    size_t pwd_size = sizeof(pwd);
    nvs_handle_t read_handle;
    if (
        const auto err = nvs_open(RF_NAMESPACE, NVS_READONLY, &read_handle);
        err == ESP_OK &&
        nvs_get_str(read_handle, SSID_KEY, ssid_suffix, &ssid_suffix_size) == ESP_OK &&
        nvs_get_str(read_handle, PWD_KEY, pwd, &pwd_size) == ESP_OK
    ) {
        nvs_close(read_handle);
    }
    else if (err == ESP_ERR_NVS_NOT_FOUND) {
        std::snprintf(ssid_suffix, sizeof(ssid_suffix), "%05" PRIu16, static_cast<uint16_t>(esp_random()));
        std::snprintf(pwd, sizeof(pwd), "%010" PRIu32, esp_random());
        nvs_handle_t write_handle;
        if (ESP_OK == nvs_open(RF_NAMESPACE, NVS_READWRITE, &write_handle)) {
            SRV_ERROR_CHECK(nvs_set_str(write_handle, SSID_KEY, ssid_suffix));
            SRV_ERROR_CHECK(nvs_set_str(write_handle, PWD_KEY, pwd));
            SRV_ERROR_CHECK(nvs_commit(write_handle));
            nvs_close(write_handle);
        }
    }
    else {
        SRV_ERROR_CHECK(ESP_FAIL);
    }

    SSID = std::string("BIDON_") + ssid_suffix;
    PWD = std::string(pwd);
    return true;
}
