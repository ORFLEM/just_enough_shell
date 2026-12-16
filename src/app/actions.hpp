#pragma once

#include "app/state.hpp"
#include "bar/popups/calendar.hpp"
#include "bar/popups/panels.hpp"
#include "bar/popups/plugin_center.hpp"
#include "bar/popups/weather.hpp"
#include "jwindow/system.hpp"
#include "launch/launcher.hpp"
#include "lock/preview.hpp"
#include "minimap/view.hpp"
#include "power/power.hpp"
#include "wallpaper/wallpaper.hpp"

namespace JES::app {

class Settings;

struct AppActions {
    Settings& settings;
    AppState* state;
    std::string scripts_path;
    JES::LauncherState* launcher;
    JES::BarRuntime* wm_runtime = nullptr;
    JES::PanelState panels;
    JES::PluginCenter plugin_center;
    JES::PanelModel panel_model;
    JES::Calendar calendar;
    JES::CalendarModel calendar_model;
    JES::Wallpaper wallpaper;
    JES::LockPreview lock_preview;
    JES::Jwindow jwindow;
    JES::MiniMap minimap;
    void toggle_map();
    void close_map();
    bool picking_lock_background = false;
    bool jwindow_caret = false;
    int jwindow_blink_fd = -1;

    const char* jwindow_logo() const;

    void arm_jwindow_blink(bool enabled);

    void jwindow_tab(int tab);
    void jwindow_nav(int tab);
    void jwindow_close();
    void toggle_jwindow(const std::string& tab);
    void open_bar_widget(const std::string& key, const std::string& uuid);
    std::function<void(const std::string&)> wall_search = [this](const std::string& value) {
        wallpaper.search(value);
    };

    void wall_toggle();
    void wall_close();
    bool can_choose_lock_background() const;
    void lock_choose_background();
    void wall_tab(const std::string& value);
    void wall_accent();
    void wall_theme(int direction=1);
    void wall_hue(int direction=1);
    void wall_cache();
    void wall_catalog_mode();
    void wall_collection(bool anime);
    void wall_scan_themes();
    void wall_select_theme(const std::string& value);
    std::string wall_error() const;
    void wall_card(std::size_t row,std::size_t column,const JES::WallEntry& entry);
    void wall_pick(JES::WallEntry entry);

    JES::PowerMenu power;
    JES::WeatherModel weather;
    bool weather_open = false;
    bool weather_last = false;
    float weather_offset = 0;
    float weather_max_offset = 0;

    void weather_scroll(double delta);
    std::optional<std::size_t> holiday_cell;
    std::chrono::steady_clock::time_point holiday_since{};
    std::function<void(const std::string&)> update_wifi_password = [this](const std::string& value) {
        panels.set_password(value);
    };

    void show_panel(const std::string& id);
    void select_panel(const std::string& id);
    void calendar_move(int step);
    void calendar_year(int step);
    void calendar_today();
    void calendar_hover(std::size_t day, bool inside);
    void power_hover(int index, bool inside);
    void power_activate(int index);

    void close_panel();
    void panel_action(std::size_t row, std::size_t cell);

    void toggle_clock();
    void toggle_launcher();
    void set_workspace_hover(bool inside);
    void change_workspace(int id);
    void click();
    void exec(const std::string& cmd);
    void run_script(const std::string& script_with_args);
    void scroll_player(double delta);
    void scroll_volume(double delta);
    void toggle_player();
    void toggle_player_image();
};

} // namespace JES::app
