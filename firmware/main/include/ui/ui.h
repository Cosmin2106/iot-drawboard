#pragma once

#include <map>
#include <tuple>
#include <vector>

#include "canvas.h"
#include "hw_peripherals.h"

typedef struct {
    int node_id;
    Canvas* from;
    Canvas* to;
} ui_node_t;

class UI {
    typedef struct {
        bool trigger_left_pressed;
        bool trigger_right_pressed;
        int pot_left_perc;
        int pot_right_perc;
        int bat_perc;
        HWPeripherals::ServerState server_state;
        HWPeripherals::P2PState p2p_state;
        uint32_t peer_cursor_updates;
    } tracked_hw_state_t;

    friend bool operator==(const tracked_hw_state_t& left, const tracked_hw_state_t& right) {
        return left.trigger_left_pressed == right.trigger_left_pressed
            && left.trigger_right_pressed == right.trigger_right_pressed
            && left.pot_left_perc == right.pot_left_perc
            && left.pot_right_perc == right.pot_right_perc
            && left.bat_perc == right.bat_perc
            && left.server_state == right.server_state
            && left.p2p_state == right.p2p_state
            && left.peer_cursor_updates == right.peer_cursor_updates;
    }

    static tracked_hw_state_t current_hw_state_, old_hw_state_;
    static std::map<Canvas*, std::vector<ui_node_t>> ui_graph_;
    inline static Canvas* active_screen_ = nullptr;
    static bool change_screens_;

    static void setActiveScreen(Canvas& screen);

    static void select(int node_id);

    static void back();

    static void lazyDraw();

public:
    UI() = default;

    UI(const UI&) = delete;

    UI(UI&&) = delete;

    UI& operator=(const UI&) = delete;

    UI& operator=(UI&&) = delete;

    static void addScreen(Canvas& screen, bool focused,
                          std::vector<std::tuple<int, Canvas*, Canvas*>> screen_nav_map);

    static void draw();
};
