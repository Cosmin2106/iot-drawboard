#include "utils/download_utils.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <memory>

#include "constants.hpp"
#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "freertos/task.h"
#include "hal_extensions.h"
#include "hw_peripherals.h"
#include "mbedtls/base64.h"
#include "nvs.h"
#include "nvs_map.h"
#include "png.h"
#include "utils/conn_utils.h"
#include "utils/secret_utils.h"

static int loaded_drawings = 0;
static uint16_t total_drawings = 0;
static nvs_iterator_t iterator = nullptr;
static httpd_handle_t server = nullptr;

static esp_err_t http_load_next_drawing(httpd_req_t* req) {
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));

    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    char query[32];
    char count[12];
    if (ESP_OK != httpd_req_get_url_query_str(req, query, sizeof(query)) ||
        ESP_OK != httpd_query_key_value(query, "count", count, sizeof(count))) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing or invalid drawing count");
    }
    int drawings_count = 0;
    if (
        const auto [ptr, ec] = std::from_chars(count, count + std::strlen(count), drawings_count);
        ec != std::errc{} || *ptr != '\0' || drawings_count < 1 || drawings_count > constants::drawings::MaxDrawings
    ) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid drawing count");
    }

    if (iterator == nullptr) {
        if (loaded_drawings != 0) {
            loaded_drawings = 0;
            ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
            return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "No more drawings");
        }
        if (const auto err = nvs_entry_find(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_TYPE_BLOB, &iterator);
            err != ESP_OK) {
            ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
            return httpd_resp_send_err(
                req,
                err == ESP_ERR_NVS_NOT_FOUND ? HTTPD_404_NOT_FOUND : HTTPD_500_INTERNAL_SERVER_ERROR,
                "Could not find drawings"
            );
        }
    }
    nvs_entry_info_t info;
    nvs_entry_info(iterator, &info);

    constexpr size_t RawDrawingSize = 1024;
    const auto next_drawing_raw = std::make_unique<uint8_t[]>(RawDrawingSize);
    size_t next_drawing_raw_size = RawDrawingSize;
    nvs_handle_t handle;
    if (ESP_OK != nvs_open_from_partition(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_READONLY, &handle)) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not open drawings partition");
    }
    if (ESP_OK != nvs_get_blob(handle, info.key, next_drawing_raw.get(), &next_drawing_raw_size) ||
        next_drawing_raw_size != RawDrawingSize) {
        nvs_close(handle);
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could retrieve next drawing");
    }
    nvs_close(handle);

    constexpr size_t PngCapacity = 2048;
    constexpr size_t Base64Capacity = 4 * ((PngCapacity + 2) / 3) + 1;
    auto next_drawing_unwrapped = std::make_unique<uint8_t[]>(128 * 64);
    const auto next_drawing_png = std::make_unique<uint8_t[]>(PngCapacity);
    png_alloc_size_t next_drawing_png_size = PngCapacity;
    const auto next_encoding = std::make_unique<uint8_t[]>(Base64Capacity);
    size_t next_encoding_size = 0;

    png_image image_config{
        .opaque = nullptr,
        .version = PNG_IMAGE_VERSION,
        .width = 128,
        .height = 64,
        .format = PNG_FORMAT_RGB_COLORMAP,
        .flags = 0,
        .colormap_entries = 2, // 0 and 1 are the only possible color values
        .warning_or_error = 0,
        .message = ""
    };
    const uint8_t colormap[] = {
        0, 0, 0, // black
        255, 255, 255 // white
    };

    for (int j = 0; j < 64; j++) {
        for (int i = 0; i < 128; i++) {
            next_drawing_unwrapped[j * 128 + i] = (next_drawing_raw[j / 8 * 128 + i] >> (j % 8)) & 1;
        }
    }

    if (!png_image_write_to_memory(
            &image_config,
            next_drawing_png.get(),
            &next_drawing_png_size,
            0,
            next_drawing_unwrapped.get(),
            0,
            colormap) ||
        mbedtls_base64_encode(
            next_encoding.get(),
            Base64Capacity,
            &next_encoding_size,
            next_drawing_png.get(),
            next_drawing_png_size
        )) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "PNG encoding failed");
    }

    std::string response = "[\"";
    response.reserve(next_encoding_size + std::strlen(info.key) + 7);
    response.append(reinterpret_cast<const char*>(next_encoding.get()), next_encoding_size);
    response += "\",\"";
    response += info.key;
    response += "\"]";
    httpd_resp_set_type(req, "application/json");
    if (const auto err = httpd_resp_send(
        req,
        response.data(),
        static_cast<ssize_t>(response.size())
    ); err != ESP_OK) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return err;
    }
    if (++loaded_drawings >= drawings_count) {
        nvs_release_iterator(iterator);
        iterator = nullptr;
        loaded_drawings = 0;
    }
    else {
        nvs_entry_next(&iterator);
    }
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
    return ESP_OK;
}

