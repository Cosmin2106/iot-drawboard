#include "utils/multiplayer_utils.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <optional>
#include <vector>

#include "constants.hpp"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/task.h"
#include "hal_extensions.h"
#include "hw_peripherals.h"
#include "driver/gpio.h"
#include "utils/conn_utils.h"

namespace multiplayer = constants::multiplayer;

static QueueHandle_t espnow_queue = nullptr;

std::vector<discovered_host_t> hosts_list;
SemaphoreHandle_t hosts_mux = nullptr;
p2p_host_mac_t chosen_peer;

void request_join(const p2p_host_mac_t& host_mac) {
    if (!espnow_queue) {
        return;
    }
    espnow_event_t event;
    event.id = ESPNOW_JOIN_REQUEST;
    event.info.join_mac = host_mac;
    xQueueSend(espnow_queue, &event, 0);
}

void request_cursor_change() {
    if (!espnow_queue) {
        return;
    }
    espnow_event_t event;
    event.id = ESPNOW_CURSOR_CHANGE_REQUEST;
    event.info.join_mac = chosen_peer;
    xQueueSend(espnow_queue, &event, 0);
}

static bool send_packet(const uint8_t* peer_mac, const uint8_t* packet, size_t p_len, const wifi_interface_t iface) {
    if (!esp_now_is_peer_exist(peer_mac)) {
        esp_now_peer_info_t peer_info{};
        std::memcpy(peer_info.peer_addr, peer_mac, sizeof(peer_info.peer_addr));
        peer_info.ifidx = iface;
        if (ESP_OK != esp_now_add_peer(&peer_info)) {
            return false;
        }
    }
    return ESP_OK == esp_now_send(peer_mac, packet, p_len);
}

static void espnow_send_cb(const esp_now_send_info_t* tx_info, const esp_now_send_status_t status) {
    if (!tx_info || !tx_info->des_addr) {
        return;
    }

    espnow_event_t event{};
    event.id = ESPNOW_SEND_CB;
    event.info.send_cb.status = status;
    std::memcpy(event.info.send_cb.mac_addr, tx_info->des_addr, ESP_NOW_ETH_ALEN);
    xQueueSend(espnow_queue, &event, 0);
}

static void espnow_recv_cb(const esp_now_recv_info_t* recv_info, const uint8_t* data, const int len) {
    if (!recv_info || !recv_info->src_addr || !data || len <= 0) {
        return;
    }

    espnow_event_t event{};
    event.id = ESPNOW_RECV_CB;
    event.info.recv_cb.data = static_cast<uint8_t*>(std::malloc(len));
    if (!event.info.recv_cb.data) {
        return;
    }
    event.info.recv_cb.data_len = len;
    std::memcpy(event.info.recv_cb.mac_addr, recv_info->src_addr, ESP_NOW_ETH_ALEN);
    std::memcpy(event.info.recv_cb.data, data, len);
    if (pdTRUE != xQueueSend(espnow_queue, &event, 0)) {
        std::free(event.info.recv_cb.data);
    }
}

static bool init_espnow(const bool is_hosting) {
    if (!hosts_mux) {
        hosts_mux = xSemaphoreCreateMutex();
        SRV_ERROR_CHECK(hosts_mux ? ESP_OK : ESP_ERR_NO_MEM);
    }

    if (SSID.empty() && !refresh_conn_data()) {
        return false;
    }

    SRV_ERROR_CHECK(esp_netif_init());
    SRV_ERROR_CHECK(esp_event_loop_create_default());
    const wifi_init_config_t wifi_init = WIFI_INIT_CONFIG_DEFAULT();
    SRV_ERROR_CHECK(esp_wifi_init(&wifi_init));
    SRV_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    SRV_ERROR_CHECK(esp_wifi_set_mode(is_hosting ? WIFI_MODE_AP : WIFI_MODE_STA));
    SRV_ERROR_CHECK(esp_wifi_start());
    SRV_ERROR_CHECK(esp_wifi_set_channel(multiplayer::ESPNOWChannel, WIFI_SECOND_CHAN_NONE));

    espnow_queue = xQueueCreate(8, sizeof(espnow_event_t));
    SRV_ERROR_CHECK(espnow_queue == nullptr ? ESP_FAIL : ESP_OK);

    SRV_ERROR_CHECK(esp_now_init());
    SRV_ERROR_CHECK(esp_now_register_send_cb(espnow_send_cb));
    SRV_ERROR_CHECK(esp_now_register_recv_cb(espnow_recv_cb));

    esp_now_peer_info_t broadcast_peer{};
    std::memset(broadcast_peer.peer_addr, 0xFF, sizeof(broadcast_peer.peer_addr));
    broadcast_peer.ifidx = is_hosting ? WIFI_IF_AP : WIFI_IF_STA;
    SRV_ERROR_CHECK(esp_now_add_peer(&broadcast_peer));

    return true;
}

