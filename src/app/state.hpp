#pragma once

#include "bar/bar.hpp"
#include "bar/popups/player.hpp"
#include "utils/cava.hpp"
#include "vars.hpp"

namespace JES::app {

struct AppState {
    int clicks = 0;
    bool workspace_hover = false;
    bool show_date = false;
    std::string current_time = "";
    std::string current_date = "";
    JES::VarsData vars;
    JES::BarData bar;
    JES::CavaData cava_data;
    JES::PlayerState player;
};

} // namespace JES::app