static esp_err_t read_puzzle_progress(uint8_t& progress) {
    nvs_handle_t handle;
    auto err = nvs_open(PUZZLE_NAMESPACE, NVS_READONLY, &handle);
    if (err == ESP_OK) {
        err = nvs_get_u8(handle, PUZZLE_PROGRESS_KEY, &progress);
        nvs_close(handle);
    }
    return err == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : err;
}

static esp_err_t write_puzzle_progress(const uint8_t progress) {
    nvs_handle_t handle;
    auto err = nvs_open(PUZZLE_NAMESPACE, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_u8(handle, PUZZLE_PROGRESS_KEY, progress);
        if (err == ESP_OK) {
            err = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    return err;
}

static const char* puzzle_initial_text(const char* initial) {
    if (std::strcmp(initial, "MAC") != 0) {
        return initial;
    }
    const auto& mac_text = std::get<2>(puzzle_mac_res);
    if (mac_text.empty()) {
        gen_puzzle_mac();
    }
    return mac_text.c_str();
}

static esp_err_t http_list_drawings(httpd_req_t* req) {
    uint8_t progress = 0;
    read_puzzle_progress(progress);
    const auto* step = progress < constants::puzzle::PuzzleSteps.size()
                           ? &constants::puzzle::PuzzleSteps[progress]
                           : nullptr;
    const bool show_puzzle_image = step && std::strcmp(step->initial, "IMG") == 0;
    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    const bool input_open = puzzle_input_open;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);

    std::string html = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Drawboard</title>
    <link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=IBM+Plex+Mono:wght@400;700&amp;display=swap">
    <style>
        body { font-family: "IBM Plex Mono", monospace; }
        main { min-height: 100vh; }
        img { image-rendering: pixelated; }
        img, button { vertical-align: middle; background-color: white; color: black; border-color: black; }
        button:active { background-color: #ff5555ff; color: white; }
        button { font: inherit; margin-left: .5rem; }
        #puzzle_description { white-space: pre-line; }
        .puzzle-d { color: #ff5555ff; }
        .puzzle-d.black { color: black; }
    </style>
    </head>
<body>
    <main>
        <h1 style="margin-bottom: 0%;"><span class="puzzle-d">D</span>ownload <span class="puzzle-d">D</span>rawings</h1>
        <p>Storage status: <b id="total_drawings">)HTML";
    html += std::to_string(total_drawings);
    html += "</b>/";
    html += std::to_string(constants::drawings::MaxDrawings);
    html += R"HTML(</p>
        <ol id="drawings">
        </ol>
    </main>)HTML";
    if (step) {
        html += R"HTML(
    <p id="puzzle_description">)HTML";
        if (show_puzzle_image) {
            html += R"(<img alt="Puzzle Image" src="data:image/png;base64,)";
            if (ESP_OK != httpd_resp_send_chunk(req, html.data(), static_cast<int>(html.size())) ||
                ESP_OK != httpd_resp_send_chunk(
                    req,
                    constants::puzzle::PuzzleImage,
                    sizeof(constants::puzzle::PuzzleImage) - 1
                )) {
                return ESP_FAIL;
            }
            html = "\">";
        }
        else {
            html += puzzle_initial_text(step->initial);
        }
        html += R"HTML(</p>
    <button id="puzzle_button" type="button">)HTML";
        html += input_open &&
                std::ranges::find(constants::puzzle::StepWithInputs, progress, &std::pair<int, bool>::first) !=
                constants::puzzle::StepWithInputs.end()
                    ? (show_puzzle_image ? "Advance" : "Verify")
                    : step->button;
        html += "</button>";
    }
    html += R"HTML(
    <script type="module">
        const total = )HTML";
    html += std::to_string(total_drawings);
    html += R"HTML(;
        const list = document.getElementById("drawings");
        const stored = document.getElementById("total_drawings");
)HTML";
    if (step) {
        html += R"HTML(
        const description = document.getElementById("puzzle_description");
        const puzzleImage = description.querySelector("img");
        const puzzleButton = document.getElementById("puzzle_button");
        for (const letter of document.querySelectorAll(".puzzle-d")) {
            letter.onclick = () => letter.classList.toggle("black");
        }
        puzzleButton.onclick = async () => {
            try {
                const response = await fetch(puzzleButton.textContent === "Start" ? "/secret?start=1" : "/secret", {
                    headers: {"X-Black-Ds": String(document.querySelectorAll(".puzzle-d.black").length)}
                });
                const text = await response.text();
                if (text === "" && puzzleButton.textContent === "Advance") {
                    return;
                }
                if (text === "IMG" && !puzzleImage) {
                    location.reload();
                    return;
                }
                description.replaceChildren(text === "IMG" ? puzzleImage : text);
                puzzleButton.textContent = response.headers.get("X-Puzzle-Button") || puzzleButton.textContent;
            } catch (error) {
                description.textContent = error.message;
            }
        };
)HTML";
    }
    html += R"HTML(
        for (let i = 0; i < total; ++i) {
            try {
                const response = await fetch(`/drawing?count=${total}`);
                if (!response.ok) {
                    throw new Error(await response.text() || `HTTP ${response.status}`);
                }
                const [base64, key] = await response.json();
                const row = list.appendChild(document.createElement("li"));
                row.dataset.key = key;
                row.style.padding = "8px";
                const image = row.appendChild(document.createElement("img"));
                image.onerror = () => {
                    row.textContent = `Could not display drawing ${i + 1}: PNG decoding failed.`;
                };
                image.src = `data:image/png;base64,${base64}`;
                image.alt = `Drawing ${i + 1}`;
                const download = row.appendChild(document.createElement("button"));
                download.textContent = "Download";
                download.onclick = () => {
                    const link = document.createElement("a");
                    link.href = image.src;
                    link.download = `${key.trim()}.png`;
                    link.click();
                };
                const remove = row.appendChild(document.createElement("button"));
                remove.textContent = "Delete";
                remove.onclick = async () => {
                    if (confirm("Delete this drawing?")) {
                        try {
                            const deleteResponse = await fetch(`/delete?key=${key}`, { method: "POST" });
                            if (!deleteResponse.ok) {
                                throw new Error(await deleteResponse.text() || `HTTP ${deleteResponse.status}`);
                            }
                            row.remove();
                            stored.textContent = String(Number(stored.textContent) - 1);
                        } catch (error) {
                            alert(error.message);
                        }
                    }
                };
            } catch (error) {
                list.appendChild(document.createElement("li")).textContent =
                    `Could not load drawing ${i + 1}: ${error.message}`;
                break;
            }
        }
    </script>