void blinking_task(void* arg) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    const auto p2p_task_handle = *static_cast<TaskHandle_t*>(arg);

    portENTER_CRITICAL(&HWPeripherals::p2p_mux);
    auto p2p_state = HWPeripherals::p2p_state;
    portEXIT_CRITICAL(&HWPeripherals::p2p_mux);

    while (p2p_state == HWPeripherals::P2P_HOSTING) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 1));
        vTaskDelay(pdMS_TO_TICKS(50));
        ESP_ERROR_CHECK(gpio_set_level(LED_PIN, 0));
        vTaskDelay(pdMS_TO_TICKS(1500));

        portENTER_CRITICAL(&HWPeripherals::p2p_mux);
        p2p_state = HWPeripherals::p2p_state;
        portEXIT_CRITICAL(&HWPeripherals::p2p_mux);
    }
    xTaskNotifyGive(p2p_task_handle);
    vTaskDelete(nullptr);
}

void espnow_task(void* arg) {
    const auto [blink_task_handle, p2p_task_handle, is_hosting, d_ref] = *static_cast<p2p_task_params_t*>(arg);
    const bool started = init_espnow(is_hosting);

    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    const bool stopping = HWPeripherals::server_state == HWPeripherals::SERVER_STOPPING;
    if (started && !stopping) {
        portENTER_CRITICAL(&HWPeripherals::p2p_mux);
        HWPeripherals::p2p_state = is_hosting ? HWPeripherals::P2P_HOSTING : HWPeripherals::P2P_JOINING;
        portEXIT_CRITICAL(&HWPeripherals::p2p_mux);
        HWPeripherals::server_state = HWPeripherals::SERVER_RUNNING;
    }
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);

    xTaskNotifyGive(*blink_task_handle);

    uint8_t announce[constants::connection::SSIDLength + 1] = {ANNOUNCE};
    std::snprintf(reinterpret_cast<char*>(announce + 1), constants::connection::SSIDLength, "%s", SSID.c_str());
    constexpr uint8_t host_accept[] = {ACCEPT};

    const auto iface = is_hosting ? WIFI_IF_AP : WIFI_IF_STA;
    TickType_t last_announce = xTaskGetTickCount() - multiplayer::AnnounceInterval;
    std::optional<p2p_host_mac_t> pending_mac;
    TickType_t pending_since = 0;

    while (started && !stopping) {
        portENTER_CRITICAL(&HWPeripherals::p2p_mux);
        const auto p2p_state = HWPeripherals::p2p_state;
        portEXIT_CRITICAL(&HWPeripherals::p2p_mux);
        if (p2p_state == HWPeripherals::P2P_STOPPED) {
            break;
        }

        const auto now = xTaskGetTickCount();
        auto wait = multiplayer::AnnounceInterval;

        if (p2p_state == HWPeripherals::P2P_HOSTING) {
            if (now - last_announce >= multiplayer::AnnounceInterval) {
                constexpr uint8_t broadcast[ESP_NOW_ETH_ALEN] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
                send_packet(broadcast, announce, sizeof(announce), iface);
                last_announce = now;
            }
            wait = multiplayer::AnnounceInterval - (now - last_announce);
        }
        else if (!is_hosting) {
            xSemaphoreTake(hosts_mux, portMAX_DELAY);
            std::erase_if(hosts_list, [now, &wait](const discovered_host_t& host) {
                const auto age = now - host.last_seen;
                if (age >= multiplayer::HostTimeout) {
                    return true;
                }
                wait = std::min(wait, multiplayer::HostTimeout - age);
                return false;
            });
            xSemaphoreGive(hosts_mux);
        }

        espnow_event_t event{};
        if (pdTRUE != xQueueReceive(espnow_queue, &event, wait)) {
            continue;
        }

        bool connected = false;
        const auto received_at = xTaskGetTickCount();
        if (pending_mac && received_at - pending_since >= multiplayer::HandshakeTimeout) {
            pending_mac.reset();
        }

        switch (event.id) {
        case ESPNOW_CURSOR_CHANGE_REQUEST:
            if (p2p_state == HWPeripherals::P2P_CONNECTED) {
                uint8_t cursor[3] = {CURSOR};
                const auto [x, y] = d_ref->getCursor();
                cursor[1] = x;
                cursor[2] = y;
                send_packet(chosen_peer.data(), cursor, sizeof(cursor), iface);
            }
            break;
        case ESPNOW_JOIN_REQUEST:
            if (p2p_state == HWPeripherals::P2P_JOINING && !pending_mac) {
                constexpr uint8_t join[] = {JOIN};
                if (send_packet(event.info.join_mac.data(), join, sizeof(join), iface)) {
                    pending_mac = event.info.join_mac;
                    pending_since = received_at;
                }
            }
            break;
        case ESPNOW_SEND_CB:
            if (p2p_state == HWPeripherals::P2P_HOSTING && pending_mac &&
                std::ranges::equal(event.info.send_cb.mac_addr, *pending_mac)) {
                pending_mac.reset();
                if (event.info.send_cb.status == ESP_NOW_SEND_SUCCESS) {
                    std::ranges::copy(event.info.send_cb.mac_addr, chosen_peer.begin());
                    connected = true;
                }
            }
            break;
        case ESPNOW_RECV_CB: {
            const auto& recv = event.info.recv_cb;

            if (
                const uint8_t packet_type = recv.data[0];
                p2p_state == HWPeripherals::P2P_HOSTING &&
                packet_type == JOIN &&
                !pending_mac
            ) {
                if (send_packet(recv.mac_addr, host_accept, sizeof(host_accept), iface)) {
                    std::ranges::copy(recv.mac_addr, pending_mac.emplace().begin());
                    pending_since = received_at;
                }
            }
            else if (p2p_state == HWPeripherals::P2P_JOINING && packet_type == ACCEPT &&
                pending_mac && std::ranges::equal(recv.mac_addr, *pending_mac)) {
                std::ranges::copy(recv.mac_addr, chosen_peer.begin());
                connected = true;
                pending_mac.reset();
            }
            else if (p2p_state == HWPeripherals::P2P_JOINING && packet_type == ANNOUNCE) {
                p2p_host_id_t host_id{};
                std::memcpy(host_id.data(), recv.data + 1, constants::connection::SSIDLength);
                xSemaphoreTake(hosts_mux, portMAX_DELAY);
                if (const auto host = std::ranges::find(hosts_list, host_id, &discovered_host_t::host_id);
                    host != hosts_list.end()) {
                    host->last_seen = received_at;
                }
                else {
                    hosts_list.push_back({.host_id = host_id, .host_mac = {}, .last_seen = received_at});
                    std::ranges::copy(recv.mac_addr, hosts_list.back().host_mac.begin());
                }
                xSemaphoreGive(hosts_mux);
            }
            else if (p2p_state == HWPeripherals::P2P_CONNECTED && packet_type == CURSOR) {
                portENTER_CRITICAL(&HWPeripherals::p2p_mux);
                d_ref->updatePeerCursor(recv.data[1], recv.data[2]);
                HWPeripherals::peer_cursor_update_cnt++;
                portEXIT_CRITICAL(&HWPeripherals::p2p_mux);
            }
            std::free(recv.data);
            break;
        }
        }

        if (connected) {
            portENTER_CRITICAL(&HWPeripherals::p2p_mux);
            if (HWPeripherals::p2p_state == p2p_state) {
                HWPeripherals::p2p_state = HWPeripherals::P2P_CONNECTED;
            }
            portEXIT_CRITICAL(&HWPeripherals::p2p_mux);
        }
    }

    if (hosts_mux && pdTRUE == xSemaphoreTake(hosts_mux, portMAX_DELAY)) {
        hosts_list.clear();
        xSemaphoreGive(hosts_mux);
    }
    esp_now_deinit();
    esp_err_t err = esp_wifi_stop();
    if (err == ESP_OK) {
        err = esp_wifi_deinit();
    }
    if (err == ESP_OK || err == ESP_ERR_WIFI_NOT_INIT) {
        err = esp_event_loop_delete_default();
    }
    if (espnow_queue) {
        espnow_event_t event{};
        while (pdTRUE == xQueueReceive(espnow_queue, &event, 0)) {
            if (event.id == ESPNOW_RECV_CB) {
                std::free(event.info.recv_cb.data);
            }
        }
        vQueueDelete(espnow_queue);
        espnow_queue = nullptr;
    }

    portENTER_CRITICAL(&HWPeripherals::p2p_mux);
    HWPeripherals::p2p_state = HWPeripherals::P2P_STOPPED;
    portEXIT_CRITICAL(&HWPeripherals::p2p_mux);

    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    portENTER_CRITICAL(&HWPeripherals::srv_mux);
    *blink_task_handle = nullptr;
    *p2p_task_handle = nullptr;
    HWPeripherals::server_state =
        err == ESP_OK && (started || HWPeripherals::server_state == HWPeripherals::SERVER_STOPPING)
            ? HWPeripherals::SERVER_OFF
            : HWPeripherals::SERVER_ERROR;
    portEXIT_CRITICAL(&HWPeripherals::srv_mux);
    vTaskDelete(nullptr);
}
