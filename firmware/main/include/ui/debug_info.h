#pragma once

#include "canvas.h"

class UIDebugInfo : public Canvas {
    std::string mac_addr_str_;

public:
    explicit UIDebugInfo(portMUX_TYPE& mux);

    void draw() override;
};
