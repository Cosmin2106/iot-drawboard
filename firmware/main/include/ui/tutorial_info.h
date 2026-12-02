#pragma once

#include "canvas.h"

class UITutorialInfo : public Canvas {
    std::string message_;

public:
    explicit UITutorialInfo(std::string msg);

    void draw() override;
};
