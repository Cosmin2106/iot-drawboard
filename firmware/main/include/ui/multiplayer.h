#pragma once

#include "canvas.h"

class UIMultiplayer : public Canvas {
    bool hosting_;
    std::string message_;

public:
    explicit UIMultiplayer(bool is_hosting);

    void startServer();

    void stopServer();

    void draw() override;
};
