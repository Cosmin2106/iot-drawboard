#pragma once

#include <utility>

#include "canvas.h"

class UIDrawboard : public Canvas {
    bool is_partner_enabled_ = false;
    std::pair<int, int> cursor_{};
    std::pair<int, int> partner_cursor_{};

public:
    explicit UIDrawboard();

    void updateCursor(const std::pair<int, int>& cursor) { cursor_ = cursor; }

    void updatePartnerCursor(const int x, const int y) { partner_cursor_.first = x, partner_cursor_.second = y; }

    void draw() override;
};
