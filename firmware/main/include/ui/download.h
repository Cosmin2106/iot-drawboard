#pragma once

#include "canvas.h"

static void download_task(void*);

class UIDownload : public Canvas {
    bool server_active_ = false;

public:
    explicit UIDownload(portMUX_TYPE& mux);

    void startServer();

    void stopServer();

    void draw() override;
};
