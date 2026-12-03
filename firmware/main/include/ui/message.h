#pragma once

#include "canvas.h"

class UIMessage : public Canvas {
    std::string message_;
    void (*on_select_)();

public:
    UIMessage(std::string title, std::string msg, void (*on_select)() = nullptr);

    void onSelect() const;

    void draw() override;
};
