#pragma once

#include "app/config.hpp"
#include "bar/relocation.hpp"
#include "jes_lib/geometry_motion.hpp"
#include "jes_lib/theme_motion.hpp"
#include <nlohmann/json.hpp>

namespace JES { struct Wallpaper; }

namespace JES::app {

class Settings {
public:
    AppConfig current_cfg;
    JES::Wallpaper* theme_wallpaper = nullptr;
    JES::bar_relocation::Motion bar_relocation;
    JES::ThemeMotion theme_motion;
    JES::GeometryMotion geometry_motion;
    int theme_frame_fd = -1;
    int inotify_fd = -1;
    bool weather_cache_changed = false;
    bool plugin_sources_changed = false;
    std::string theme_path;
    std::string config_path;

    void reload_theme();
    void refresh_templates() { last_export={}; reload_theme(); }
    void reload_config(bool with_theme = true);
    void sync_wallpaper_config(bool update_appearance);
    bool write_theme_setting(std::string_view key,std::string_view value);
    void restore_startup_theme();
    void refresh_wallpaper_theme();
    bool set_theme_frame_timer(bool enabled);
    void watch_inputs();
    bool handle_inotify_events();
    bool advance_frame();

private:
    int watch_desc = -1;
    int theme_watch_desc = -1;
    int weather_watch_desc = -1;
    int plugin_watch_desc = -1;
    int plugin_directory_watch_desc = -1;
    void watch_plugins();
    JES::Theme source_palette;
    nlohmann::json last_export;
    bool startup_palette_pending = false;
    static JES::GeometryMotion::Values theme_geometry();
    void apply_geometry(const JES::GeometryMotion::Values& values);
    void export_palettes(const JES::Theme& light, const JES::Theme& dark, bool use_light);
};

} // namespace JES::app
