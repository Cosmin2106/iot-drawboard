#pragma once

#include <array>
#include <vector>

#include "esp_now.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "utils/conn_utils.h"

constexpr int ESPNOWChannel = 1;
constexpr TickType_t AnnounceInterval = pdMS_TO_TICKS(250);
constexpr TickType_t HostTimeout = pdMS_TO_TICKS(1000);

enum : uint8_t {
    ANNOUNCE = 1,
    JOIN,
    ACCEPT,
    CURSOR
};

typedef enum {
    ESPNOW_SEND_CB,
    ESPNOW_RECV_CB,
} espnow_event_id_t;

typedef struct {
    uint8_t mac_addr[ESP_NOW_ETH_ALEN];
    esp_now_send_status_t status;
} espnow_event_send_cb_t;

typedef struct {
    uint8_t mac_addr[ESP_NOW_ETH_ALEN];
    uint8_t* data;
    int data_len;
} espnow_event_recv_cb_t;

typedef union {
    espnow_event_send_cb_t send_cb;
    espnow_event_recv_cb_t recv_cb;
} espnow_event_info_t;

typedef struct {
    espnow_event_id_t id;
    espnow_event_info_t info;
} espnow_event_t;

typedef struct {
    TaskHandle_t *blink_task_handle;
    TaskHandle_t *p2p_task_handle;
    bool is_hosting;
} p2p_task_params_t;

using p2p_host_id_t = std::array<uint8_t, SSIDLength>;

typedef struct {
    p2p_host_id_t host_id;
    TickType_t last_seen;
} discovered_host_t;

extern std::vector<discovered_host_t> hosts_list;
extern SemaphoreHandle_t hosts_mux;

void blinking_task(void*);

void espnow_task(void*);