</body>
</html>
)HTML";
    if (show_puzzle_image) {
        if (ESP_OK != httpd_resp_send_chunk(req, html.data(), static_cast<int>(html.size()))) {
            return ESP_FAIL;
        }
        return httpd_resp_send_chunk(req, nullptr, 0);
    }
    return httpd_resp_sendstr(req, html.c_str());
}

static esp_err_t http_delete_drawing(httpd_req_t* req) {
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));

    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    char query[32];
    char raw_key[12];
    if (ESP_OK != httpd_req_get_url_query_str(req, query, sizeof(query)) ||
        ESP_OK != httpd_query_key_value(query, "key", raw_key, sizeof(raw_key))) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing or invalid drawing key");
    }

    const auto key = std::string(raw_key);
    const size_t key_start = key.find_first_not_of(' ');
    const size_t key_end = key.find_last_not_of(' ');

    nvs_handle_t handle, meta_handle;
    if (ESP_OK != nvs_open_from_partition(DRAWINGS_PARTITION, DRAWINGS_NAMESPACE, NVS_READWRITE, &handle)) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not open drawings partition");
    }
    if (ESP_OK != nvs_open_from_partition(DRAWINGS_PARTITION, DRAWINGS_META_NAMESPACE, NVS_READWRITE, &meta_handle)) {
        nvs_close(handle);
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not open drawings metadata");
    }
    if (ESP_OK != nvs_erase_key(handle, key.substr(key_start, key_end - key_start + 1).c_str()) ||
        ESP_OK != nvs_commit(handle)) {
        nvs_close(meta_handle);
        nvs_close(handle);
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not erase drawing");
    }
    nvs_close(handle);

    const uint16_t remaining = total_drawings > 0 ? total_drawings - 1 : 0;
    if (ESP_OK != nvs_set_u16(meta_handle, DRAWINGS_META_CNT, remaining) ||
        ESP_OK != nvs_commit(meta_handle)) {
        nvs_close(meta_handle);
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not update drawings count");
    }
    nvs_close(meta_handle);
    total_drawings = remaining;
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
    return httpd_resp_send(req, nullptr, 0);
}

