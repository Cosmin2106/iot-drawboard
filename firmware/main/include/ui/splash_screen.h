#pragma once

#include "canvas.h"

class UISplashScreen : public Canvas {
    std::string message_;

public:
    explicit UISplashScreen(std::string msg);

    void draw() override;
};
