#pragma once

#include <array>
#include <memory>
#include <optional>
#include <utility>

#include "canvas.h"
#include "storage_full_alert.hpp"

using Drawing = std::array<uint8_t, 1024>;

inline std::unique_ptr<Drawing> drawing;

class UIDrawboard : public Canvas {
    bool is_peer_enabled_ = false;
    std::pair<uint8_t, uint8_t> cursor_{};
    std::pair<uint8_t, uint8_t> cursor_prev_{};
    bool has_previous_cursor_ = false;
    std::optional<std::pair<uint8_t, uint8_t>> peer_cursor_;
    std::optional<std::pair<uint8_t, uint8_t>> peer_cursor_prev_;
    UIStorageFullAlert& alert_;

    static uint8_t cursorPosition(const int percentage, const int extent) { return percentage * extent / 100; }

public:
    UIDrawboard(UIStorageFullAlert&, bool partner_on);

    [[nodiscard]] Canvas& getAlertRef() const { return alert_; }

    std::pair<uint8_t, uint8_t> getCursor() { return cursor_; }

    void updateCursor(const std::pair<uint8_t, uint8_t>& cursor) { cursor_ = cursor; }

    void updatePeerCursor(const uint8_t x, const uint8_t y) { peer_cursor_.emplace(x, y); }

    void resetStroke() {
        has_previous_cursor_ = false;
        peer_cursor_prev_.reset();
    }

    void resetPeerCursor() {
        peer_cursor_.reset();
        peer_cursor_prev_.reset();
    }

    void draw() override;
};
