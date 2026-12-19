#pragma once

#include "CoreAura/overlay.hpp"
#include "app/config_timezone.hpp"
#include "app/config_dycon.hpp"
#include "jes_lib/plugin_config.hpp"
#include "bar/workspace_strip.hpp"
#include "utils/cava.hpp"
#include "wallpaper/wallpaper.hpp"
#include <optional>

namespace JES::app {

struct AppConfig {
    config_dycon::Config dycon;
    bool vsync = true;
    bool custom_wallpaper_engine = false;
    bool do_not_disturb = false;
    bool enableScreenshotNotif = true;
    JES::CoreAuraOptions core_aura;
    bool disable_corners = false;
    std::vector<std::string> logout_command;
    int  tickrate = 60;
    std::optional<config_timezone::Zone> timezone;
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
    bool jwindow_button = false;
    JES::PluginConfig plugins;
    std::optional<JES::Wallpaper::EngineConfig> wallpaper_engine;
    std::optional<std::vector<std::string>> wallpaper_static_dirs, wallpaper_video_dirs, wallpaper_shader_dirs;
    std::optional<std::string> theme_style, v2_theme_mode;
    bool user_theme_templates=false, high_contrast=false;
    std::string launcher_picture;
    std::string theme_mode = "dark";
};

std::optional<AppConfig> load_app_config(JES::ConfigDiagnostics& diagnostics);

} // namespace JES::app
