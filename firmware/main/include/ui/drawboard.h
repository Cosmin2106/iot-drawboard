#pragma once

#include <array>
#include <memory>
#include <utility>

#include "canvas.h"
#include "storage_full_alert.h"

using Drawing = std::array<uint8_t, 1024>;

inline std::unique_ptr<Drawing> drawing;

class UIDrawboard : public Canvas {
    bool is_partner_enabled_ = false;
    std::pair<int, int> cursor_{};
    std::pair<int, int> cursor_prev_{};
    bool has_previous_cursor_ = false;
    std::pair<int, int> partner_cursor_{};
    std::pair<int, int> partner_cursor_prev_{};
    UIStorageFullAlert& alert_;

    static int cursorPosition(const int percentage, const int extent) { return percentage * extent / 100; }

public:
    UIDrawboard(UIStorageFullAlert&, bool partner_on);

    [[nodiscard]] Canvas& getAlertRef() const { return alert_; }

    void updateCursor(const std::pair<int, int>& cursor) { cursor_ = cursor; }

    void updatePartnerCursor(const int x, const int y) { partner_cursor_.first = x, partner_cursor_.second = y; }

    void resetStroke() { has_previous_cursor_ = false; }

    void draw() override;
};
