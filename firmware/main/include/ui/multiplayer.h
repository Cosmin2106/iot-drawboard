#pragma once

#include "drawboard.h"
#include "list.h"
#include "utils/multiplayer_utils.h"

class UIMultiplayer : public Canvas {
    UIDrawboard& drawboard_;
    bool hosting_;
    TaskHandle_t p2p_task_handle_ = nullptr;
    TaskHandle_t blink_task_handle_ = nullptr;

public:
    UIMultiplayer(UIDrawboard& target_drawboard, bool is_hosting);

    void startServer();

    void stopServer() const;

    [[nodiscard]] bool isHosting() const { return hosting_; }

    void draw() override;
};

class UIHostsList : public UIList {
    const UIMultiplayer& join_screen_;
    std::vector<p2p_host_mac_t> macs_;

public:
    explicit UIHostsList(const UIMultiplayer& join_screen);

    bool refresh();

    void stopServer() const { join_screen_.stopServer(); }

    void joinCurrentHost() const;
};
