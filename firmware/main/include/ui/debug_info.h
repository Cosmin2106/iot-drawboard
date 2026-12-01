#pragma once

#include "canvas.h"

class UIDebugInfo : public Canvas {
    std::string mac_addr_str_;

public:
    explicit UIDebugInfo();

    void draw() override;
};
