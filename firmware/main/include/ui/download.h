#pragma once

#include "canvas.h"

static void download_task(void*);

static enum SERVER_STATE {
    SERVER_OFF,
    SERVER_INITIALIZING,
    SERVER_RUNNING,
    SERVER_ERROR
} server_state = SERVER_OFF;

static portMUX_TYPE srv_mux = portMUX_INITIALIZER_UNLOCKED;

class UIDownload : public Canvas {
    TaskHandle_t dw_task_handle_ = nullptr;

public:
    explicit UIDownload(portMUX_TYPE& hw_mux);

    void startServer();

    void stopServer();

    void draw() override;
};
