#pragma once

#include "canvas.h"

class UIMultiplayer : public Canvas {
    std::string message_;

public:
    explicit UIMultiplayer(bool is_hosting);

    void draw() override;
};
