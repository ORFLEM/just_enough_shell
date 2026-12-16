#pragma once

#include "CoreAura/overlay.hpp"
#include "jes_lib/plugin_config.hpp"
#include "bar/workspace_strip.hpp"
#include "utils/cava.hpp"
#include <optional>

namespace JES::app {

struct AppConfig {
    bool vsync = true;
    bool custom_wallpaper_engine = false;
    bool do_not_disturb = false;
    bool enableScreenshotNotif = true;
    JES::CoreAuraOptions core_aura;
    bool disable_corners = false;
    std::vector<std::string> logout_command;
    int  tickrate = 60;
    std::string changeShader;
    std::string wm = "auto";
    std::string wm_type = "auto";
    bool disableCava = false;
    JES::CavaType cava_type = JES::CavaType::stereospec;
    std::string bar_position = "top";
    bool side_bar() const { return bar_position=="left" || bar_position=="right"; }
    bool right_bar() const { return bar_position=="right"; }
    JES::workspace_strip::Options workspaces;
    bool minibar = false;
    float minibarSize = 1920.f;
    bool nanoPlayer = false;
    float nanoPlrSize = 200;
    bool enable_base16 = false;
    bool remember_ui = true;
    JES::PluginConfig plugins;
    std::string theme_mode = "dark";
};

std::optional<AppConfig> load_app_config();

} // namespace JES::app