static esp_err_t reply_to_secret(httpd_req_t* req, const char* text, const esp_err_t err = ESP_OK) {
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
    if (err != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not access puzzle progress");
    }
    httpd_resp_set_type(req, "text/plain");
    return httpd_resp_sendstr(req, text);
}

static esp_err_t http_verify_secret_step(httpd_req_t* req) {
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    uint8_t progress = 0;
    if (const auto err = read_puzzle_progress(progress); err != ESP_OK) {
        return reply_to_secret(req, nullptr, err);
    }
    if (progress >= constants::puzzle::PuzzleSteps.size()) {
        return reply_to_secret(req, constants::puzzle::PuzzleSteps.back().succeeded);
    }

    const auto& [initial, button, succeeded, failed, verify] = constants::puzzle::PuzzleSteps[progress];
    const bool image_mode = std::strcmp(initial, "IMG") == 0;
    const auto input_step = std::ranges::find(
        constants::puzzle::StepWithInputs,
        progress,
        &std::pair<int, bool>::first
    );
    if (input_step != constants::puzzle::StepWithInputs.end()) {
        char query[sizeof("start=1")];
        const bool start = httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
            std::strcmp(query, "start=1") == 0;
        portENTER_CRITICAL(&HWPeripherals::srv_mux);
        if (start) {
            puzzle_input_both_pots = input_step->second;
            puzzle_input_open = true;
        }
        const bool input_open = puzzle_input_open;
        portEXIT_CRITICAL(&HWPeripherals::srv_mux);

        if (start || !input_open) {
            if (image_mode) {
                image_answer = 0;
            }
            httpd_resp_set_hdr(req, "X-Puzzle-Button", input_open ? (image_mode ? "Advance" : "Verify") : button);
            return reply_to_secret(req, puzzle_initial_text(initial));
        }
    }

    int answer = image_mode ? image_answer : 0;
    if (verify == verify_step4 && httpd_req_get_hdr_value_len(req, "X-Black-Ds") == 1) {
        char black_ds[sizeof("2")];
        if (ESP_OK == httpd_req_get_hdr_value_str(req, "X-Black-Ds", black_ds, sizeof(black_ds))) {
            answer = black_ds[0] - '0';
        }
    }

    if (!verify(answer)) {
        if (image_mode) {
            image_answer = 0;
        }
        return reply_to_secret(req, failed);
    }

    if (image_mode) {
        if (++image_answer < 5) {
            return reply_to_secret(req, "");
        }
        image_answer = 0;
    }

    const auto err = write_puzzle_progress(progress + 1);
    if (err == ESP_OK && input_step != constants::puzzle::StepWithInputs.end()) {
        portENTER_CRITICAL(&HWPeripherals::srv_mux);
        puzzle_input_open = false;
        portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    }
    return reply_to_secret(req, succeeded, err);
}

