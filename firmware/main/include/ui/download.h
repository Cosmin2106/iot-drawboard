#pragma once

#include "canvas.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

class UIDownload : public Canvas {
    TaskHandle_t dw_task_handle_ = nullptr;

public:
    explicit UIDownload();

    void startServer();

    void stopServer();

    void draw() override;
};
