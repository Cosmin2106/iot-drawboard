#pragma once

#include <string>

#include "esp_http_server.h"

#define SRV_ERROR_CHECK(x) do { \
    err_code = x; \
    if (err_code != ESP_OK) { \
        err_line = __LINE__; \
        return false; \
    } \
} while (0)

extern std::string SSID;
extern std::string PWD;
extern int err_line;
extern int err_code;

bool refresh_conn_data();

void download_task(void*);
