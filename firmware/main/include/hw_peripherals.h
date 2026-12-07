#pragma once

#include "max17048.h"
#include "u8g2.h"
#include "esp_adc/adc_oneshot.h"
#include "hal/adc_types.h"
#include "portmacro.h"

#define CT_RAW_0_PCT    3300
#define CT_RAW_100_PCT  50

class HWPeripherals {
    static adc_oneshot_unit_handle_t adc_;
    static adc_channel_t channel_ct1_;
    static adc_channel_t channel_ct2_;
    static max17048_handle_t bat_gauge_;

public:
    enum ServerState {
        SERVER_OFF,
        SERVER_INITIALIZING,
        SERVER_RUNNING,
        SERVER_STOPPING,
        SERVER_ERROR
    };

    enum P2PState {
        P2P_STOPPED,
        P2P_JOINING,
        P2P_HOSTING,
        P2P_CONNECTED
    };

    static uint32_t peer_cursor_update_cnt;

    static ServerState server_state;

    static P2PState p2p_state;

    static portMUX_TYPE hw_mux;
    static portMUX_TYPE srv_mux;
    static portMUX_TYPE p2p_mux;

    static bool trigger_left_pressed;
    static bool trigger_right_pressed;
    static int pot_left_perc;
    static int pot_right_perc;
    static float bat_perc_raw;
    static float bat_v;
    static u8g2_t dd;

    HWPeripherals() = default;

    HWPeripherals(const HWPeripherals&) = delete;

    HWPeripherals(HWPeripherals&&) = delete;

    HWPeripherals& operator=(const HWPeripherals&) = delete;

    HWPeripherals& operator=(HWPeripherals&&) = delete;

    static void init();

    static HWPeripherals& instance();

    static void updateInputs();
};
