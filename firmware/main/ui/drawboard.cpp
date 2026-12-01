#include "ui/drawboard.h"

UIDrawboard::UIDrawboard() : Canvas(false, "") {
}

void UIDrawboard::draw() {
    if (!isFocused()) {
        return;
    }
    beginDraw();

    endDraw();
}
