#pragma once

#include "canvas.h"

class UIMultiplayer : public Canvas {
    bool hosting_;
    TaskHandle_t p2p_task_handle_ = nullptr;
    TaskHandle_t blink_task_handle_ = nullptr;

public:
    explicit UIMultiplayer(bool is_hosting);

    void startServer();

    void stopServer() const;

    void draw() override;
};
