#include "ui/drawboard.h"

#include <cstring>

#include "hw_peripherals.h"
#include "u8g2.h"
#include "utils/multiplayer_utils.h"

UIDrawboard::UIDrawboard(UIStorageFullAlert& storage_full_alert, const bool partner_on) :
    Canvas(false, ""), is_peer_enabled_(partner_on), alert_(storage_full_alert) {
}

void UIDrawboard::draw() {
    if (!isFocused()) {
        return;
    }
    if (!drawing) {
        drawing = std::make_unique<Drawing>();
    }
    beginDraw();

    portENTER_CRITICAL(&HWPeripherals::hw_mux);
    updateCursor({
        cursorPosition(HWPeripherals::pot_left_perc, u8g2_GetDisplayWidth(&HWPeripherals::dd) - 1),
        cursorPosition(HWPeripherals::pot_right_perc, u8g2_GetDisplayHeight(&HWPeripherals::dd) - 1)
    });
    portEXIT_CRITICAL(&HWPeripherals::hw_mux);

    if (!has_previous_cursor_) {
        cursor_prev_ = cursor_;
        peer_cursor_prev_ = peer_cursor_;
        has_previous_cursor_ = true;
    }

    std::memcpy(u8g2_GetBufferPtr(&HWPeripherals::dd), drawing->data(), drawing->size());

    u8g2_DrawLine(&HWPeripherals::dd, cursor_.first, cursor_.second, cursor_prev_.first, cursor_prev_.second);
    if (cursor_ != cursor_prev_) {
        request_cursor_change();
    }
    if (is_peer_enabled_) {
        portENTER_CRITICAL(&HWPeripherals::p2p_mux);
        const bool first_peer_draw = HWPeripherals::peer_cursor_update_cnt <= 1;
        portEXIT_CRITICAL(&HWPeripherals::p2p_mux);
        if (!first_peer_draw) {
            u8g2_DrawLine(
                &HWPeripherals::dd,
                peer_cursor_.first,
                peer_cursor_.second,
                peer_cursor_prev_.first,
                peer_cursor_prev_.second
            );
        }
        peer_cursor_prev_ = peer_cursor_;

    }
    cursor_prev_ = cursor_;

    std::memcpy(drawing->data(), u8g2_GetBufferPtr(&HWPeripherals::dd), drawing->size());

    u8g2_SetDrawColor(&HWPeripherals::dd, 0);
    u8g2_DrawDisc(&HWPeripherals::dd, cursor_.first, cursor_.second, 2, U8G2_DRAW_ALL);
    u8g2_SetDrawColor(&HWPeripherals::dd, 1);
    u8g2_DrawDisc(&HWPeripherals::dd, cursor_.first, cursor_.second, 1, U8G2_DRAW_ALL);
    u8g2_SetDrawColor(&HWPeripherals::dd, 0);
    u8g2_DrawPixel(&HWPeripherals::dd, cursor_.first, cursor_.second);

    endDraw();
}