static bool init_server(esp_netif_t*& ap) {
    if (SSID.empty() && !refresh_conn_data()) {
        return false;
    }

    SRV_ERROR_CHECK(esp_netif_init());
    SRV_ERROR_CHECK(esp_event_loop_create_default());
    ap = esp_netif_create_default_wifi_ap();

    constexpr esp_netif_ip_info_t ip{
        .ip = {ESP_IP4TOADDR(10, 0, 0, 1)},
        .netmask = {ESP_IP4TOADDR(255, 255, 255, 0)},
        .gw = {ESP_IP4TOADDR(10, 0, 0, 1)}
    };
    SRV_ERROR_CHECK(esp_netif_dhcps_stop(ap));
    SRV_ERROR_CHECK(esp_netif_set_ip_info(ap, &ip));
    SRV_ERROR_CHECK(esp_netif_dhcps_start(ap));

    wifi_init_config_t wifi_init = WIFI_INIT_CONFIG_DEFAULT();
    SRV_ERROR_CHECK(esp_wifi_init(&wifi_init));

    wifi_config_t wifi_config{};
    std::memcpy(wifi_config.ap.ssid, SSID.c_str(), SSID.length());
    std::memcpy(wifi_config.ap.password, PWD.c_str(), PWD.length());
    wifi_config.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK;
    wifi_config.ap.max_connection = 5;

    SRV_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    SRV_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    SRV_ERROR_CHECK(esp_wifi_start());

    httpd_config_t server_config = HTTPD_DEFAULT_CONFIG();
    SRV_ERROR_CHECK(httpd_start(&server, &server_config));

    total_drawings = 0;
    nvs_handle_t handle;
    if (ESP_OK == nvs_open_from_partition(DRAWINGS_PARTITION, DRAWINGS_META_NAMESPACE, NVS_READONLY, &handle)) {
        ESP_ERROR_CHECK(nvs_get_u16(handle, DRAWINGS_META_CNT, &total_drawings));
        nvs_close(handle);
    }

    constexpr httpd_uri_t server_routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = http_list_drawings, .user_ctx = nullptr},
        {.uri = "/drawing", .method = HTTP_GET, .handler = http_load_next_drawing, .user_ctx = nullptr},
        {.uri = "/delete", .method = HTTP_POST, .handler = http_delete_drawing, .user_ctx = nullptr},
        {.uri = "/secret", .method = HTTP_GET, .handler = http_verify_secret_step, .user_ctx = nullptr}
    };
    for (const auto& route : server_routes) {
        SRV_ERROR_CHECK(httpd_register_uri_handler(server, &route));
    }

    return true;
}

void download_task(void*) {
    esp_netif_t* ap = nullptr;
    const bool started = init_server(ap);

    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    const bool stopping = HWPeripherals::server_state == HWPeripherals::SERVER_STOPPING;
    if (!stopping) {
        HWPeripherals::server_state = started ? HWPeripherals::SERVER_RUNNING : HWPeripherals::SERVER_ERROR;
    }
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    if (started && !stopping) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
    }

    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    if (server) {
        ESP_ERROR_CHECK(httpd_stop(server));
        server = nullptr;
    }
    puzzle_mac_res = {};
    nvs_release_iterator(iterator);
    iterator = nullptr;
    loaded_drawings = 0;
    esp_err_t err = ESP_OK;
    if (ap) {
        err = esp_wifi_stop();
        if (err == ESP_OK) {
            err = esp_wifi_deinit();
        }
        if (err == ESP_OK || err == ESP_ERR_WIFI_NOT_INIT) {
            esp_netif_destroy_default_wifi(ap);
            err = esp_event_loop_delete_default();
        }
    }

    ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));

    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    puzzle_input_open = false;
    HWPeripherals::server_state = err == ESP_OK ? HWPeripherals::SERVER_OFF : HWPeripherals::SERVER_ERROR;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    vTaskDelete(nullptr);
}
