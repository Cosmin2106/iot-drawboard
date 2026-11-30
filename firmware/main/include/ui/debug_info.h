#pragma once

#include "canvas.h"

class UIDebugInfo : public Canvas {
    std::string mac_addr_str_;

public:
    UIDebugInfo(portMUX_TYPE& mux, const std::string& title);

    void draw() override;
};
