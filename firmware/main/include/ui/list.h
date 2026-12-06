#pragma once

#include <algorithm>
#include <vector>

#include "canvas.h"

class UIList : public Canvas {
    static constexpr int ListItemHeight = 15;

    int first_visible_item_ = 0;
    std::vector<std::string> items_;

protected:
    int position_ = 0;

public:
    explicit UIList(std::string title, std::vector<std::string> items = {});

    void setItems(std::vector<std::string> items);

    void setCurrentPosition(int pos);

    [[nodiscard]] int getCurrentPosition() const;

    [[nodiscard]] unsigned int size() const { return items_.size(); }

    void draw() override;
};
