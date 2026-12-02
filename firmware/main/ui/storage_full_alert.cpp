#include "ui/storage_full_alert.h"

UIStorageFullAlert::UIStorageFullAlert(Canvas& drawboard_screen, bool (*drawings_full)()) :
    UIAlert("Storage is full!", "Free", "Cancel"), drawboard_screen_(drawboard_screen), drawings_full_(drawings_full) {
}

Canvas& UIStorageFullAlert::destination() {
    return drawings_full_() ? *this : drawboard_screen_;
}
